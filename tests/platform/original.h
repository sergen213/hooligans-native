#pragma once
// The user's own XIIIGame.dll (HGN_GAME_DIR), started as the game does it, beside our functions. Both work on copies of the same folders.
#include "platform/heap.h"
#include "port/port.h"
#include <filesystem>
#include <functional>
#include <gtest/gtest.h>
#include <string>
#include <string_view>
#include <vector>

namespace hgn::platform::test {
using port::addr;
template <class Signature> port::Original<Signature> original(addr at) { return {"xiiigame", at, port::Convention::Cdecl}; }

struct Text {                                     // guest memory for one argument, filled with a pattern
    explicit Text(std::string_view s = {}, uint32_t room = 1024);
    ~Text() { guest::free(at); }
    Text(const Text&) = delete;
    Text& operator=(const Text&) = delete;
    operator char*() const { return guest::ptr<char>(at); }
    std::string text() const { return guest::ptr<char>(at); }
    template <class T> T& as() const { return guest::ref<T>(at); }
    addr at;
};

class Original : public testing::Test {
protected:
    static void SetUpTestSuite();
    void SetUp() override;
    void play(std::function<void()>);             // on a thread of the game. One test for each process
    static std::filesystem::path saves();
};
const std::vector<uint16_t>& shown_by_original(); // the last finished picture
void write_settings(const std::string&);           // of the game, for both; before play()
} // namespace hgn::platform::test
