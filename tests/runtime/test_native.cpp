// Functions behind 32-bit numbers, called as the objects of the game call them.
#include "port/compiler.h"
#include "port/port.h"
#include "runtime/internal.h"
#include "runtime/sync.h"
#include <array>
#include <cstdlib>
#include <exception>
#include <functional>
#include <gtest/gtest.h>
#include <unistd.h>
#include <vector>
using namespace hgn;
using namespace hgn::guest;
using port::Convention;

namespace {
std::function<uint32_t()> g_body;
uint32_t body(uint32_t) { return g_body(); }
uint32_t on_game_thread(std::function<uint32_t()> f) { // gives the exit code of the thread
    g_body = std::move(f);
    static const addr entry = stdcall_thunk<body>("test body");
    const uint32_t handle = create_thread(entry, 0, 0, false, nullptr), threads[] = {handle};
    EXPECT_EQ(wait_objects(threads, false, 20000), 0u);
    const uint32_t code = handles().as<ThreadObject>(handle)->exit_code();
    handles().close(handle);
    return code;
}

struct Thing { addr table; int32_t value; };
int32_t add(Thing* t, int32_t n, float f, double d, uint64_t big) { return t->value + n + int32_t(f) + int32_t(d) + int32_t(big >> 32); }
double half(Thing* t) { return t->value / 2.0; }
bool is_big(Thing* t) { return t->value > 100; }
Thing* itself(Thing* t) { return t; }
int64_t wide(Thing*) { return -5'000'000'000; }

TEST(Calls, VirtualFunctionsTakeAndGiveEveryType) {
    ASSERT_TRUE(init_memory());
    const addr table = alloc(5 * 4 * 4), code = alloc_pages(0x10000);
    const port::Binding functions[] = {port::bind<&add>(nullptr, code + 0x10, "add"), port::bind<&half>(nullptr, code + 0x15, "half"), port::bind<&is_big>(nullptr, code + 0x1a, "is_big"),
                                       port::bind<&itself>(nullptr, code + 0x23, "itself"), port::bind<&wide>(nullptr, code + 0x30, "wide")};
    port::install(functions);
    for (uint32_t i = 0; i < 5; ++i) ref<addr>(table + i * 4) = functions[i].at;
    Thing* const t = ptr<Thing>(alloc(sizeof(Thing)));
    *t = {table, 7};
    EXPECT_EQ(on_game_thread([&] {
        EXPECT_EQ((port::virtual_call<int32_t>(t, 0, 10, 2.5f, 3.5, uint64_t(4) << 32 | 9)), 7 + 10 + 2 + 3 + 4);
        EXPECT_EQ(port::virtual_call<float>(t, 1), 3.5f);
        EXPECT_FALSE(port::virtual_call<bool>(t, 2));
        EXPECT_EQ(port::virtual_call<Thing*>(t, 3), t);
        EXPECT_EQ(port::virtual_call<int64_t>(t, 4), -5'000'000'000);
        return 3u;
    }), 3u);
}
TEST(Compiler, ReverseDestructionTakesTheElementInEcx) {
    ASSERT_TRUE(init_memory());
    static thread_local std::vector<addr> destroyed;
    destroyed.clear();
    const addr destructor = make_thunk("record element", [](Call& c) { destroyed.push_back(c.r.ecx); }, 0);
    port::destroy_array(100, 34, 0, destructor);
    port::destroy_array(100, 34, 0xffffffffu, destructor);
    port::destroy_array(0xfffffff0u, 34, 3, destructor);
    EXPECT_EQ(destroyed, (std::vector<addr>{52, 18, 0xfffffff0u}));
    destroyed.clear();
    port::destroy_remaining(168, 34, 2, destructor);
    EXPECT_EQ(destroyed, (std::vector<addr>{134, 100}));
}
TEST(Compiler, FailureUnwindsOnlyTheEarlierElements) {
    struct Failure {};
    std::vector<addr> destroyed;
    port::ArrayDestruction array{100u, 34u, 4u, [&](addr element) {
        EXPECT_EQ(std::uncaught_exceptions(), element < 168 ? 1 : 0);
        destroyed.push_back(element);
        if (element == 168) throw Failure{};
    }};
    EXPECT_THROW(array.from_first(), Failure);
    EXPECT_EQ(destroyed, (std::vector<addr>{202, 168, 134, 100}));
}
TEST(Compiler, SecondFailureDuringUnwindTerminates) {
    EXPECT_EXIT(([] {
        struct Failure {};
        std::set_terminate([] { std::_Exit(73); });
        port::ArrayDestruction array{100u, 34u, 2u, [](addr) { throw Failure{}; }};
        try {
            array.from_first();
        } catch (const Failure&) {
            std::_Exit(1);
        }
    }()), testing::ExitedWithCode(73), "");
}
TEST(Compiler, ExceptionOnlyReleasesAnOwnedMessage) {
    ASSERT_TRUE(init_memory());
    const addr message = guest::strdup("reason");
    port::ExceptionBase error{1, {message}, 0};
    port::destroy_exception<2>(&error);
    EXPECT_EQ(error.table, 2u);
    ASSERT_NE(alloc_size(message), size_t(-1));
    EXPECT_STREQ(error.message.get(), "reason");
    error.owns_message = 0x100;
    port::destroy_exception<2>(&error);
    EXPECT_EQ(alloc_size(message), size_t(-1));
    EXPECT_EQ(error.message.value, message);
    EXPECT_EQ(error.owns_message, 0x100u);
}
TEST(Calls, TheFirstFunctionAtAPlaceStays) {
    ASSERT_TRUE(init_memory());
    const addr at = alloc(16);
    EXPECT_TRUE(set_function(at, "one", [](Call& c) { c.r.eax = 1; }, 0));
    EXPECT_FALSE(set_function(at, "two", [](Call& c) { c.r.eax = 2; }, 0));
    EXPECT_EQ(on_game_thread([&] { return call(at); }), 1u);
}
TEST(Calls, TemporariesNestAndHaveShortAddresses) {
    ASSERT_TRUE(init_memory());
    on_game_thread([] {
        port::Temporary<std::array<int32_t, 100>> outer;
        (*outer)[0] = (*outer)[99] = 5;
        for (int i = 0; i < 100000; ++i) { port::Temporary<std::array<int32_t, 50>> inner; (*inner)[0] = (*inner)[49] = 9; }
        EXPECT_EQ((*outer)[0] + (*outer)[99], 10);
        EXPECT_EQ(ptr(to_guest(&*outer)), static_cast<void*>(&*outer));
        return 0u;
    });
}
TEST(Threads, LeavingFromInsideOfSeveralCalls) {
    ASSERT_TRUE(init_memory());
    static const addr inner = make_thunk("inner", [](Call&) { exit_thread(77); }, 0);
    static const addr outer = make_thunk("outer", [](Call& c) { call(inner); c.r.eax = 1; }, 0);
    EXPECT_EQ(on_game_thread([] { call(outer); ADD_FAILURE() << "the thread has ended"; return 0u; }), 77u);
}
TEST(Memory, NothingOfTheGameCanBeExecuted) {
    ASSERT_TRUE(init_memory());
    alloc_pages(0x10000);
    make_thunk("some function", [](Call&) {}, 0);
    std::FILE* const maps = std::fopen("/proc/self/maps", "r");
    ASSERT_TRUE(maps);
    char line[512], rights[5];
    unsigned long first = 0;
    while (std::fgets(line, sizeof line, maps))
        if (std::sscanf(line, "%lx-%*x %4s", &first, rights) == 2 && first < 0x100000000) { EXPECT_EQ(rights[2], '-') << line; }
    std::fclose(maps);
}

// Each in a process of its own, because the program ends.
using Faults = testing::Test;
void leave_with_report() { set_crash_hook([](const char* report) { std::fprintf(stderr, "%s\n", report); std::_Exit(5); }); }
TEST(Faults, APlaceWithoutAFunctionIsReportedWithTheCallBefore) {
    testing::GTEST_FLAG(death_test_style) = "threadsafe";
    EXPECT_EXIT({
        init_memory(); install_signal_handlers(); leave_with_report();
        on_game_thread([] { static const addr last = make_thunk("the last good one", [](Call&) {}, 0); call(last); return call(alloc(16)); });
    }, testing::ExitedWithCode(5), "no function is, after the last good one");
}
#ifndef __SANITIZE_ADDRESS__ // reports the fault itself
TEST(Faults, ABadAddressIsReported) {
    testing::GTEST_FLAG(death_test_style) = "threadsafe";
    EXPECT_EXIT({
        init_memory(); install_signal_handlers(); leave_with_report();
        static volatile addr bad = 0x20;                 // the compiler must not know it
        on_game_thread([] { return ref<uint32_t>(bad); });
    }, testing::ExitedWithCode(5), "SEGV.*address 0x20");
}
#endif
} // namespace
