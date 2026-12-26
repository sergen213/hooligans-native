#include "app/display.h"
#include "app/box.h"
#include "app/keys.h"
#include "app/script.h"
#include "core/log.h"
#include "formats/png.h"
#include "game/game.h"
#include "game/state.h"
#include "platform/events.h"
#include "runtime/guest.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <ctime>
#include <thread>
#include <utility>

namespace fs = std::filesystem;
namespace hgn::app {
using clock = std::chrono::steady_clock;

Display::Display(const Settings& s, const Paths& p) : settings_(s), paths_(p), overlay_on_(s.overlay) {}
Display::~Display() { close(); }
void Display::close() {
    release_canvas();
    if (pad_) SDL_CloseGamepad(pad_);
    SDL_DestroyCursor(native_cursor_);
    pad_ = nullptr; native_cursor_ = nullptr;
}
void Display::release_canvas() {
    if (canvas_) {
        overlay_.release(*canvas_);
        if (layer_) canvas_->destroy_layer(layer_);
        if (white_) canvas_->destroy_texture(white_);
    }
    layer_ = 0;
    white_ = 0;
    canvas_.reset();
    if (window_) SDL_DestroyWindow(window_);
    window_ = nullptr;
}

bool Display::open(std::string& error) {
    SDL_SetHint(SDL_HINT_APP_ID, "hooligans-native");
    SDL_SetHint(SDL_HINT_APP_NAME, "Hooligans: Storm Over Europe");
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
    if (!SDL_Init(SDL_INIT_VIDEO)) { error = std::string("no display: ") + SDL_GetError(); return false; }
    if (settings_.controller && !SDL_InitSubSystem(SDL_INIT_GAMEPAD)) log::warn(log::Cat::Input, "no controller support: {}", SDL_GetError());
    wake_event_ = SDL_RegisterEvents(1);
    SDL_HideCursor(); // the game draws its pointer; update_cursor() shows a native one when that is chosen
    return create_canvas(error);
}
bool Display::create_canvas(std::string& error) {
    WindowRequest r;
    r.title = "Hooligans: Storm Over Europe";
    r.mode = settings_.window_mode; r.display = settings_.display; r.vsync = settings_.vsync;
    r.w = settings_.width; r.h = settings_.height;
    if (r.w <= 0 || r.h <= 0) {
        // The largest whole multiple of the original size that leaves room for panels and decorations.
        SDL_Rect area{0, 0, 1280, 800};
        int n = 0;
        SDL_DisplayID* ids = SDL_GetDisplays(&n);
        if (n > 0) SDL_GetDisplayUsableBounds(ids[std::clamp(settings_.display, 0, n - 1)], &area);
        SDL_free(ids);
        const int k = std::max(1, std::min((area.w - 40) / 800, (area.h - 60) / 600));
        r.h = 600 * k;
        r.w = settings_.aspect == Aspect::Wide ? std::min(area.w - 40, r.h * 16 / 9) : 800 * k;
    }
    WindowCanvas wc = create_window_and_canvas(r, settings_.renderer);
    if (!wc.canvas) { error = wc.error; return false; }
    if (!wc.error.empty()) log::warn(log::Cat::Renderer, "{}", wc.error);
    window_ = wc.window;
    canvas_ = std::move(wc.canvas);
    SDL_SetWindowMinimumSize(window_, 400, 300);
    SDL_GetWindowSizeInPixels(window_, &win_w_, &win_h_);
    SDL_StartTextInput(window_);
    SDL_SetWindowMouseGrab(window_, settings_.confine_cursor);
    log::info(log::Cat::Renderer, "{} window {}x{} px", renderer_name(), win_w_, win_h_);
    return true;
}
std::string Display::renderer_name() const { if (!canvas_) return "none"; const auto s = canvas_->stats(); return s.backend + " (" + s.device + ")"; }

// ---- guest side ----------------------------------------------------------------------------------------------
void Display::wake() {
    if (wake_pending_.exchange(true)) return;
    SDL_Event e{};
    e.type = wake_event_;
    SDL_PushEvent(&e);
}
void Display::present(const platform::Frame& f) { if (frames_.store(f, game::scene())) wake(); }
void Display::set_cursor(uint32_t) {}                  // the engine's own window cursor is always hidden behind its drawn one
void Display::warp_mouse(int x, int y) {
    script_pointer_warped(x, y);
    on_main([this, x, y] {
        guest_x_ = x; guest_y_ = y;
        const Layout l = layout();
        const float density = SDL_GetWindowPixelDensity(window_);
        SDL_WarpMouseInWindow(window_, float(l.window_x(x + 0.5) / density), float(l.window_y(y + 0.5) / density));
    });
}
int Display::message_box(std::string_view text, std::string_view caption, uint32_t flags) {
    const auto answer = std::make_shared<std::promise<int>>(); // the caller may give up first when the game is told to exit
    auto result = answer->get_future();
    on_main([this, answer, t = std::string(text), c = std::string(caption), flags] {
        const uint32_t kind = flags & 0xf; // 1 OK/Cancel, 4 Yes/No
        const SDL_MessageBoxButtonData yes_no[] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 7, "No"}, {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 6, "Yes"}};
        const SDL_MessageBoxButtonData ok_cancel[] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 2, "Cancel"}, {SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT, 1, "OK"}};
        const SDL_MessageBoxButtonData ok[] = {{SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT | SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 1, "OK"}};
        SDL_MessageBoxData d{};
        d.flags = flags & 0x10 ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_INFORMATION;
        d.window = window_; d.title = c.c_str(); d.message = t.c_str();
        d.buttons = kind == 4 ? yes_no : kind == 1 ? ok_cancel : ok;
        d.numbuttons = kind == 4 || kind == 1 ? 2 : 1;
        int id = 1;
        if (!SDL_ShowMessageBox(&d, &id)) id = kind == 4 ? 7 : 1;
        answer->set_value(id);
    });
    while (result.wait_for(std::chrono::milliseconds(100)) != std::future_status::ready) if (guest::has_exited()) return 2;
    return result.get();
}
void Display::on_main(std::function<void()> f) { { std::lock_guard l(tasks_mutex_); tasks_.push_back(std::move(f)); } wake(); }

// ---- presentation ----------------------------------------------------------------------------------------------
Layout Display::layout() const {
    const int w = picture_.width ? picture_.width : 800, h = picture_.height ? picture_.height : 600;
    const bool whole_scale = settings_.filter == Filter::Integer;
    if (picture_.scene.page && settings_.aspect == Aspect::Wide) return Layout::page(win_w_, win_h_, w, h, whole_scale);
    return Layout::fit(win_w_, win_h_, 0, w, h, whole_scale);
}
bool Display::box_shown() const { return left_held_ && picture_.scene.box && picture_.scene.box != old_box_; }
void Display::draw_box(const Layout& l, std::vector<PresentQuad>& quads) {
    if (!white_) {
        white_ = canvas_->create_texture(1, 1, PixelFormat::RGBA8, false);
        const uint32_t white = 0xffffffff;
        canvas_->update_texture(white_, {0, 0, 1, 1}, &white, sizeof white);
    }
    const game::Scene& scene = picture_.scene;
    for (const RectF& r : box_lines(l, scene.box_x, scene.box_y, guest_x_, guest_y_))
        if (r.w > 0) quads.push_back({0, white_, {0, 0, 1, 1}, r, Filter::Nearest, Blend::Opaque});
    for (const game::Area& p : scene.panels) { // once more, over the lines
        const int left = std::max(p.left, 0), top = std::max(p.top, 0), right = std::min(p.left + p.width, picture_.width), bottom = std::min(p.top + p.height, picture_.height);
        if (right <= left || bottom <= top) continue;
        const RectF part{float(left), float(top), float(right - left), float(bottom - top)};
        quads.push_back({layer_, 0, part, {float(l.window_x(left)), float(l.window_y(top)), float(part.w * l.scale), float(part.h * l.scale)}, settings_.filter == Filter::Integer ? Filter::Nearest : settings_.filter, Blend::Opaque});
    }
}
void Display::update_cursor() {
    const double scale = layout().scale / std::max(0.1, double(SDL_GetWindowPixelDensity(window_)));
    const bool fresh = game::take_pointer(pointer_serial_, pointer_image_);
    if (!fresh && scale == cursor_scale_) return;
    cursor_scale_ = scale;
    SDL_Cursor* next = nullptr;
    if (!pointer_image_.rgba.empty()) {
        game::Pointer p = game::enlarge(pointer_image_, scale);
        if (SDL_Surface* s = SDL_CreateSurfaceFrom(p.width, p.height, SDL_PIXELFORMAT_RGBA32, p.rgba.data(), p.width * 4)) {
            next = SDL_CreateColorCursor(s, p.hot_x, p.hot_y);
            SDL_DestroySurface(s);
        }
        if (!next) log::warn(log::Cat::Input, "no native pointer: {}", SDL_GetError());
    }
    if (next) { SDL_SetCursor(next); SDL_ShowCursor(); } else SDL_HideCursor();
    SDL_DestroyCursor(native_cursor_);
    native_cursor_ = next;
}
// A driver that has just been reset may refuse for a while. The game is paused meanwhile, so nothing of the mission is lost.
bool Display::restart_canvas() {
    const Backend chosen = settings_.renderer;
    const auto end = clock::now() + std::chrono::seconds(60);
    std::string error;
    for (int attempt = 1; !guest::has_exited(); ++attempt) {
        release_canvas();
        const bool ok = create_canvas(error);
        settings_.renderer = chosen;
        if (ok) { log::info(log::Cat::Renderer, "graphics are back after {} attempt(s)", attempt); return true; }
        log::warn(log::Cat::Renderer, "attempt {}: {}", attempt, error);
        if (clock::now() > end) break;
        if (attempt >= 3) settings_.renderer = Backend::Auto; // perhaps the other one still works
        for (int i = 0; i < 20 && !guest::has_exited(); ++i) { SDL_PumpEvents(); SDL_Delay(100); }
    }
    if (guest::has_exited()) return false;
    log::error(log::Cat::Renderer, "{}", error);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Hooligans: Storm Over Europe", ("The graphics device was lost and could not be started again.\n" + error).c_str(), nullptr);
    return false;
}
void Display::draw() {
    if (canvas_ && canvas_->lost()) {
        log::warn(log::Cat::Renderer, "the graphics device was lost; starting it again");
        game::set_paused(true);
        if (!restart_canvas()) guest::request_exit(1);
        game::set_paused(false);
    }
    if (!canvas_ || win_w_ <= 0 || win_h_ <= 0) return;
    const Layout before = layout();
    const bool was_page = picture_.scene.page;
    const bool fresh = frames_.take(picture_);
    if (fresh) ++stats_.content;
    if (picture_.scene.page != was_page && pointer_inside_) { // the resting mouse now points at another pixel of the game
        const Layout now = layout();
        move_guest(now.guest_x(before.window_x(guest_x_)), now.guest_y(before.window_y(guest_y_)));
        if (!focused_) leave_edges();
    }
    if (picture_.width) {
        if (layer_ && (layer_w_ != picture_.width || layer_h_ != picture_.height)) { canvas_->destroy_layer(layer_); layer_ = 0; }
        const bool created = !layer_;
        if (created) { layer_ = canvas_->create_layer(picture_.width, picture_.height, 1); layer_w_ = picture_.width; layer_h_ = picture_.height; }
        if (fresh || created) canvas_->upload_layer(layer_, {0, 0, picture_.width, picture_.height}, picture_.pixels.data(), size_t(picture_.pitch()), picture_.bpp == 16 ? PixelFormat::RGB565 : PixelFormat::BGRA8, false);
    }
    update_cursor();
    const Layout l = layout();
    std::vector<PresentQuad> quads;
    if (layer_) quads.push_back({layer_, 0, {float(l.view_x), float(l.view_y), float(l.view_w), float(l.view_h)}, {float(l.x), float(l.y), float(l.view_w * l.scale), float(l.view_h * l.scale)}, settings_.filter, Blend::Opaque});
    if (layer_ && box_shown()) draw_box(l, quads);
    if (overlay_on_) {
        const auto s = canvas_->stats();
        const auto& iv = stats_.intervals;
        float mean = 0;
        const size_t n = std::min<size_t>(iv.size(), 120);
        for (size_t i = iv.size() - n; i < iv.size(); ++i) mean += iv[i];
        mean = n ? mean / float(n) : 0;
        std::vector<std::string> lines{
            std::format("{} {}", s.backend, s.device),
            std::format("present {:.1f}/s  {:.2f} ms  gpu {:.2f} ms", mean > 0 ? 1000 / mean : 0, mean, s.gpu_ms),
            std::format("game pictures {}  changed {}", frames_.stored(), frames_.changed()),
            std::format("window {}x{}  view {:.0f}x{:.0f} of {}x{}  scale {:.3f}", win_w_, win_h_, l.view_w, l.view_h, picture_.width, picture_.height, l.scale),
            std::format("mouse {:.0f},{:.0f}  tick rate {:.1f}/s", guest_x_, guest_y_, game::rates().ticks),
            std::format("draws {}  upload {} KiB  textures {} MiB", s.draws, s.uploaded_bytes / 1024, s.texture_bytes >> 20)};
        for (auto& line : game::describe(game::read_state())) lines.push_back(std::move(line));
        overlay_.update(*canvas_, lines, iv);
        quads.push_back(overlay_.quad(std::max(1.0, std::round(win_h_ / 900.0))));
    }
    canvas_->present(quads);
}

// ---- input --------------------------------------------------------------------------------------------------------
void Display::move_guest(double x, double y) {
    const Layout l = layout();
    guest_x_ = std::clamp(x, l.view_x, l.view_x + l.view_w - 1);
    guest_y_ = std::clamp(y, l.view_y, l.view_y + l.view_h - 1);
    if (box_shown()) dirty_ = true;
    platform::post_mouse_move(int(guest_x_), int(guest_y_));
}
void Display::pointer(double px, double py) {
    pointer_px_ = px; pointer_py_ = py; pointer_inside_ = true;
    const Layout l = layout();
    move_guest(l.guest_x(px), l.guest_y(py));
    if (!focused_) leave_edges();
}
// Any key ends a film, so Alt+Tab and Alt+Enter would. The game hears of Alt with the first key or button that it goes with.
void Display::send_alt() {
    if (std::exchange(alt_waits_, false)) platform::post_key(0x12, 0x38, false, true, false);
}
void Display::button(platform::Button b, bool down) {
    if (down) send_alt();
    if (b == platform::Button::Left) {
        if (box_shown()) dirty_ = true;
        if (down) old_box_ = picture_.scene.box;
        left_held_ = down;
    }
    log::debug(log::Cat::Input, "button {} {} at {},{}", int(b), down ? "down" : "up", int(guest_x_), int(guest_y_));
    platform::post_mouse_button(b, down, int(guest_x_), int(guest_y_));
}
void Display::set_fullscreen(bool on) {
    if (on && settings_.window_mode != WindowMode::Fullscreen) SDL_SetWindowFullscreenMode(window_, nullptr);
    SDL_SetWindowFullscreen(window_, on);
}
void Display::leave_edges() {
    const Layout l = layout();
    platform::post_mouse_move(int(std::clamp(guest_x_, l.view_x + 8, l.view_x + l.view_w - 9)), int(std::clamp(guest_y_, l.view_y + 8, l.view_y + l.view_h - 9)));
}

// ---- controller ----------------------------------------------------------------------------------------------------
// Right stick: pointer. Left stick and D-pad: scroll the city. A or right trigger: left button, B or left trigger: right
// button. Shoulders: Shift (add) and Ctrl (remove, run). X: panels, Y: select all units, Start: game menu, View: keyboard.
namespace {
enum PadInput : uint32_t { PadLeft = 1, PadRight = 2, PadShift = 4, PadCtrl = 8, PadSpace = 16, PadAll = 32, PadMenu = 64, StickLeft = 128, StickRight = 256, StickUp = 512, StickDown = 1024, TriggerLeft = 2048, TriggerRight = 4096, CrossLeft = 8192, CrossRight = 16384, CrossUp = 32768, CrossDown = 65536 };
// Two controls may stand for the same key; the game sees it released when both are.
struct PadTarget { uint32_t inputs; SDL_Scancode key; platform::Button button; };
constexpr PadTarget kPadTargets[] = {
    {PadLeft | TriggerRight, SDL_SCANCODE_UNKNOWN, platform::Button::Left}, {PadRight | TriggerLeft, SDL_SCANCODE_UNKNOWN, platform::Button::Right},
    {PadShift, SDL_SCANCODE_LSHIFT, {}}, {PadCtrl, SDL_SCANCODE_LCTRL, {}}, {PadSpace, SDL_SCANCODE_SPACE, {}}, {PadAll, SDL_SCANCODE_GRAVE, {}}, {PadMenu, SDL_SCANCODE_ESCAPE, {}},
    {StickLeft | CrossLeft, SDL_SCANCODE_LEFT, {}}, {StickRight | CrossRight, SDL_SCANCODE_RIGHT, {}}, {StickUp | CrossUp, SDL_SCANCODE_UP, {}}, {StickDown | CrossDown, SDL_SCANCODE_DOWN, {}}};
} // namespace
void Display::pad_hold(uint32_t input, bool down) {
    const uint32_t before = std::exchange(pad_held_, down ? pad_held_ | input : pad_held_ & ~input);
    for (const PadTarget& t : kPadTargets) {
        const bool now = pad_held_ & t.inputs;
        if (now == bool(before & t.inputs)) continue;
        if (t.key == SDL_SCANCODE_UNKNOWN) button(t.button, now);
        else if (const auto k = from_scancode(t.key)) platform::post_key(k->vk, k->scan, k->extended, now, false);
    }
}
void Display::pad_release() { for (uint32_t i = 1; i <= CrossDown; i <<= 1) pad_hold(i, false); }
void Display::pad_button(int b, bool down) {
    switch (b) {
    case SDL_GAMEPAD_BUTTON_SOUTH: pad_hold(PadLeft, down); break;
    case SDL_GAMEPAD_BUTTON_EAST: pad_hold(PadRight, down); break;
    case SDL_GAMEPAD_BUTTON_WEST: pad_hold(PadSpace, down); break;
    case SDL_GAMEPAD_BUTTON_NORTH: pad_hold(PadAll, down); break;
    case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: pad_hold(PadShift, down); break;
    case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: pad_hold(PadCtrl, down); break;
    case SDL_GAMEPAD_BUTTON_START: pad_hold(PadMenu, down); break;
    case SDL_GAMEPAD_BUTTON_DPAD_LEFT: pad_hold(CrossLeft, down); break;
    case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: pad_hold(CrossRight, down); break;
    case SDL_GAMEPAD_BUTTON_DPAD_UP: pad_hold(CrossUp, down); break;
    case SDL_GAMEPAD_BUTTON_DPAD_DOWN: pad_hold(CrossDown, down); break;
    case SDL_GAMEPAD_BUTTON_BACK: if (down) { if (SDL_ScreenKeyboardShown(window_)) SDL_StopTextInput(window_); else SDL_StartTextInput(window_); } break;
    default: break;
    }
}
void Display::pad_update(double dt) {
    if (!pad_ || !focused_) return;
    const auto raw = [&](SDL_GamepadAxis a) { return SDL_GetGamepadAxis(pad_, a) / 32767.0; };
    // Pressed beyond one half, released below 0.4, so that a resting thumb does not flicker.
    const auto digital = [&](uint32_t input, double v) { pad_hold(input, v > (pad_held_ & input ? 0.4 : 0.5)); };
    const double sx = raw(SDL_GAMEPAD_AXIS_LEFTX), sy = raw(SDL_GAMEPAD_AXIS_LEFTY);
    digital(StickLeft, -sx); digital(StickRight, sx); digital(StickUp, -sy); digital(StickDown, sy);
    digital(TriggerLeft, raw(SDL_GAMEPAD_AXIS_LEFT_TRIGGER)); digital(TriggerRight, raw(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER));

    const auto axis = [&](SDL_GamepadAxis a) { const double v = raw(a), m = std::abs(v); return m < 0.15 ? 0 : std::copysign(std::pow((m - 0.15) / 0.85, 1.8), v); };
    const double x = axis(SDL_GAMEPAD_AXIS_RIGHTX), y = axis(SDL_GAMEPAD_AXIS_RIGHTY);
    if (!x && !y) return;
    const double speed = 700 * settings_.mouse_sensitivity * dt;
    move_guest(guest_x_ + x * speed, guest_y_ + y * speed);
    pad_moved_ = clock::now();
    const Layout l = layout();
    const float density = SDL_GetWindowPixelDensity(window_);
    SDL_WarpMouseInWindow(window_, float(l.window_x(guest_x_) / density), float(l.window_y(guest_y_) / density));
}
void Display::handle(const SDL_Event& e) {
    const float density = SDL_GetWindowPixelDensity(window_);
    switch (e.type) {
    case SDL_EVENT_QUIT: case SDL_EVENT_WINDOW_CLOSE_REQUESTED: platform::post_close(); break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: SDL_GetWindowSizeInPixels(window_, &win_w_, &win_h_); if (canvas_) canvas_->resize(); dirty_ = true; break;
    case SDL_EVENT_WINDOW_EXPOSED: case SDL_EVENT_WINDOW_RESTORED: case SDL_EVENT_WINDOW_SHOWN: visible_ = true; dirty_ = true; break;
    case SDL_EVENT_WINDOW_MINIMIZED: case SDL_EVENT_WINDOW_OCCLUDED: case SDL_EVENT_WINDOW_HIDDEN:
        visible_ = false;
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE: {
        pointer_inside_ = false;
        leave_edges();                                // the strips never see the pointer leave the window
        break;
    }
    case SDL_EVENT_WINDOW_FOCUS_GAINED: focused_ = true; platform::post_focus(true); dirty_ = true; break;
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        focused_ = false;
        pad_release();
        leave_edges();                                // another window may cover this one without a leave event
        platform::post_focus(false);
        break;
    case SDL_EVENT_MOUSE_MOTION:
        // The desktop answers every warp with a motion event, late and rounded; the stick knows better.
        if (clock::now() - pad_moved_ > std::chrono::milliseconds(150)) pointer(e.motion.x * density, e.motion.y * density);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        pointer(e.button.x * density, e.button.y * density);
        const bool down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        if (e.button.button == SDL_BUTTON_LEFT) button(platform::Button::Left, down);
        else if (e.button.button == SDL_BUTTON_RIGHT) button(platform::Button::Right, down);
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
        static float rest = 0; // high-resolution wheels report fractions of a notch
        rest += e.wheel.y;
        for (; rest >= 1; rest -= 1) platform::post_mouse_wheel(120, int(guest_x_), int(guest_y_));
        for (; rest <= -1; rest += 1) platform::post_mouse_wheel(-120, int(guest_x_), int(guest_y_));
        break;
    }
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: {
        const bool down = e.type == SDL_EVENT_KEY_DOWN;
        if (shortcut_ && int(e.key.scancode) == shortcut_) { if (!down) shortcut_ = 0; break; }
        if (e.key.scancode == SDL_SCANCODE_LALT && (down || alt_waits_)) { if (!e.key.repeat) alt_waits_ = down; break; }
        if (down && !e.key.repeat) {
            const bool alt = e.key.mod & SDL_KMOD_LALT;
            const bool screen = e.key.scancode == SDL_SCANCODE_F11 || (alt && e.key.scancode == SDL_SCANCODE_RETURN);
            if (screen || e.key.scancode == SDL_SCANCODE_F10 || e.key.scancode == SDL_SCANCODE_F12) shortcut_ = e.key.scancode;
            if (screen) { set_fullscreen(!(SDL_GetWindowFlags(window_) & SDL_WINDOW_FULLSCREEN)); break; }
            if (e.key.scancode == SDL_SCANCODE_F10) { overlay_on_ = !overlay_on_; dirty_ = true; break; }
            if (e.key.scancode == SDL_SCANCODE_F12) {
                char name[64];
                const time_t t = time(nullptr);
                tm v; localtime_r(&t, &v);
                std::strftime(name, sizeof name, "hooligans-%Y%m%d-%H%M%S.png", &v);
                if (!canvas_) break;
                int w, h;
                const auto px = canvas_->read_window(w, h);
                formats::Image image{w, h, px};
                std::string err;
                std::error_code ec;
                fs::create_directories(paths_.data / "screenshots", ec);
                if (!px.empty() && formats::write_png(paths_.data / "screenshots" / name, image, err)) log::info(log::Cat::App, "saved screenshot {}", name);
                else log::warn(log::Cat::App, "screenshot not saved: {}", err);
                break;
            }
        }
        const auto k = from_scancode(e.key.scancode);
        if (!k) break;
        if (down) send_alt();
        platform::post_key(k->vk, k->scan, k->extended, down, e.key.repeat);
        // Ctrl+letter arrives as a control character in Windows; SDL sends no text for it.
        if (down && e.key.mod & SDL_KMOD_CTRL && !(e.key.mod & SDL_KMOD_ALT) && k->vk >= 'A' && k->vk <= 'Z') platform::post_control_char(k->vk - 'A' + 1);
        break;
    }
    case SDL_EVENT_TEXT_INPUT: platform::post_text(e.text.text); break;
    case SDL_EVENT_GAMEPAD_ADDED: if (!pad_ && settings_.controller) pad_ = SDL_OpenGamepad(e.gdevice.which); break;
    case SDL_EVENT_GAMEPAD_REMOVED: if (pad_ && SDL_GetGamepadID(pad_) == e.gdevice.which) { pad_release(); SDL_CloseGamepad(pad_); pad_ = nullptr; } break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP:
        if (pad_ && SDL_GetGamepadID(pad_) == e.gbutton.which) pad_button(e.gbutton.button, e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN);
        break;
    default: break;
    }
}

void Display::run(const std::function<bool()>& keep_going, bool uncapped) {
    auto last = clock::now(), last_pad = last;
    const auto begin = last;
    while (keep_going()) {
        const auto now = clock::now();
        if (pad_) { pad_update(std::min(std::chrono::duration<double>(now - last_pad).count(), 0.1)); }
        last_pad = now;
        const int limit = !focused_ ? settings_.background_fps : settings_.fps_limit;
        const auto due = limit > 0 && !uncapped ? last + std::chrono::nanoseconds(1'000'000'000 / limit) : last;
        SDL_Event e;
        // Sleep until something happens: a new guest picture, input, or the frame limiter's slot for a pending picture.
        int timeout = pad_ ? 8 : overlay_on_ ? 100 : 250;
        if (dirty_ && visible_) timeout = std::max(0, int(std::chrono::ceil<std::chrono::milliseconds>(due - now).count()));
        if (uncapped) timeout = 0;
        if (SDL_WaitEventTimeout(&e, timeout)) {
            do {
                if (e.type == wake_event_) { wake_pending_ = false; dirty_ = true; }
                else handle(e);
            } while (SDL_PollEvent(&e));
        } else if (overlay_on_) dirty_ = true;
        std::vector<std::function<void()>> todo;
        { std::lock_guard l(tasks_mutex_); todo.swap(tasks_); }
        for (auto& f : todo) f();
        if (!visible_ && !uncapped) continue;
        if ((!dirty_ || clock::now() < due) && !uncapped) continue;
        dirty_ = false;
        draw();
        const auto done = clock::now();
        stats_.intervals.push_back(std::chrono::duration<float, std::milli>(done - last).count());
        if (stats_.intervals.size() > 1'000'000) stats_.intervals.erase(stats_.intervals.begin(), stats_.intervals.begin() + 500'000);
        ++stats_.presents;
        last = done;
    }
    stats_.seconds += std::chrono::duration<double>(clock::now() - begin).count();
}
FrameStats Display::take_stats() { return std::exchange(stats_, {}); }

bool Display::save_window(const fs::path& file) {
    const auto done = std::make_shared<std::promise<bool>>();
    auto f = done->get_future();
    on_main([this, done, file] {
        draw();
        int w = 0, h = 0;
        auto px = canvas_ ? canvas_->read_window(w, h) : decltype(canvas_->read_window(w, h)){};
        std::string err;
        done->set_value(!px.empty() && formats::write_png(file, formats::Image{w, h, std::move(px)}, err));
    });
    return f.wait_for(std::chrono::seconds(20)) == std::future_status::ready && f.get();
}
} // namespace hgn::app
