// What the window procedure of the game reads from mouse messages. A guest thread owns the window, as in the game.
#include "runtime/guest.h"
#include "compare/machine.h"
#include "runtime/sync.h"
#include "compare/win32/host.h"
#include <array>
#include <atomic>
#include <gtest/gtest.h>
#include <vector>

using namespace hgn;
namespace {
struct Quiet final : win32::Host {
    void present(const win32::Frame&) override {}
    void set_cursor(uint32_t) override {}
    void warp_mouse(int, int) override {}
    int message_box(std::string_view, std::string_view, uint32_t) override { return 1; }
} g_host;
struct Message { uint32_t hwnd, id, wparam, lparam, time; int32_t x, y; };
constexpr uint32_t kMouseMove = 0x200, kLeftDown = 0x201, kLeftUp = 0x202, kRightDown = 0x204, kWheel = 0x20a;
constexpr uint32_t kShift = 4, kControl = 8, kVkShift = 0x10, kVkControl = 0x11;
std::vector<Message> g_seen;
std::atomic<bool> g_done{false};

uint32_t user32(const char* name, std::initializer_list<uint32_t> args) { return guest::call(guest::find_export("user32", name), args); }
void pump() {
    const guest::addr m = guest::alloc(sizeof(Message));
    while (user32("PeekMessageA", {m, 0, kMouseMove, kWheel, 1})) g_seen.push_back(guest::ref<Message>(m));
}
void play(guest::Call&) {
    const guest::addr cls = guest::alloc(40), name = guest::strdup("test");
    guest::ref<uint32_t>(cls + 4) = guest::find_export("user32", "DefWindowProcA");
    guest::ref<uint32_t>(cls + 36) = name;
    user32("RegisterClassA", {cls});
    user32("CreateWindowExA", {0, name, name, 0x80000000, 0, 0, 800, 600, 0, 0, 0, 0});
    using win32::Button;
    const auto key = [](uint32_t vk, bool down) { win32::post_key(vk, 0, false, down, false); };
    const auto click = [](Button b) { win32::post_mouse_button(b, true, 10, 20); win32::post_mouse_button(b, false, 10, 20); };
    click(Button::Left);
    key(kVkShift, true); click(Button::Left); key(kVkShift, false);
    key(kVkControl, true); win32::post_mouse_button(Button::Right, true, 10, 20); win32::post_mouse_move(30, 40); win32::post_mouse_wheel(120, 30, 40);
    win32::post_focus(false);                         // Ctrl goes up somewhere else
    win32::post_mouse_button(Button::Right, false, 30, 40);
    click(Button::Left);
    pump();
    g_done = true;
}
} // namespace

TEST(Input, MouseMessagesCarryShiftAndControlUntilTheFocusIsLost) {
    win32::install({}, g_host);
    guest::use_machine_code(); guest::install_signal_handlers();
    const uint32_t thread = guest::create_thread(guest::make_thunk("test", &play, 4), 0, 0, false, nullptr);
    ASSERT_EQ(guest::wait_objects(std::array{thread}, false, 5000), 0u);
    guest::handles().close(thread);
    ASSERT_TRUE(g_done);
    const std::vector<std::pair<uint32_t, uint32_t>> expected{
        {kLeftDown, 1}, {kLeftUp, 0}, {kLeftDown, 1 | kShift}, {kLeftUp, kShift}, {kRightDown, 2 | kControl}, {kMouseMove, 2 | kControl},
        {kWheel, 120u << 16 | 2 | kControl}, {0x205, 0}, {kLeftDown, 1}, {kLeftUp, 0}};
    ASSERT_EQ(g_seen.size(), expected.size());
    for (size_t i = 0; i < expected.size(); ++i) { EXPECT_EQ(g_seen[i].id, expected[i].first) << i; EXPECT_EQ(g_seen[i].wparam, expected[i].second) << i; }
}
