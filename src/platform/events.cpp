#include "platform/events.h"
#include "platform/text.h"
#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <utility>

namespace hgn::platform {
namespace {
std::mutex g_mutex;                               // guards the queue and the state of the mouse
std::condition_variable g_arrived;
std::deque<Event> g_queue;
uint32_t g_buttons = 0;
int32_t g_mouse_x = 0, g_mouse_y = 0;
uint8_t g_mouse_part = 0;
std::array<std::atomic<uint8_t>, 256> g_keys{};   // Shift and Ctrl have one bit per physical source
std::atomic<void (*)(Event&&)> g_receiver{nullptr};
bool g_repeats = false;                           // these two are only for the thread of the game
MousePlace g_place;

// The game learns of Shift and Ctrl only from the flags of the mouse.
uint32_t mouse_flags() { return g_buttons | (g_keys[kShiftKey] ? kWithShift : 0u) | (g_keys[kControlKey] ? kWithControl : 0u); }

void post(Event&& e) {
    if (const auto receiver = g_receiver.load()) { receiver(std::move(e)); return; }
    {
        const std::lock_guard guard(g_mutex);
        // However fast the mouse reports, the game sees one move at a time.
        if (e.type == Event::Type::MouseMove && !g_queue.empty() && g_queue.back().type == Event::Type::MouseMove) g_queue.back() = std::move(e);
        else g_queue.push_back(std::move(e));
    }
    g_arrived.notify_all();
}
void post_character(uint32_t c) { post({.type = Event::Type::Character, .key = c}); }
} // namespace

void set_event_receiver(void (*receiver)(Event&&)) { g_receiver = receiver; }
bool key_down(uint32_t key) { return key < g_keys.size() && g_keys[key]; }

void post_mouse_move(int x, int y, const MousePlace& place) {
    uint32_t flags;
    {
        const std::lock_guard guard(g_mutex);
        if (x == g_mouse_x && y == g_mouse_y && place.part == g_mouse_part) return;
        g_mouse_x = x;
        g_mouse_y = y;
        g_mouse_part = place.part;
        flags = mouse_flags();
    }
    post({.type = Event::Type::MouseMove, .flags = flags, .x = x, .y = y, .place = place});
}
void post_mouse_button(Button button, bool down, int x, int y, const MousePlace& place) {
    constexpr uint32_t kMasks[] = {kWithLeft, kWithRight, kWithMiddle}, kKeys[] = {kLeftButton, kRightButton, kMiddleButton};
    const auto i = size_t(button);
    uint32_t flags;
    {
        const std::lock_guard guard(g_mutex);
        g_buttons = down ? g_buttons | kMasks[i] : g_buttons & ~kMasks[i];
        g_mouse_x = x;
        g_mouse_y = y;
        g_mouse_part = place.part;
        flags = mouse_flags();
    }
    g_keys[kKeys[i]] = down;
    post({.type = down ? Event::Type::ButtonDown : Event::Type::ButtonUp, .key = kKeys[i], .flags = flags, .x = x, .y = y, .place = place});
}
void post_mouse_wheel(int delta, int, int) {
    uint32_t flags;
    { const std::lock_guard guard(g_mutex); flags = mouse_flags(); }
    post({.type = Event::Type::Wheel, .flags = flags, .y = delta});
}
void post_key(uint32_t key, uint32_t scan_code, bool extended, bool down, bool repeated, KeySource source) {
    if (key >= g_keys.size()) return;
    const bool alt = g_keys[kAltKey] && !g_keys[kControlKey]; // both together are the key AltGr
    if (key == kShiftKey || key == kControlKey) {
        // Both shoulders use the left key's scan code. Only the last release lifts the shared Windows key.
        const bool right = key == kShiftKey ? scan_code == 0x36 : extended;
        const uint8_t bit = source == KeySource::Controller ? 4 : right ? 2 : 1;
        if (down) {
            if (g_keys[key].fetch_or(bit) && !repeated) return;
        } else if (g_keys[key].fetch_and(uint8_t(~bit)) != bit) return;
    } else g_keys[key] = down;
    post({.type = down ? Event::Type::KeyDown : Event::Type::KeyUp, .alt = alt, .extended = extended, .repeated = repeated, .scan_code = uint8_t(scan_code), .key = key});
    // These are characters for the game, but no text for the desktop.
    if (down && !alt && (key == 8 || key == 9 || key == 13 || key == 27)) post_character(key);
}
void post_text(std::string_view utf8) {
    for (const char c : to_cp1252(utf8)) if (uint8_t(c) >= 32) post_character(uint8_t(c));
}
void post_control_char(uint32_t c) { post_character(c); }
void post_focus(bool focused) {
    // The game does not learn that it lost the focus: it would stop to draw, while the simulation goes on.
    if (focused) post({.type = Event::Type::Focus});
    else for (auto& key : g_keys) key = false;
}
void post_close() { post({.type = Event::Type::Close}); }
void post_task(std::function<void()> task) { post({.type = Event::Type::Task, .task = std::move(task)}); }

bool next_event(Event& e) {
    const std::lock_guard guard(g_mutex);
    if (g_queue.empty()) return false;
    e = std::move(g_queue.front());
    g_queue.pop_front();
    g_repeats = e.repeated;
    if (e.type == Event::Type::MouseMove || e.type == Event::Type::ButtonDown || e.type == Event::Type::ButtonUp) g_place = e.place;
    return true;
}
bool key_repeats() { return g_repeats; }
MousePlace mouse_place() { return g_place; }
void wait_for_event() {
    std::unique_lock lock(g_mutex);
    g_arrived.wait_for(lock, std::chrono::milliseconds(100), [] { return !g_queue.empty(); });
}
} // namespace hgn::platform
