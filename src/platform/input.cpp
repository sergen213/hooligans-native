#include "platform/input.h"
#include "platform/clock.h"
#include "platform/pointer.h"
#include "platform/report.h"

namespace hgn::platform {
namespace {
InputHandlers g_handlers;
bool g_started = false;
Ptr<Region> g_bottom, g_top;
bool g_all_know_mouse = false;
bool g_left_windows = false, g_right_windows = false; // these keys are down

// The program may change the regions inside of a handler. Like the original we go on from the region that was just asked.
bool ask(addr handler, const Region& r, uint32_t key, uint32_t flags, int32_t x, int32_t y) {
    if (!handler) return false;
    port::Temporary<InputEvent> e;
    *e = {r.owner, key, flags, x, y, 0};
    return port::Original<bool(InputEvent*)>::call(handler, port::Convention::Cdecl, &*e);
}
uint32_t windows_flag() { return g_left_windows || g_right_windows ? kWithWindows : 0u; }
uint32_t all_flags(uint32_t button, uint32_t flags) {
    if (button == kLeftButton) flags |= kWithLeft;
    else if (button == kRightButton) flags |= kWithRight;
    else if (button == kMiddleButton) flags |= kWithMiddle;
    return flags | (key_down(kAltKey) ? kWithAlt : 0u) | windows_flag();
}
void append(Region* r) {
    r->below = g_top;
    r->above.value = 0;
    if (g_top) g_top->above.value = guest::to_guest(r);
    g_top.value = guest::to_guest(r);
    if (!g_bottom) g_bottom = g_top;
}
void unlink(Region* r) {
    if (r->below) r->below->above = r->above;
    else g_bottom = r->above;
    if (r->above) r->above->below = r->below;
    else g_top = r->below;
}
uint32_t (*g_clock)() = &get_system_up_time;
void forget_press(Region& r) { r.button = r.button_before = r.pressed_at = r.pressed_before = 0; }
bool contains(const Region& r, int32_t x, int32_t y) { return mouse_hooks.finds ? mouse_hooks.finds(r, x, y) : r.contains(x, y); }
bool is_hit(const Region& r, int32_t x, int32_t y) { return r.with_mouse && contains(r, x, y); }

void press(uint32_t button, uint32_t flags, int32_t x, int32_t y) {
    if (!g_handlers.button_down) return;
    const uint32_t now = g_clock();
    bool used = false;
    for (Region* r = g_top.get(); r; r = r->below.get()) {
        if (!is_hit(*r, x, y)) { forget_press(*r); continue; }
        r->button_before = r->button;
        r->button = button;
        r->pressed_before = r->pressed_at;
        r->pressed_at = now;
        if (!used) used = ask(g_handlers.button_down, *r, button, flags, x, y);
    }
}
void lift(uint32_t button, uint32_t flags, int32_t x, int32_t y) {
    if (!g_handlers.button_up || !g_handlers.click) return;
    const uint32_t now = g_clock();
    Region* r = g_top.get();
    for (bool used = false; r && !used; r = r->below.get()) used = ask(g_handlers.button_up, *r, button, flags, x, y);
    for (; r; r = r->below.get()) if (!is_hit(*r, x, y)) forget_press(*r);

    constexpr int32_t kDoubleClick = 500;         // milliseconds from the first press to the second release
    for (r = g_top.get(); r; r = r->below.get()) {
        if (!is_hit(*r, x, y) || r->button != button) continue;
        const bool twice = r->pressed_before && r->button_before == button && int32_t(now - r->pressed_before) <= kDoubleClick;
        if (twice && ask(g_handlers.double_click, *r, button, flags, x, y)) return;
        if (ask(g_handlers.click, *r, button, flags, x, y)) return;
    }
}
} // namespace

void set_input_clock(uint32_t (*clock)()) { g_clock = clock; }
void set_input_handlers(const InputHandlers* handlers) {
    if (handlers) g_handlers = *handlers;
    else report("SetInputHandlers: no handlers");
}
void start_input() { g_started = true; }
void stop_input() { g_started = false; }
bool input_started() { return g_started; }

Region* create_region(addr owner, int32_t left, int32_t top, int32_t width, int32_t height) {
    Region* const r = make<Region>();
    if (!r) { report("CreateRegion: no memory"); return nullptr; }
    r->left = left;
    r->top = top;
    r->width = width;
    r->height = height;
    r->owner = owner;
    append(r);
    g_all_know_mouse = false;
    return r;
}
void destroy_region(Region* r) {
    if (!r) { report("DestroyRegion: no region"); return; }
    unlink(r);
    addr block = guest::to_guest(r);
    release(block);
}
void destroy_regions() { while (g_top) destroy_region(g_top.get()); }
void move_region(Region* r, int32_t left, int32_t top, int32_t width, int32_t height) {
    if (!r) { report("MoveRegion: no region"); return; }
    r->left = left;
    r->top = top;
    r->width = width;
    r->height = height;
    if (contains(*r, g_mouse_x, g_mouse_y) != r->with_mouse) r->knows_mouse = g_all_know_mouse = false;
}
addr compare_region(const Region* a, const Region* b) {
    if (!a || !b) return 0;
    const bool overlap = b->left < a->left + a->width && a->left < b->left + b->width && b->top < a->top + a->height && a->top < b->top + b->height;
    return overlap ? a->owner : 0;
}
Region* last_region() { return g_top.get(); }
Region* previous_region(const Region* r) { return r ? r->below.get() : nullptr; }
void order_region(Region* r) {
    if (!r) return;
    unlink(r);
    append(r);
}
void tell_new_regions() {
    if (g_all_know_mouse) return;
    g_all_know_mouse = true;
    const int32_t x = g_mouse_x, y = g_mouse_y;
    for (Region* r = g_bottom.get(); r; r = r->above.get()) {
        if (r->knows_mouse) continue;
        send_mouse_move(0, x, y);
        r->knows_mouse = true;
    }
}

uint32_t supported_joysticks() { return 2; }
bool valid_joystick(uint32_t) { return false; }
addr create_joystick(uint32_t number) { report("CreateJoystick: there is no joystick {}", number); return 0; }
void destroy_joystick(addr) { report("DestroyJoystick: no joystick"); }
uint32_t set_joystick_emulation(addr, uint32_t) { report("SetJoystickEmulation: no joystick"); return 0; }

bool key_pressed(uint32_t key) { return key_down(key); }
bool map_control_keys(uint32_t key, uint32_t flags, uint32_t* function, uint32_t* rest) {
    constexpr uint32_t kTab = 9, kF1 = 0x70, kF10 = 0x79, kModifiers = kWithShift | kWithControl | kWithAlt | kWithWindows;
    constexpr uint32_t kNextField = 9, kStartMenu = 5, kHelp = 0x2f, kQuit = 6, kMenuBar = 7, kContextMenu = 0x5d;
    const auto is = [&](uint32_t f, uint32_t r) { *function = f; *rest = r; return true; };
    const uint32_t with = flags & kModifiers;
    switch (key) {
    case kTab: return is(kNextField, 0);
    case kLeftWindowsKey: case kRightWindowsKey: return is(kStartMenu, flags & kWithWindows);
    case kF1: return is(kHelp, flags);
    case kF4Key: return with == kWithAlt && is(kQuit, 0);
    case kF10: return (with == 0 && is(kMenuBar, 0)) || (with == kWithAlt && is(kContextMenu, 0));
    default: return false;
    }
}

bool send_key(uint32_t key, bool down) {
    const addr handler = down ? g_handlers.key_down : g_handlers.key_up;
    if (!handler) return false;
    uint32_t flags = 0;                           // of the other keys that are down
    if (key != kShiftKey && key_down(kShiftKey)) flags |= kWithShift;
    if (key != kControlKey && key_down(kControlKey)) flags |= kWithControl;
    if (key != kAltKey && key_down(kAltKey)) flags |= kWithAlt;
    if (key != kLeftWindowsKey && key != kRightWindowsKey) flags |= windows_flag();
    for (const Region* r = g_top.get(); r; r = r->below.get()) if (ask(handler, *r, key, flags, 0, 0)) return true;
    return false;
}
void send_character(uint32_t c) {
    for (const Region* r = g_top.get(); r; r = r->below.get()) if (ask(g_handlers.character, *r, c, 0, 0, 0)) return;
}
void send_button(uint32_t button, uint32_t flags, bool down, int32_t x, int32_t y) { (down ? press : lift)(button, all_flags(button, flags), x, y); }
void send_mouse_move(uint32_t flags, int32_t x, int32_t y) {
    g_mouse_x = x;
    g_mouse_y = y;
    if (!g_handlers.mouse_enter || !g_handlers.mouse_leave || !g_handlers.mouse_move) return;
    flags = all_flags(0, flags);
    // The handlers may move the mouse, so its place is read again each time.
    for (Region* r = g_bottom.get(); r; r = r->above.get()) {
        if (contains(*r, g_mouse_x, g_mouse_y) || !r->with_mouse) continue;
        r->with_mouse = false;
        ask(g_handlers.mouse_leave, *r, 0, flags, g_mouse_x, g_mouse_y);
    }
    for (Region* r = g_bottom.get(); r; r = r->above.get()) {
        if (!contains(*r, g_mouse_x, g_mouse_y) || r->with_mouse) continue;
        r->with_mouse = true;
        ask(g_handlers.mouse_enter, *r, 0, flags, g_mouse_x, g_mouse_y);
    }
    for (const Region* r = g_top.get(); r; r = r->below.get())
        if (is_hit(*r, g_mouse_x, g_mouse_y) && ask(g_handlers.mouse_move, *r, 0, flags, g_mouse_x, g_mouse_y)) return;
}
void check_windows_keys() {
    if (!g_started) return;
    const auto check = [](uint32_t key, bool& was_down) {
        const bool down = key_down(key), lifted = was_down && !down;
        was_down = down;
        if (lifted) send_key(key, false);
    };
    check(kLeftWindowsKey, g_left_windows);
    check(kRightWindowsKey, g_right_windows);
}
} // namespace hgn::platform
