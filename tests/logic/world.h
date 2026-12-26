#pragma once
// The user's own Logix.dll (HGN_GAME_DIR) and the levels of the game, with our functions connected for comparison: every call of a bound
// function runs both versions from the same state, and the bridge compares everything that they change.
#include "base/bindings.h"
#include "base/object.h"
#include "base/random.h"
#include "base/registry.h"
#include "base/rtti.h"
#include "base/stream.h"
#include "logic/bindings.h"
#include "logic/classes.h"
#include "logic/parts.h"
#include "logic/ways.h"
#include "compare/machine.h"
#include "runtime/sync.h"
#include "triggers/bindings.h"
#include "compare/win32/host.h"
#include <bit>
#include <cstdlib>
#include <format>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <map>
#include <random>

namespace hgn::logic::test {
class NoHost final : public win32::Host {
    void present(const win32::Frame&) override {}
    void set_cursor(uint32_t) override {}
    void warp_mouse(int, int) override {}
    int message_box(std::string_view, std::string_view, uint32_t) override { return 1; }
};

inline std::multimap<std::string, port::Binding, std::less<>> g_functions;
inline std::mt19937 g_random{20'020'913};
inline int32_t roll(int32_t low, int32_t high) { return low + int32_t(g_random() % uint32_t(high - low + 1)); } // both ends included
template <class T> const T& any(const std::vector<T>& v) { return v[size_t(roll(0, int32_t(v.size()) - 1))]; }

template <class T> uint32_t word(T v) {
    if constexpr (std::is_null_pointer_v<T>) return 0;
    else if constexpr (std::is_pointer_v<T>) return guest::to_guest(v);
    else if constexpr (std::is_same_v<T, double> || std::is_same_v<T, float>) return std::bit_cast<uint32_t>(float(v));
    else return uint32_t(v);
}
inline uint32_t call(const port::Binding& b, uint32_t self, std::span<const uint32_t> args) {
    EXPECT_EQ(args.size(), b.slots) << b.name;
    if (args.size() != b.slots) return 0;
    return port::invoke(port::place(b.module, b.at), self, args, b.result == port::Result::Float).eax;
}
// Every copy of the function; self: the object, or anything for a function without one.
template <class S, class... A> uint32_t run(std::string_view name, S self, A... args) {
    const std::array<uint32_t, sizeof...(A) + 1> words{word(args)..., 0};
    const auto [first, last] = g_functions.equal_range(name);
    EXPECT_NE(first, last) << name;
    uint32_t answer = 0;
    for (auto i = first; i != last; ++i) answer = call(i->second, word(self), {words.data(), sizeof...(A)});
    return answer;
}
template <class T, class S, class... A> T* run_for(std::string_view name, S self, A... args) { return guest::ptr<T>(run(name, self, args...)); }
inline std::vector<std::string> names_with(std::string_view part) {
    std::vector<std::string> found;
    for (const auto& [name, f] : g_functions) if (name.contains(part) && (found.empty() || found.back() != name)) found.push_back(name);
    return found;
}

template <class T> T* memory(uint32_t bytes = sizeof(T)) { return guest::ptr<T>(guest::alloc(bytes)); }
inline char* guest_text(std::string_view s) {
    char* const text = memory<char>(uint32_t(s.size()) + 16);
    std::memcpy(text, s.data(), s.size());
    return text;
}

inline std::string level(int number) {
    const char* const dir = std::getenv("HGN_GAME_DIR");
    std::ifstream f(std::filesystem::path(dir) / "level" / std::format("level{}.x13", number), std::ios::binary);
    const std::string all{std::istreambuf_iterator<char>(f), {}};
    const auto number_at = [&](size_t at) { uint32_t v; std::memcpy(&v, all.data() + at, 4); return v; };
    for (size_t at = number_at(4), end = at + number_at(8); at < end; at += 64)
        if (all.substr(at, 6) == std::string("Logix\0", 6)) return all.substr(number_at(at + 56), number_at(at + 60));
    return {};
}
struct MemoryStream {
    base::XIIIMemoryStream* const stream = memory<base::XIIIMemoryStream>();
    explicit MemoryStream(std::string_view content, uint32_t size = 0) {
        base::construct_memory_stream(stream);
        const auto bytes = std::max(uint32_t(content.size()), size);
        void* const block = guest::ptr(guest::alloc(bytes));
        std::memcpy(block, content.data(), content.size());
        stream->open(block, bytes, 1, 1);
    }
};
Logic* load_level(int number);                    // with a listener that writes down what it hears
void compute(int steps);
void forget_lost_things();
void add_missing_players();

struct Place { int32_t x, y; };
Place free_place();                               // most of the time with room around it
ThingInfo* spawn(const char* name, int32_t x, int32_t y, uint32_t direction, int32_t owner);
Thing* thing_of(const ThingInfo*);
std::string text_of(Thing*);                      // what the developers saw

struct Things {
    std::vector<Thing*> all;
    std::vector<ContainerThing*> containers, buildings;
    std::vector<Unit*> units, men, leaders, officers;
    explicit Things(Logic*);
    static std::vector<Thing*> of(Logic*, Class);
};

class LogicTest : public testing::Test {
protected:
    static void SetUpTestSuite();
    void SetUp() override { if (!loaded_) GTEST_SKIP() << "HGN_GAME_DIR is not set"; }
    static void play(std::function<void()>);      // on a thread of the game
    static inline bool loaded_ = false;
};
class InLevel : public LogicTest, public testing::WithParamInterface<int> {};
} // namespace hgn::logic::test
