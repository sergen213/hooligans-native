// The comparison itself: it must accept equal functions and catch every kind of difference. The 32-bit code is written for these tests.
#include "base/array.h"
#include "base/bindings.h"
#include "compare/check.h"
#include "compare/machine.h"
#include "runtime/sync.h"
#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <thread>
using namespace hgn;
using namespace hgn::guest;
using port::Convention;

namespace {
std::function<void()> g_body;
uint32_t body(uint32_t) { g_body(); return 0; }
void on_guest(std::function<void()> f) {
    g_body = std::move(f);
    static const addr entry = stdcall_thunk<body>("test body");
    const uint32_t threads[] = {create_thread(entry, 0, 0, false, nullptr)};
    ASSERT_EQ(wait_objects(threads, false, 20000), 0u);
}
addr code(std::initializer_list<uint8_t> bytes) {
    const addr a = alloc_code(32);
    std::memset(ptr(a), 0x90, 32);
    std::memcpy(ptr(a), bytes.begin(), bytes.size());
    return a;
}
class Compare : public testing::Test {
protected:
    static void SetUpTestSuite() { use_machine_code(); install_signal_handlers(); }
#ifdef __SANITIZE_ADDRESS__ // the comparison copies pages in a signal handler with the thread pointer of the game, where the sanitizer cannot run
    void SetUp() override { GTEST_SKIP() << "not with the address sanitizer"; }
#endif
};
class Array : public Compare {};
struct Counts { uint32_t compared, different; };
template <auto Fn, Convention C = Convention::Thiscall> Counts compare(addr original, std::function<void(addr)> use) {
    const port::Total before = port::report();
    const port::Binding b[] = {port::bind<Fn, C>(nullptr, original, "test function")};
    port::install(b, port::Mode::Check);
    on_guest([&] { use(original); });
    const port::Total after = port::report();
    return {after.compared - before.compared, after.different - before.different};
}

addr adder() { return code({0x8b, 0x44, 0x24, 0x04, 0x01, 0x01, 0x8b, 0x01, 0xc2, 0x04, 0x00}); } // int add(int n) { return value += n; }
int add(int* self, int n) { return *self += n; }
int add_wrong_result(int* self, int n) { return (*self += n) + 1; }
int add_wrong_state(int* self, int n) { *self += n + 1; return *self - 1; }
int add_stray(int* self, int n) { self[5000] = 7; return *self += n; }
int add_nothing(int* self, int n) { return *self + n; }

TEST_F(Compare, UppercaseReturnsTheSameBufferAndStopsAtNul) {
    const auto library = base::bindings();
    const auto upper = std::ranges::find(library, std::string_view("_strupr"), &port::Binding::name);
    ASSERT_NE(upper, library.end());
    const addr uppercase = make_thunk(upper->name, upper->run, port::detail::stack_bytes(*upper));
    on_guest([&] {
        constexpr char input[] = "`az{Z\xe9\xff\0after";
        const addr text = alloc(sizeof input);
        std::memcpy(ptr(text), input, sizeof input);
        EXPECT_EQ(call(uppercase, {text}), text);
        EXPECT_EQ(std::memcmp(ptr(text), "`AZ{Z\xe9\xff\0after", sizeof input), 0);
        guest::free(text);
    });
}
TEST_F(Compare, EqualFunctionsKeepTheStateOfOneCall) {
    const addr object = alloc(64);
    const Counts c = compare<&add>(adder(), [&](addr f) { for (uint32_t i = 1; i <= 1000; ++i) EXPECT_EQ(thiscall(f, object, {i}), i * (i + 1) / 2); });
    EXPECT_EQ(ref<int>(object), 500500);
    EXPECT_EQ(c.compared, 1u);
    EXPECT_EQ(c.different, 0u);
}
// Another thread (network, sound) writes to memory of the game all the time. The comparison is void then, but it must not put contents of
// one page into another one.
uint32_t fill(uint8_t* self, uint32_t n) { std::memset(self, 0xaa, n); return 0; }
TEST_F(Compare, AnotherThreadMayWriteAtAnyTime) {
    constexpr uint32_t kPage = 4096, kPages = 48, kRounds = 4000;
    const addr filled = alloc_pages(kPages * kPage), others = alloc_pages(kPages * kPage), object = alloc(64);
    std::memset(ptr(filled), 0xaa, kPages * kPage);
    // void fill(uint n), this = where: push edi; mov edi, ecx; mov ecx, [esp+8]; mov al, 0xaa; rep stosb; xor eax, eax; pop edi; ret 4
    const addr filler = code({0x57, 0x89, 0xcf, 0x8b, 0x4c, 0x24, 0x08, 0xb0, 0xaa, 0xf3, 0xaa, 0x31, 0xc0, 0x5f, 0xc2, 0x04, 0x00});
    setenv("HGN_PORT_SAMPLES", "1048576", 1);     // compares every call
    const port::Binding b[] = {port::bind<&fill, Convention::Thiscall>(nullptr, filler, "fill")};
    port::install(b, port::Mode::Check);
    std::atomic<bool> stop{false};
    std::thread writer([&] {
        for (uint32_t n = 1; !stop; ++n) for (uint32_t i = 0; i < kPages; ++i) __atomic_store_n(ptr<uint32_t>(others + i * kPage), n, __ATOMIC_RELAXED);
    });
    uint32_t damaged = 0;
    compare<&add>(adder(), [&](addr f) {
        for (uint32_t round = 0; round < kRounds; ++round) {
            thiscall(filler, filled, {kPages * kPage}); // its slots name these pages
            thiscall(f, object, {1});             // now the other thread takes most of the slots
            for (uint32_t i = 0; i < kPages; ++i) damaged += std::memcmp(ptr(filled + i * kPage), ptr(filled + i * kPage + 1), kPage - 1) != 0 || ref<uint8_t>(filled + i * kPage) != 0xaa;
            if (damaged) std::memset(ptr(filled), 0xaa, kPages * kPage);
        }
    });
    stop = true;
    writer.join();
    unsetenv("HGN_PORT_SAMPLES");
    std::printf("damaged pages: %u in %u rounds\n", damaged, kRounds);
    EXPECT_EQ(damaged, 0u);
    EXPECT_EQ(ref<uint32_t>(object), kRounds);
}
template <auto Fn> void expect_caught() {
    const addr object = alloc(40000);
    const Counts c = compare<Fn>(adder(), [&](addr f) { EXPECT_EQ(thiscall(f, object, {5}), 5u); });
    EXPECT_EQ(c.different, 1u);
    EXPECT_EQ(ref<int>(object), 5);                       // the game goes on with what the original did
    EXPECT_EQ(ref<int>(object + 20000), 0);
}
TEST_F(Compare, CatchesWrongResult) { expect_caught<&add_wrong_result>(); }
TEST_F(Compare, CatchesWrongState) { expect_caught<&add_wrong_state>(); }
TEST_F(Compare, CatchesWriteElsewhere) { expect_caught<&add_stray>(); }
TEST_F(Compare, CatchesMissingWrite) { expect_caught<&add_nothing>(); }

float twice(float v) { return v + v; }
float twice_nearly(float v) { return v * 2.0000002f; }
TEST_F(Compare, FloatResults) {
    const auto original = [] { return code({0xd9, 0x44, 0x24, 0x04, 0xd8, 0x44, 0x24, 0x04, 0xc3}); }; // fld [esp+4]; fadd [esp+4]; ret
    const auto use = [](addr f) { EXPECT_EQ((port::Original<float(float)>::call(f, Convention::Cdecl, 1.375f)), 2.75f); };
    EXPECT_EQ((compare<&twice, Convention::Cdecl>(original(), use).different), 0u);
    EXPECT_EQ((compare<&twice_nearly, Convention::Cdecl>(original(), use).different), 1u);
}

uint32_t block(uint32_t n) { return alloc(n, false); }
uint32_t block_twice(uint32_t n) { alloc(n, false); return alloc(n, false); }
TEST_F(Compare, HeapBlocksAreTakenOnlyOnce) {
    static const addr allocate = stdcall_thunk<block>("HeapAlloc");
    const auto original = [] {                             // push [esp+4]; mov eax, allocate; call eax; ret
        const addr a = code({0xff, 0x74, 0x24, 0x04, 0xb8, 0, 0, 0, 0, 0xff, 0xd0, 0xc3});
        std::memcpy(ptr(a + 5), &allocate, 4);
        return a;
    };
    addr first = 0, second = 0;
    const Counts good = compare<&block, Convention::Cdecl>(original(), [&](addr f) { first = call(f, {48}); second = call(f, {48}); });
    EXPECT_EQ(good.different, 0u);
    EXPECT_NE(first, second);
    EXPECT_EQ((compare<&block_twice, Convention::Cdecl>(original(), [&](addr f) { call(f, {48}); }).different), 1u);
}

int g_beeps = 0;
void beep() { ++g_beeps; }
int beep_native() { ADD_FAILURE() << "a call that reaches the outside must not run twice"; return 0; }
TEST_F(Compare, OutsideEffectsHappenOnceAndAreNotCountedAsCompared) {
    const addr outside = cdecl_thunk<beep>("Beep");
    const addr f = code({0xb8, 0, 0, 0, 0, 0xff, 0xd0, 0xc3});
    std::memcpy(ptr(f + 1), &outside, 4);
    const Counts c = compare<&beep_native, Convention::Cdecl>(f, [](addr at) { call(at); });
    EXPECT_EQ(g_beeps, 1);
    EXPECT_EQ(c.compared, 0u);
}

struct Local { int value[4]; };
int add_through_local(int* self, int n) {
    static const addr original = adder();
    port::Temporary<Local> first, second;
    first->value[0] = *self;
    first->value[3] = second->value[1] = 99;
    const int sum = port::Original<int(int*, int)>::call(original, Convention::Thiscall, first->value, n);
    EXPECT_EQ(first->value[3], 99);                       // the call did not run over it
    return *self = sum;
}
TEST_F(Compare, LocalsForOriginalFunctionsAreNotADifference) {
    const addr object = alloc(64);
    const Counts c = compare<&add_through_local>(adder(), [&](addr f) { for (uint32_t i = 1; i <= 400; ++i) EXPECT_EQ(thiscall(f, object, {i}), i * (i + 1) / 2); });
    EXPECT_EQ(c.compared, 1u);
    EXPECT_EQ(c.different, 0u);
}

TEST_F(Compare, BoolOfAnOriginalFunctionIsOneByte) {
    const addr no = code({0xb8, 0x00, 0x34, 0x12, 0x00, 0xc3}), yes = code({0xb8, 0x01, 0x34, 0x12, 0x00, 0xc3}); // mov eax, 0x123400 / 0x123401; ret
    on_guest([&] {
        EXPECT_FALSE(port::Original<bool()>::call(no, Convention::Cdecl));
        EXPECT_TRUE(port::Original<bool()>::call(yes, Convention::Cdecl));
    });
}

TEST_F(Compare, OriginalThatBeginsWithAJump) {
    const addr target = adder(), f = code({0xe9, 0, 0, 0, 0});
    ref<uint32_t>(f + 1) = target - (f + 5);
    const addr object = alloc(64);
    const Counts c = compare<&add>(f, [&](addr at) { for (uint32_t i = 1; i <= 300; ++i) EXPECT_EQ(thiscall(at, object, {i}), i * (i + 1) / 2); });
    EXPECT_EQ(c.compared, 1u);
    EXPECT_EQ(c.different, 0u);
}
TEST_F(Compare, BindingTwiceKeepsTheFirst) {
    const addr f = adder(), object = alloc(64);
    const port::Binding b[] = {port::bind<&add>(nullptr, f, "first"), port::bind<&add_wrong_result>(nullptr, f, "second")};
    port::install(b, port::Mode::Native);
    on_guest([&] { EXPECT_EQ(thiscall(f, object, {5}), 5u); });
}

TEST_F(Compare, SelectionKeepsLibraryFunctions) {
    const addr chosen = adder(), left_out = adder(), library = adder(), object = alloc(64);
    const port::Binding b[] = {port::bind<&add_wrong_result>(nullptr, chosen, "chosen"), port::bind<&add_wrong_result>(nullptr, left_out, "left out"),
                               port::bind_library<&add_wrong_result, Convention::Thiscall>(nullptr, library, "library")};
    setenv("HGN_PORT_ONLY", "chosen", 1);
    port::install(b, port::Mode::Native);
    unsetenv("HGN_PORT_ONLY");
    on_guest([&] {
        EXPECT_EQ(thiscall(chosen, object, {1}), 2u);     // replaced: one more than the value
        EXPECT_EQ(thiscall(left_out, object, {1}), 2u);   // original
        EXPECT_EQ(thiscall(library, object, {1}), 4u);
    });
}

// A function that reaches the outside ends its own comparison only: what it calls afterwards is compared.
int g_knocks = 0;
void knock() { ++g_knocks; }
addr knocking(addr then) { // call knock; mov ecx, [esp+4]; push 5; call then; ret
    static const addr outside = cdecl_thunk<knock>("Knock");
    const addr f = code({0xb8, 0, 0, 0, 0, 0xff, 0xd0, 0x8b, 0x4c, 0x24, 0x04, 0x6a, 0x05, 0xb8, 0, 0, 0, 0, 0xff, 0xd0, 0xc3});
    std::memcpy(ptr(f + 1), &outside, 4);
    std::memcpy(ptr(f + 14), &then, 4);
    return f;
}
int never_run(int*) { ADD_FAILURE() << "the original has already reached the outside"; return 0; }
template <auto Inner> Counts inside_of_long_function() {
    const addr inner = adder(), outer = knocking(inner), object = alloc(64);
    const port::Total before = port::report();
    const port::Binding b[] = {port::bind<Inner>(nullptr, inner, "inner"), port::bind<&never_run, Convention::Cdecl>(nullptr, outer, "outer")};
    port::install(b, port::Mode::Check);
    g_knocks = 0;
    on_guest([&] { EXPECT_EQ(call(outer, {object}), 5u); });
    EXPECT_EQ(g_knocks, 1);
    EXPECT_EQ(ref<int>(object), 5);
    const port::Total after = port::report();
    return {after.compared - before.compared, after.different - before.different};
}
TEST_F(Compare, FunctionsInsideALongOneAreCompared) {
    const Counts good = inside_of_long_function<&add>();
    EXPECT_EQ(good.compared, 1u);
    EXPECT_EQ(good.different, 0u);
    EXPECT_EQ(inside_of_long_function<&add_wrong_state>().different, 1u);
}
int add_and_knock(int* self, int n) {
    static const addr outside = cdecl_thunk<knock>("Knock");
    call(outside);
    return *self += n;
}
TEST_F(Compare, CatchesHostCallOfTheNewFunctionOnly) { expect_caught<&add_and_knock>(); }

TEST_F(Compare, FewerSamples) {
    const auto compared = [](const char* samples) {
        const addr f = adder(), object = alloc(64);
        if (samples) setenv("HGN_PORT_SAMPLES", samples, 1);
        const port::Binding b[] = {port::bind<&add>(nullptr, f, "sampled")};
        const std::string file = testing::TempDir() + "samples";
        setenv("HGN_PORT_REPORT", file.c_str(), 1);
        port::install(b, port::Mode::Check);
        on_guest([&] { for (int i = 0; i < 1000; ++i) thiscall(f, object, {1}); });
        port::report();
        unsetenv("HGN_PORT_REPORT"); unsetenv("HGN_PORT_SAMPLES");
        std::ifstream in(file);
        std::string line, last;
        while (std::getline(in, line)) if (line.contains(" sampled ")) last = line;
        return std::stoi(last.substr(last.find("compared=") + 9));
    };
    EXPECT_EQ(compared("64"), 256 + 64 + 61);            // up to 256, every 4th up to 511, every 8th up to 1000
    EXPECT_EQ(compared("4"), 16 + 4 * 5 + 3);
}

void ignores_answer(int* self) { *self += 1; }
TEST_F(Compare, NoticesAnAnswerThatWasNotDeclared) {
    // inc dword [ecx]; mov eax, [ecx]; and eax, 1; or eax, 0x5500; ret: al is 0 or 1, the rest garbage
    const auto original = [] { return code({0xff, 0x01, 0x8b, 0x01, 0x83, 0xe0, 0x01, 0x0d, 0x00, 0x55, 0x00, 0x00, 0xc3}); };
    const auto garbage = [] { return code({0xff, 0x01, 0x8b, 0x01, 0xc3}); }; // inc dword [ecx]; mov eax, [ecx]; ret
    const auto undeclared = [](addr f) {
        const uint32_t before = port::report().undeclared;
        const Counts c = compare<&ignores_answer>(f, [](addr at) { const addr object = alloc(64); for (int i = 0; i < 20; ++i) thiscall(at, object); });
        EXPECT_EQ(c.different, 0u);
        return port::report().undeclared - before;
    };
    EXPECT_EQ(undeclared(original()), 1u);
    EXPECT_EQ(undeclared(garbage()), 0u);
}

uint32_t factorial(uint32_t n) { return n <= 1 ? 1 : n * factorial(n - 1); }
TEST_F(Compare, RecursiveOriginal) {
    const addr f = code({0x8b, 0x44, 0x24, 0x04, 0x83, 0xf8, 0x01, 0x76, 0x12, 0x48, 0x50, 0xb8, 0, 0, 0, 0, 0xff, 0xd0, 0x83, 0xc4, 0x04, 0x0f, 0xaf, 0x44, 0x24, 0x04, 0xc3, 0x6a, 0x01, 0x58, 0xc3});
    std::memcpy(ptr(f + 12), &f, 4);
    EXPECT_EQ((compare<&factorial, Convention::Cdecl>(f, [](addr at) { for (int i = 0; i < 3; ++i) EXPECT_EQ(call(at, {6}), 720u); }).different), 0u);
}

TEST_F(Array, GrowsInStepsAndClears) {
    on_guest([] {
        base::Array& a = ref<base::Array>(alloc(sizeof(base::Array)));
        a.step = 16;
        ASSERT_TRUE(a.resize(3, 4));
        EXPECT_EQ(a.capacity, 16);
        const auto item = [&](int i) -> uint32_t& { return reinterpret_cast<uint32_t*>(a.data.get())[i]; };
        for (int i = 0; i < 3; ++i) { EXPECT_EQ(item(i), 0u); item(i) = uint32_t(i + 1); }
        EXPECT_TRUE(a.remove(0, 1, 4));
        EXPECT_EQ(a.count, 2);
        EXPECT_EQ(item(0), 2u); EXPECT_EQ(item(1), 3u); EXPECT_EQ(item(2), 0u);
        EXPECT_FALSE(a.remove(1, 2, 4));
        EXPECT_FALSE(a.reserve(0, 4));
        EXPECT_FALSE(bool(a.data));
        EXPECT_EQ(a.capacity, 0);
    });
}
} // namespace
