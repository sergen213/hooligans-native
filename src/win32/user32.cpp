// One real window, per-thread message queues, and the messages the game's window procedure reacts to.
#include "win32/internal.h"
#include "win32/pixels.h"
#include <array>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <utility>

namespace hgn::win32 {
namespace {
enum : uint32_t {
    WM_CREATE = 1, WM_DESTROY = 2, WM_MOVE = 3, WM_SIZE = 5, WM_ACTIVATE = 6, WM_SETFOCUS = 7, WM_KILLFOCUS = 8, WM_SETTEXT = 0xc, WM_PAINT = 0xf, WM_CLOSE = 0x10,
    WM_QUIT = 0x12, WM_ERASEBKGND = 0x14, WM_SHOWWINDOW = 0x18, WM_ACTIVATEAPP = 0x1c, WM_SETCURSOR = 0x20, WM_NCCREATE = 0x81, WM_NCDESTROY = 0x82, WM_NCACTIVATE = 0x86,
    WM_KEYDOWN = 0x100, WM_KEYUP = 0x101, WM_CHAR = 0x102, WM_SYSKEYDOWN = 0x104, WM_SYSKEYUP = 0x105,
    WM_MOUSEMOVE = 0x200, WM_LBUTTONDOWN = 0x201, WM_RBUTTONDOWN = 0x204, WM_MBUTTONDOWN = 0x207, WM_MOUSEWHEEL = 0x20a,
};
struct Msg { uint32_t hwnd, message, wparam, lparam, time; int32_t x, y; };
static_assert(sizeof(Msg) == 28);
struct Sent { uint32_t hwnd, message, wparam, lparam, result = 0; bool done = false; };
struct Queue { std::deque<Msg> posted; std::deque<Sent*> sent; bool fresh = false, quit = false; uint32_t quit_code = 0; };

struct WndClass { uint32_t style; addr proc; int32_t cls_extra, wnd_extra; uint32_t instance, icon, cursor, brush; addr menu, name; };
struct Class { WndClass c; std::string name; };
struct Window { uint32_t hwnd = 0, thread = 0; Class* cls = nullptr; int32_t x = 0, y = 0, w = 0, h = 0; uint32_t style = 0, ex_style = 0, user_data = 0; bool visible = false; };

std::mutex g_mutex;                    // guards everything below
std::condition_variable g_cv;
std::map<uint32_t, Queue> g_queues;    // by guest thread id
std::map<std::string, std::unique_ptr<Class>> g_classes;
Window g_window;
std::atomic<uint32_t> g_hwnd{0};
uint32_t g_update = 0;                 // the window needs WM_PAINT
uint32_t g_buttons = 0;
int32_t g_mouse_x = 0, g_mouse_y = 0;
std::map<uint32_t, std::function<void()>> g_tasks; // waiting for their message, by wparam
uint32_t g_next_task = 1;
constexpr uint32_t kTaskMessage = 0x43f;  // free for our use: the network library of the game had 0x400 to 0x43f
uint32_t g_capture = 0;
std::atomic<uint32_t> g_cursor{0x7f00};
std::array<std::atomic<bool>, 256> g_keys{}, g_toggles{};
// The engine learns of Shift and Ctrl only from the flags of a mouse message (MK_SHIFT, MK_CONTROL).
uint32_t mouse_flags(uint32_t buttons) { return buttons | (g_keys[0x10] ? 4u : 0u) | (g_keys[0x11] ? 8u : 0u); }
constexpr uint32_t kDesktop = 0x10014, kWindow = 0x20058, kDc = 0x31001;

uint32_t make_lparam(int32_t x, int32_t y) { return uint32_t(uint16_t(x)) | uint32_t(uint16_t(y)) << 16; }

uint32_t call_proc(uint32_t hwnd, uint32_t m, uint32_t w, uint32_t l) {
    addr proc = 0;
    { std::lock_guard k(g_mutex); if (hwnd == g_window.hwnd && g_window.cls) proc = g_window.cls->c.proc; }
    return proc ? call(proc, {hwnd, m, w, l}) : 0;
}
void post(const Msg& m) { // to the window's thread
    {
        std::lock_guard k(g_mutex);
        if (!g_window.hwnd) return;
        Queue& q = g_queues[g_window.thread];
        // Windows creates one WM_MOUSEMOVE per retrieval however fast the mouse reports.
        if (m.message == WM_MOUSEMOVE && !q.posted.empty() && q.posted.back().message == WM_MOUSEMOVE) q.posted.back() = m;
        else q.posted.push_back(m);
        q.fresh = true;
    }
    g_cv.notify_all();
}
void run_sent(std::unique_lock<std::mutex>& k, Queue& q) {
    while (!q.sent.empty()) {
        Sent* s = q.sent.front();
        q.sent.pop_front();
        k.unlock();
        const uint32_t r = call_proc(s->hwnd, s->message, s->wparam, s->lparam);
        k.lock();
        s->result = r; s->done = true;
        g_cv.notify_all();
    }
}
// Fetches the next message in the filter; with the lock held.
bool next(Queue& q, Msg* out, uint32_t lo, uint32_t hi, bool remove) {
    const auto in = [&](uint32_t m) { return (!lo && !hi) || (m >= lo && m <= hi); };
    for (auto it = q.posted.begin(); it != q.posted.end(); ++it)
        if (in(it->message)) { *out = *it; if (remove) q.posted.erase(it); return true; }
    if (q.quit) { *out = {0, WM_QUIT, q.quit_code, 0, now_ms(), 0, 0}; if (remove) q.quit = false; return true; }
    if (g_update && g_window.thread == current_thread_id() && in(WM_PAINT)) { *out = {g_window.hwnd, WM_PAINT, 0, 0, now_ms(), g_mouse_x, g_mouse_y}; return true; }
    return false;
}

uint32_t PeekMessageA(Msg* out, uint32_t, uint32_t lo, uint32_t hi, uint32_t flags) {
    std::unique_lock k(g_mutex);
    Queue& q = g_queues[current_thread_id()];
    run_sent(k, q);
    q.fresh = false;
    return next(q, out, lo, hi, flags & 1);
}
int32_t GetMessageA(Msg* out, uint32_t, uint32_t lo, uint32_t hi) {
    std::unique_lock k(g_mutex);
    Queue& q = g_queues[current_thread_id()];
    for (;;) {
        run_sent(k, q);
        q.fresh = false;
        if (next(q, out, lo, hi, true)) return out->message != WM_QUIT;
        if (has_exited()) { *out = {}; out->message = WM_QUIT; return 0; }
        g_cv.wait_for(k, std::chrono::milliseconds(100));
    }
}
uint32_t WaitMessage() {
    std::unique_lock k(g_mutex);
    Queue& q = g_queues[current_thread_id()];
    while (!q.fresh && q.sent.empty() && !q.quit && !has_exited()) g_cv.wait_for(k, std::chrono::milliseconds(100));
    return 1;
}
uint32_t TranslateMessage(const Msg* m) { return m->message == WM_KEYDOWN || m->message == WM_SYSKEYDOWN; } // characters come from post_text
uint32_t DispatchMessageA(const Msg* m) {
    if (m->hwnd && m->message == kTaskMessage) {
        std::unique_lock k(g_mutex);
        const auto task = g_tasks.extract(m->wparam);
        k.unlock();
        if (task) { task.mapped()(); return 0; }
    }
    const uint32_t r = m->hwnd ? call_proc(m->hwnd, m->message, m->wparam, m->lparam) : 0;
    return r;
}
uint32_t SendMessageA(uint32_t hwnd, uint32_t m, uint32_t w, uint32_t l) {
    if (!hwnd || hwnd != g_hwnd) return 0;
    std::unique_lock k(g_mutex);
    if (g_window.thread == current_thread_id()) { k.unlock(); return call_proc(hwnd, m, w, l); }
    Sent s{hwnd, m, w, l};
    Queue& q = g_queues[g_window.thread];
    q.sent.push_back(&s);
    q.fresh = true;
    g_cv.notify_all();
    while (!s.done) {
        if (has_exited()) { std::erase(q.sent, &s); return 0; }
        run_sent(k, g_queues[current_thread_id()]); // the receiver may send back while we wait
        g_cv.wait_for(k, std::chrono::milliseconds(100));
    }
    return s.result;
}
uint32_t PostMessageA(uint32_t hwnd, uint32_t m, uint32_t w, uint32_t l) {
    if (!hwnd || hwnd != g_hwnd) return 0;
    post({hwnd, m, w, l, now_ms(), g_mouse_x, g_mouse_y});
    return 1;
}
void PostQuitMessage(uint32_t code) {
    { std::lock_guard k(g_mutex); Queue& q = g_queues[current_thread_id()]; q.quit = q.fresh = true; q.quit_code = code; }
    g_cv.notify_all();
}

uint32_t RegisterClassA(const WndClass* c) {
    std::lock_guard k(g_mutex);
    auto cls = std::make_unique<Class>(Class{*c, ptr<char>(c->name)});
    g_classes[cls->name] = std::move(cls);
    return 0xc001;
}
uint32_t UnregisterClassA(const char*, uint32_t) { return 1; }
uint32_t CreateWindowExA(uint32_t ex, const char* cls, const char* title, uint32_t style, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t, uint32_t, uint32_t instance, uint32_t param) {
    {
        std::lock_guard k(g_mutex);
        const auto it = to_guest(cls) < 0x10000 ? g_classes.end() : g_classes.find(cls);
        if (it == g_classes.end() || g_window.hwnd) { log::error(Cat::Compat, "unsupported CreateWindowExA"); set_last_error(1407); return 0; }
        g_window = {kWindow, current_thread_id(), it->second.get(), x, y, w, h, style, ex};
        g_queues[g_window.thread];
        g_hwnd = kWindow;
    }
    const uint32_t cs[12] = {param, instance, 0, 0, uint32_t(h), uint32_t(w), uint32_t(y), uint32_t(x), style, to_guest(title), to_guest(cls), ex};
    const addr block = alloc(sizeof cs);
    std::memcpy(ptr(block), cs, sizeof cs);
    const bool ok = call_proc(kWindow, WM_NCCREATE, 0, block) && int32_t(call_proc(kWindow, WM_CREATE, 0, block)) != -1;
    guest::free(block);
    if (!ok) { std::lock_guard k(g_mutex); g_window = {}; g_hwnd = 0; return 0; }
    call_proc(kWindow, WM_SIZE, 0, make_lparam(w, h));
    call_proc(kWindow, WM_MOVE, 0, make_lparam(x, y));
    return kWindow;
}
void activate(bool on) {
    call_proc(kWindow, WM_ACTIVATEAPP, on, 0);
    call_proc(kWindow, WM_NCACTIVATE, on, 0);
    call_proc(kWindow, WM_ACTIVATE, on, 0);
    call_proc(kWindow, on ? WM_SETFOCUS : WM_KILLFOCUS, 0, 0);
}
uint32_t ShowWindow(uint32_t hwnd, uint32_t how) {
    if (hwnd != g_hwnd || !hwnd) return 0;
    bool was, now = how != 0;
    { std::lock_guard k(g_mutex); was = std::exchange(g_window.visible, now); if (now && !was) g_update = 1; }
    if (now && !was) { call_proc(hwnd, WM_SHOWWINDOW, 1, 0); activate(true); }
    return was;
}
uint32_t DestroyWindow(uint32_t hwnd) {
    if (hwnd != g_hwnd || !hwnd) return 0;
    call_proc(hwnd, WM_DESTROY, 0, 0);
    call_proc(hwnd, WM_NCDESTROY, 0, 0);
    std::lock_guard k(g_mutex);
    g_window = {}; g_hwnd = 0; g_update = 0;
    return 1;
}
uint32_t DefWindowProcA(uint32_t hwnd, uint32_t m, uint32_t w, uint32_t) {
    switch (m) {
    case WM_NCCREATE: case WM_ERASEBKGND: case WM_NCACTIVATE: return 1;
    case WM_CLOSE: DestroyWindow(hwnd); return 0;
    case WM_PAINT: { std::lock_guard k(g_mutex); g_update = 0; return 0; }
    case WM_SYSKEYDOWN: if (w == 0x73) PostMessageA(hwnd, WM_CLOSE, 0, 0); return 0;
    default: return 0;
    }
}
struct Point { int32_t x, y; };
struct PaintStruct { uint32_t hdc, erase; WinRect rc; uint32_t rest[10]; };
uint32_t BeginPaint(uint32_t, PaintStruct* p) {
    std::lock_guard k(g_mutex);
    *p = {kDc, 0, {0, 0, g_window.w, g_window.h}, {}};
    g_update = 0;
    return kDc;
}
uint32_t EndPaint(uint32_t, const PaintStruct*) { return 1; }
uint32_t GetUpdateRect(uint32_t, WinRect* r, uint32_t) { std::lock_guard k(g_mutex); if (r) *r = g_update ? WinRect{0, 0, g_window.w, g_window.h} : WinRect{}; return g_update; }
uint32_t UpdateWindow(uint32_t hwnd) { bool need; { std::lock_guard k(g_mutex); need = g_update; } if (need && hwnd == g_hwnd) SendMessageA(hwnd, WM_PAINT, 0, 0); return 1; }
uint32_t GetWindowRect(uint32_t hwnd, WinRect* r) {
    std::lock_guard k(g_mutex);
    *r = hwnd == g_window.hwnd && hwnd ? WinRect{g_window.x, g_window.y, g_window.x + g_window.w, g_window.y + g_window.h} : WinRect{0, 0, g_options.screen_width, g_options.screen_height};
    return 1;
}
uint32_t GetClientRect(uint32_t hwnd, WinRect* r) { GetWindowRect(hwnd, r); r->right -= r->left; r->bottom -= r->top; r->left = r->top = 0; return 1; }
uint32_t ClientToScreen(uint32_t, Point*) { return 1; } // the window covers the whole guest screen
uint32_t ScreenToClient(uint32_t, Point*) { return 1; }
uint32_t MoveWindow(uint32_t hwnd, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t) { std::lock_guard k(g_mutex); if (hwnd == g_window.hwnd) { g_window.x = x; g_window.y = y; g_window.w = w; g_window.h = h; } return 1; }
uint32_t SetWindowPos(uint32_t, uint32_t, int32_t, int32_t, int32_t, int32_t, uint32_t) { return 1; }
uint32_t SetWindowTextA(uint32_t, const char*) { return 1; }
uint32_t GetWindowLongA(uint32_t hwnd, int32_t i) {
    std::lock_guard k(g_mutex);
    if (hwnd != g_window.hwnd) return 0;
    return i == -21 ? g_window.user_data : i == -16 ? g_window.style : i == -20 ? g_window.ex_style : i == -4 ? g_window.cls->c.proc : 0;
}
uint32_t SetWindowLongA(uint32_t hwnd, int32_t i, uint32_t v) {
    std::lock_guard k(g_mutex);
    if (hwnd != g_window.hwnd) return 0;
    switch (i) { case -21: return std::exchange(g_window.user_data, v); case -16: return std::exchange(g_window.style, v); case -20: return std::exchange(g_window.ex_style, v); case -4: return std::exchange(g_window.cls->c.proc, v); default: return 0; }
}
uint32_t SetClassLongA(uint32_t hwnd, int32_t i, uint32_t v) {
    std::lock_guard k(g_mutex);
    if (hwnd != g_window.hwnd || !g_window.cls) return 0;
    if (i == -12) return std::exchange(g_window.cls->c.cursor, v);
    if (i == -24) return std::exchange(g_window.cls->c.proc, v);
    return 0;
}
uint32_t GetDlgItem(uint32_t, uint32_t) { return 0; }
uint32_t GetDesktopWindow() { return kDesktop; }
uint32_t GetForegroundWindow() { return g_hwnd; }
uint32_t SetForegroundWindow(uint32_t) { return 1; }
uint32_t SetFocus(uint32_t) { return g_hwnd; }
uint32_t IsWindowVisible(uint32_t hwnd) { std::lock_guard k(g_mutex); return hwnd == g_window.hwnd && g_window.visible; }
uint32_t IsIconic(uint32_t) { return 0; }
uint32_t GetWindow(uint32_t, uint32_t) { return 0; }
uint32_t GetTopWindow(uint32_t) { return g_hwnd; }
uint32_t GetSystemMenu(uint32_t, uint32_t) { return 0x41001; }
uint32_t CheckMenuItem(uint32_t, uint32_t, uint32_t) { return 0; }
uint32_t GetDC(uint32_t) { return kDc; }
uint32_t ReleaseDC(uint32_t, uint32_t) { return 1; }
uint32_t GetSystemMetrics(uint32_t i) { return i == 0 ? uint32_t(g_options.screen_width) : i == 1 ? uint32_t(g_options.screen_height) : i == 19 ? 1 : 0; }
uint32_t SetRect(WinRect* r, int32_t a, int32_t b, int32_t c, int32_t d) { if (!r) return 0; *r = {a, b, c, d}; return 1; } // the sprite cursor passes NULL (0x51ed46)
uint32_t SetCapture(uint32_t hwnd) { return std::exchange(g_capture, hwnd); }
uint32_t ReleaseCapture() { g_capture = 0; return 1; }
uint32_t LoadCursorA(uint32_t, uint32_t id) { return id; }
uint32_t SetCursor(uint32_t c) { const uint32_t old = g_cursor.exchange(c); if (old != c) g_host->set_cursor(c); return old; }
int32_t ShowCursor(uint32_t show) { static std::atomic<int32_t> n{0}; return show ? ++n : --n; }
uint32_t SetCursorPos(int32_t x, int32_t y) {
    uint32_t b;
    { std::lock_guard k(g_mutex); g_mouse_x = x; g_mouse_y = y; b = mouse_flags(g_buttons); }
    g_host->warp_mouse(x, y);
    post({g_hwnd, WM_MOUSEMOVE, b, make_lparam(x, y), now_ms(), x, y}); // Windows reports programmatic moves too
    return 1;
}
uint32_t GetAsyncKeyState(uint32_t vk) { return vk < 256 && g_keys[vk] ? 0x8000 : 0; }
uint32_t GetKeyState(uint32_t vk) { return vk < 256 ? (g_keys[vk] ? 0xff80u : 0u) | (g_toggles[vk] ? 1u : 0u) : 0; }
uint32_t GetCursorPos(Point* p) { std::lock_guard k(g_mutex); *p = {g_mouse_x, g_mouse_y}; return 1; }
uint32_t LoadIconA(uint32_t, uint32_t id) { return id < 0x10000 ? id : 0x7f00; }
uint32_t FindWindowA(const char*, const char*) { return g_hwnd; }
uint32_t CallWindowProcA(addr proc, uint32_t hwnd, uint32_t m, uint32_t w, uint32_t l) { return proc ? call(proc, {hwnd, m, w, l}) : 0; }
// The engine hooks the keyboard to notice Alt+Tab and the Windows keys, which the desktop handles here.
uint32_t SetWindowsHookExA(uint32_t, addr, uint32_t, uint32_t) { return 0x51001; }
uint32_t UnhookWindowsHookEx(uint32_t) { return 1; }
uint32_t CallNextHookEx(uint32_t, uint32_t, uint32_t, uint32_t) { return 0; }
uint32_t SystemParametersInfoA(uint32_t, uint32_t, uint32_t, uint32_t) { return 1; }
uint32_t MessageBeep(uint32_t) { return 1; }
uint32_t MessageBoxA(uint32_t, const char* text, const char* caption, uint32_t flags) { return uint32_t(g_host->message_box(to_utf8(text), caption ? to_utf8(caption) : "Hooligans", flags)); }
uint32_t GetActiveWindow() { return g_hwnd; }
uint32_t GetLastActivePopup(uint32_t hwnd) { return hwnd; }
} // namespace

void post_message(uint32_t hwnd, uint32_t m, uint32_t w, uint32_t l) { post({hwnd, m, w, l, now_ms(), 0, 0}); }
void post_task(std::function<void()> task) {
    uint32_t id;
    { std::lock_guard k(g_mutex); g_tasks.emplace(id = g_next_task++, std::move(task)); }
    post_message(g_hwnd, kTaskMessage, id, 0);
}
bool window_ready() { std::lock_guard k(g_mutex); return g_window.hwnd && g_window.visible; }

void post_mouse_move(int x, int y) {
    uint32_t b;
    { std::lock_guard k(g_mutex); if (x == g_mouse_x && y == g_mouse_y) return; g_mouse_x = x; g_mouse_y = y; b = mouse_flags(g_buttons); }
    post({g_hwnd, WM_MOUSEMOVE, b, make_lparam(x, y), now_ms(), x, y});
}
void post_mouse_button(Button b, bool down, int x, int y) {
    constexpr uint32_t masks[] = {1, 2, 0x10}, first[] = {WM_LBUTTONDOWN, WM_RBUTTONDOWN, WM_MBUTTONDOWN}, vks[] = {1, 2, 4};
    const int i = int(b);
    uint32_t state;
    { std::lock_guard k(g_mutex); g_buttons = down ? g_buttons | masks[i] : g_buttons & ~masks[i]; state = mouse_flags(g_buttons); g_mouse_x = x; g_mouse_y = y; }
    g_keys[vks[i]] = down;
    post({g_hwnd, first[i] + (down ? 0 : 1), state, make_lparam(x, y), now_ms(), x, y});
}
void post_mouse_wheel(int delta, int x, int y) {
    uint32_t b; { std::lock_guard k(g_mutex); b = mouse_flags(g_buttons); }
    post({g_hwnd, WM_MOUSEWHEEL, uint32_t(uint16_t(int16_t(delta))) << 16 | b, make_lparam(x, y), now_ms(), x, y});
}
void post_key(uint32_t vk, uint32_t scan, bool extended, bool down, bool repeat) {
    if (vk >= 256) return;
    const bool alt = g_keys[0x12] && !g_keys[0x11];
    g_keys[vk] = down;
    if (down && !repeat) g_toggles[vk] = !g_toggles[vk];
    const bool sys = alt || vk == 0x12;
    const uint32_t l = 1 | (scan & 0xff) << 16 | uint32_t(extended) << 24 | uint32_t(alt) << 29 | uint32_t(repeat || !down) << 30 | uint32_t(!down) << 31;
    post({g_hwnd, (sys ? WM_SYSKEYDOWN : WM_KEYDOWN) + (down ? 0u : 1u), vk, l, now_ms(), g_mouse_x, g_mouse_y});
    // Control characters are not text input, but TranslateMessage would have produced them.
    if (down && !sys && (vk == 8 || vk == 9 || vk == 13 || vk == 27)) post({g_hwnd, WM_CHAR, vk, l, now_ms(), g_mouse_x, g_mouse_y});
}
void post_text(std::string_view utf8) {
    for (const char c : to_cp1252(utf8)) if (uint8_t(c) >= 32) post({g_hwnd, WM_CHAR, uint8_t(c), 1, now_ms(), g_mouse_x, g_mouse_y});
}
void post_control_char(uint32_t c) { post({g_hwnd, WM_CHAR, c, 1, now_ms(), g_mouse_x, g_mouse_y}); }
void post_focus(bool focused) {
    if (!focused) for (auto& k : g_keys) k = false;
    // The game must not see a deactivation: it would stop presenting while the simulation continues (0x5244f5).
    if (focused) post({g_hwnd, WM_ACTIVATEAPP, 1, 0, now_ms(), 0, 0});
}
void post_close() { post({g_hwnd, WM_CLOSE, 0, 0, now_ms(), 0, 0}); }
bool key_down(uint32_t vk) { return vk < 256 && g_keys[vk]; }

void register_user32() {
    constexpr const char* u = "user32";
    HGN_EXPORT(u, PeekMessageA); HGN_EXPORT(u, GetMessageA); HGN_EXPORT(u, WaitMessage); HGN_EXPORT(u, TranslateMessage); HGN_EXPORT(u, DispatchMessageA);
    HGN_EXPORT(u, SendMessageA); HGN_EXPORT(u, PostMessageA); HGN_EXPORT(u, PostQuitMessage); HGN_EXPORT(u, RegisterClassA); HGN_EXPORT(u, UnregisterClassA);
    HGN_EXPORT(u, CreateWindowExA); HGN_EXPORT(u, ShowWindow); HGN_EXPORT(u, DestroyWindow); HGN_EXPORT(u, DefWindowProcA); HGN_EXPORT(u, BeginPaint); HGN_EXPORT(u, EndPaint);
    HGN_EXPORT(u, GetUpdateRect); HGN_EXPORT(u, UpdateWindow); HGN_EXPORT(u, GetWindowRect); HGN_EXPORT(u, GetClientRect); HGN_EXPORT(u, ClientToScreen); HGN_EXPORT(u, ScreenToClient);
    HGN_EXPORT(u, MoveWindow); HGN_EXPORT(u, SetWindowPos); HGN_EXPORT(u, SetWindowTextA); HGN_EXPORT(u, GetWindowLongA); HGN_EXPORT(u, SetWindowLongA); HGN_EXPORT(u, SetClassLongA);
    HGN_EXPORT(u, GetDlgItem); HGN_EXPORT(u, GetDesktopWindow); HGN_EXPORT(u, GetForegroundWindow); HGN_EXPORT(u, SetForegroundWindow); HGN_EXPORT(u, SetFocus); HGN_EXPORT(u, IsWindowVisible);
    HGN_EXPORT(u, IsIconic); HGN_EXPORT(u, GetWindow); HGN_EXPORT(u, GetTopWindow); HGN_EXPORT(u, GetSystemMenu); HGN_EXPORT(u, CheckMenuItem); HGN_EXPORT(u, GetDC); HGN_EXPORT(u, ReleaseDC);
    HGN_EXPORT(u, GetSystemMetrics); HGN_EXPORT(u, SetRect); HGN_EXPORT(u, SetCapture); HGN_EXPORT(u, ReleaseCapture); HGN_EXPORT(u, LoadCursorA); HGN_EXPORT(u, SetCursor); HGN_EXPORT(u, ShowCursor);
    HGN_EXPORT(u, SetCursorPos); HGN_EXPORT(u, GetAsyncKeyState); HGN_EXPORT(u, MessageBeep); HGN_EXPORT(u, MessageBoxA); HGN_EXPORT(u, GetActiveWindow); HGN_EXPORT(u, GetLastActivePopup);
    HGN_EXPORT(u, GetKeyState); HGN_EXPORT(u, GetCursorPos); HGN_EXPORT(u, LoadIconA); HGN_EXPORT(u, FindWindowA); HGN_EXPORT(u, CallWindowProcA); HGN_EXPORT(u, SetWindowsHookExA);
    HGN_EXPORT(u, UnhookWindowsHookEx); HGN_EXPORT(u, CallNextHookEx); HGN_EXPORT(u, SystemParametersInfoA);
}
} // namespace hgn::win32
