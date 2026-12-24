// Structured exceptions as the guest sees them. The guest code in seh_guest.S is written for these tests.
#include "runtime/guest.h"
#include "runtime/internal.h"
#include "runtime/sync.h"
#include <chrono>
#include <gtest/gtest.h>
#include <mutex>
#include <thread>
using namespace hgn::guest;

extern "C" {
extern const uint8_t guest_begin[], guest_end[], guest_guarded[], guest_nested[], guest_read[], guest_write[], guest_divide[], guest_illegal[],
    guest_float_divide[], guest_raise[], guest_resume[], guest_catch[], guest_pass[], guest_continue[], guest_repair[];
}
namespace {
struct Event { uint32_t handler, code, flags, parameters, first, second; };
struct Block { addr raise, unwind, op, handler, inner, value; uint32_t count; Event events[8]; };
enum : uint32_t { Catch = 1, Pass, Continue, Repair };

addr at(const uint8_t* label) {
    static addr code = [] {
        init_memory(); init_thunks(); install_signal_handlers(); init_seh();
        const size_t size = size_t(guest_end - guest_begin);
        const addr a = alloc_code(size);
        std::memcpy(ptr(a), guest_begin, size);
        return a;
    }();
    return code + addr(label - guest_begin);
}
Block& block(const uint8_t* op, const uint8_t* handler, const uint8_t* inner = guest_pass) {
    const addr code = at(op);
    Block& b = ref<Block>(alloc(sizeof(Block)));
    b.op = code; b.handler = at(handler); b.inner = at(inner);
    b.raise = find_export("kernel32", "RaiseException"); b.unwind = find_export("kernel32", "RtlUnwind");
    return b;
}
uint32_t run(Block& b) {
    const uint32_t h = create_thread(at(guest_guarded), to_guest(&b), 0, false, nullptr);
    const uint32_t hs[] = {h};
    EXPECT_EQ(wait_objects(hs, false, 5000), 0u);
    const uint32_t code = handles().as<ThreadObject>(h)->exit_code();
    handles().close(h);
    return code;
}
uint32_t caught(const uint8_t* op) {
    Block& b = block(op, guest_catch);
    const uint32_t code = run(b);
    EXPECT_EQ(b.count, 1u);
    EXPECT_EQ(b.events[0].code, code);
    return code;
}
} // namespace

TEST(Seh, HardwareFaultsReachTheHandler) {
    EXPECT_EQ(caught(guest_divide), 0xc0000094u);
    EXPECT_EQ(caught(guest_illegal), 0xc000001du);
    EXPECT_EQ(caught(guest_read), 0xc0000005u);
}
TEST(Seh, FloatDivideByZeroHasItsOwnCode) { EXPECT_EQ(caught(guest_float_divide), 0xc000008eu); }
TEST(Seh, AccessViolationNamesTheAddress) {
    Block& r = block(guest_read, guest_catch);
    run(r);
    EXPECT_EQ(r.events[0].parameters, 2u); EXPECT_EQ(r.events[0].first, 0u); EXPECT_EQ(r.events[0].second, 0x10u);
    Block& w = block(guest_write, guest_catch);
    run(w);
    EXPECT_EQ(w.events[0].first, 1u); EXPECT_EQ(w.events[0].second, 0x24u);
}
TEST(Seh, SoftwareExceptionCarriesItsArguments) {
    Block& b = block(guest_raise, guest_catch);
    EXPECT_EQ(run(b), 0xe06d7363u);
    EXPECT_EQ(b.events[0].parameters, 3u); EXPECT_EQ(b.events[0].first, 11u); EXPECT_EQ(b.events[0].second, 22u);
}
TEST(Seh, SearchThenUnwind) { // the inner frame declines, the outer one catches, and then the inner one may clean up
    Block& b = block(guest_nested, guest_catch, guest_pass);
    EXPECT_EQ(run(b), 0xe06d7363u);
    ASSERT_EQ(b.count, 3u);
    EXPECT_EQ(b.events[0].handler, Pass);  EXPECT_EQ(b.events[0].flags & 6, 0u);
    EXPECT_EQ(b.events[1].handler, Catch); EXPECT_EQ(b.events[1].flags & 6, 0u);
    EXPECT_EQ(b.events[2].handler, Pass);  EXPECT_EQ(b.events[2].flags & 6, 2u);
}
TEST(Seh, InnerFrameWins) {
    Block& b = block(guest_nested, guest_catch, guest_continue);
    EXPECT_EQ(run(b), 123u);
    ASSERT_EQ(b.count, 1u);
    EXPECT_EQ(b.events[0].handler, Continue);
}
TEST(Seh, RaiseReturnsWhenAHandlerContinues) { EXPECT_EQ(run(block(guest_raise, guest_continue)), 123u); }
TEST(Seh, FaultResumesWithTheRepairedContext) {
    Block& b = block(guest_resume, guest_repair);
    b.value = alloc(4);
    ref<uint32_t>(b.value) = 1000;
    EXPECT_EQ(run(b), 1064u); // 1000, the carry flag, and 63 from six registers
    EXPECT_EQ(b.count, 1u);
}
TEST(Seh, ManyFaultsInManyThreads) {
    std::vector<std::thread> threads;
    std::atomic<int> good{0};
    at(guest_begin);
    for (int t = 0; t < 4; ++t) threads.emplace_back([&] {
        for (int i = 0; i < 100; ++i) {
            static std::mutex allocation; // block() is test code; only the guest's part has to be concurrent
            Block* b;
            { std::lock_guard lock(allocation); b = &block(guest_read, guest_catch); }
            good += run(*b) == 0xc0000005u;
        }
    });
    for (auto& t : threads) t.join();
    EXPECT_EQ(good, 400);
}

// These end the whole guest, so each runs in a process of its own.
namespace {
int outcome(const uint8_t* op) {
    Block& b = block(op, guest_pass);
    create_thread(at(guest_guarded), to_guest(&b), 0, false, nullptr);
    uint32_t code = 0;
    for (int i = 0; i < 500 && !has_exited(&code); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return has_exited(&code) && crashed() && b.count == 1 && code == b.events[0].code ? 0 : 1;
}
} // namespace
TEST(SehDeathTest, UnhandledExceptionStopsTheGuest) {
    GTEST_FLAG_SET(death_test_style, "threadsafe");
    EXPECT_EXIT(_exit(outcome(guest_raise)), testing::ExitedWithCode(0), "");
    EXPECT_EXIT(_exit(outcome(guest_divide)), testing::ExitedWithCode(0), "");
}
