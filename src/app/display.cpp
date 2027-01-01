#include "app/display.h"
#include "app/box.h"
#include "app/keys.h"
#include "app/script.h"
#include "core/log.h"
#include "formats/png.h"
#include "game/game.h"
#include "game/state.h"
#include "game/zoom.h"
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
namespace { constexpr double kStillness = 6; } // physical pixels that a resting hand may move the mouse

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
        for (const CutoutTexture& t : cutouts_) if (t.id) canvas_->destroy_texture(t.id);
    }
    cutouts_.clear();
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
    return create_canvas(settings_.renderer, error);
}
bool Display::create_canvas(Backend backend, std::string& error) {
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
    WindowCanvas wc = create_window_and_canvas(r, backend);
    if (!wc.canvas) { error = wc.error; return false; }
    if (!wc.error.empty()) log::warn(log::Cat::Renderer, "{}", wc.error);
    window_ = wc.window;
    canvas_ = std::move(wc.canvas);
    SDL_SetWindowMinimumSize(window_, 400, 300);
    SDL_GetWindowSizeInPixels(window_, &win_w_, &win_h_);
    if (!pointer_inside_) set_pointer(layout().window_x(guest_x_), layout().window_y(guest_y_));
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
void Display::present(const platform::Frame& f) { if (frames_.store(f, game::scene(), game::zoom::finish(f))) wake(); }
void Display::set_cursor(uint32_t) {}                  // the engine's own window cursor is always hidden behind its drawn one
void Display::warp_mouse(int x, int y) {
    script_pointer_warped(x, y);
    on_main([this, x, y] {
        const Layout l = layout();
        set_pointer(l.window_x(x + 0.5), l.window_y(y + 0.5));
        const float density = SDL_GetWindowPixelDensity(window_);
        SDL_WarpMouseInWindow(window_, float(pointer_px_ / density), float(pointer_py_ / density));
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
    if (enlarged()) return;                           // all panels follow
    for (const game::Area& p : scene.panels) { // once more, over the lines
        const int left = std::max(p.left, 0), top = std::max(p.top, 0), right = std::min(p.left + p.width, picture_.width), bottom = std::min(p.top + p.height, picture_.height);
        if (right <= left || bottom <= top) continue;
        const RectF part{float(left), float(top), float(right - left), float(bottom - top)};
        quads.push_back({layer_, 0, part, {float(l.window_x(left)), float(l.window_y(top)), float(part.w * l.scale), float(part.h * l.scale)}, settings_.filter == Filter::Integer ? Filter::Nearest : settings_.filter, Blend::Opaque});
    }
}
void Display::draw_cutout(size_t number, double x, double y, double scale, std::vector<PresentQuad>& quads) {
    const game::Cutout& c = picture_.layers.cutouts[number];
    if (c.pixels.empty() || !cutouts_[number].id) return;
    const auto w = float(c.drawn.width), h = float(c.drawn.height);
    quads.push_back({0, cutouts_[number].id, {0, 0, w, h}, {float(x), float(y), float(w * scale), float(h * scale)}, settings_.filter == Filter::Integer ? Filter::Nearest : settings_.filter, Blend::Alpha});
}
void Display::draw_city(const Layout& whole, std::vector<PresentQuad>& quads) {
    const Layout city = city_.layout(whole);
    const auto& cutouts = picture_.layers.cutouts;
    quads.push_back({layer_, 0, {float(city.view_x), float(city.view_y), float(city.view_w), float(city.view_h)}, {float(whole.x), float(whole.y), float(whole.view_w * whole.scale), float(whole.view_h * whole.scale)},
                     settings_.filter == Filter::Integer ? Filter::Nearest : settings_.filter, Blend::Opaque});
    if (box_shown()) draw_box(city, quads);
    using Kind = game::Cutout::Kind;
    for (size_t i = 0; i < cutouts.size(); ++i)
        if (cutouts[i].kind == Kind::Panel || cutouts[i].kind == Kind::Label) draw_cutout(i, whole.window_x(cutouts[i].drawn.left), whole.window_y(cutouts[i].drawn.top), whole.scale, quads);
    for (size_t i = 0; i < cutouts.size(); ++i) {
        const game::Cutout& c = cutouts[i];
        if (c.kind == Kind::Menu || (c.kind == Kind::MouseText && menu_)) draw_cutout(i, city.window_x(c.drawn.left) + menu_x_, city.window_y(c.drawn.top) + menu_y_, city.scale, quads);
        if (c.kind != Kind::MouseText || menu_) continue;
        // Beside the pointer, which has its usual size, and inside of the window.
        const double w = c.drawn.width * whole.scale, h = c.drawn.height * whole.scale;
        const double x = pointer_px_ + (c.drawn.left - c.from.x) * whole.scale, y = pointer_py_ + (c.drawn.top - c.from.y) * whole.scale;
        draw_cutout(i, std::clamp(x, whole.x, std::max(whole.x, whole.right() - w)), std::clamp(y, whole.y, std::max(whole.y, whole.bottom() - h)), whole.scale, quads);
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
    release_canvas();
    std::string error = "The replacement renderer could not present a picture.";
    while (!guest::has_exited()) {
        const auto backend = presentation_.restart_backend(settings_.renderer, clock::now());
        if (!backend) break;
        if (create_canvas(*backend, error)) return true;
        log::warn(log::Cat::Renderer, "attempt {}: {}", presentation_.attempts(), error);
        for (int i = 0; i < 20 && !guest::has_exited(); ++i) { SDL_PumpEvents(); SDL_Delay(100); }
    }
    if (guest::has_exited()) return false;
    log::error(log::Cat::Renderer, "{}", error);
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Hooligans: Storm Over Europe", ("The graphics device was lost and could not be started again.\n" + error).c_str(), nullptr);
    return false;
}
void Display::upload_cutouts() {
    const auto& cutouts = picture_.layers.cutouts;
    if (cutouts_.size() < cutouts.size()) cutouts_.resize(cutouts.size());
    for (size_t i = 0; i < cutouts.size(); ++i) {
        const game::Cutout& c = cutouts[i];
        CutoutTexture& t = cutouts_[i];
        canvas_->upload_layer(layer_, {c.area.left, c.area.top, c.area.width, c.area.height}, c.city.data(), size_t(c.area.width) * 2, PixelFormat::RGB565, false);
        if (c.pixels.empty()) continue;
        if (t.width < c.drawn.width || t.height < c.drawn.height) {
            if (t.id) canvas_->destroy_texture(t.id);
            t.width = std::max(t.width, c.area.width); t.height = std::max(t.height, c.area.height);
            t.id = canvas_->create_texture(t.width, t.height, PixelFormat::RGBA8, false);
        }
        canvas_->update_texture(t.id, {0, 0, c.drawn.width, c.drawn.height}, c.pixels.data(), size_t(c.drawn.width) * 4);
    }
}
bool Display::draw() {
    if (canvas_ && (canvas_->lost() || presentation_.needs_restart())) {
        log::warn(log::Cat::Renderer, "the renderer cannot present; starting it again");
        game::set_paused(true);
        if (!restart_canvas()) guest::request_exit(1);
        game::set_paused(false);
    }
    if (!canvas_) return false;
    if (win_w_ <= 0 || win_h_ <= 0) {
        presentation_.finish(PresentResult::Unavailable, clock::now());
        return false;
    }
    const bool was_page = picture_.scene.page, was_enlarged = enlarged();
    const game::Scene seen = picture_.scene;
    const bool fresh = frames_.take(picture_);
    if (fresh) {
        ++stats_.content;
        if (picture_.scene.mission != seen.mission) city_.reset(); // stays while the menu of a mission is open
        if (picture_.width) city_.set_picture(picture_.width, picture_.height);
        const game::Scene& s = picture_.scene;
        if (enlarged() && s.jump != seen.jump) city_.show(s.jump_to.x - s.view.x, s.jump_to.y - s.view.y);
    }
    const auto now = clock::now();
    step_city(std::min(std::chrono::duration<double, std::milli>(now - std::exchange(drawn_, now)).count(), 50.0));
    place_menu();
    if (has_zoom()) game::zoom::want_layers(city_.wants_zoom());
    const bool shows_city = enlarged();
    if (picture_.scene.page != was_page || shows_city || was_enlarged) { // the resting mouse may now point at another pixel of the game
        if (pointer_inside_) { if (focused_) tell_pointer(); else leave_edges(); }
    }
    if (picture_.width) {
        if (layer_ && (layer_w_ != picture_.width || layer_h_ != picture_.height)) { canvas_->destroy_layer(layer_); layer_ = 0; }
        const bool created = !layer_;
        if (created) { layer_ = canvas_->create_layer(picture_.width, picture_.height, 1); layer_w_ = picture_.width; layer_h_ = picture_.height; }
        if (fresh || created || layer_is_city_ != shows_city) canvas_->upload_layer(layer_, {0, 0, picture_.width, picture_.height}, picture_.pixels.data(), size_t(picture_.pitch()), picture_.bpp == 16 ? PixelFormat::RGB565 : PixelFormat::BGRA8, false);
        if (shows_city && (fresh || created || !layer_is_city_)) upload_cutouts();
        layer_is_city_ = shows_city;
    }
    update_cursor();
    const Layout l = layout();
    std::vector<PresentQuad> quads;
    if (layer_ && shows_city) draw_city(l, quads);
    else if (layer_) quads.push_back({layer_, 0, {float(l.view_x), float(l.view_y), float(l.view_w), float(l.view_h)}, {float(l.x), float(l.y), float(l.view_w * l.scale), float(l.view_h * l.scale)}, settings_.filter, Blend::Opaque});
    if (layer_ && !shows_city && box_shown()) draw_box(l, quads);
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
            std::format("window {}x{}  view {:.0f}x{:.0f} of {}x{}  scale {:.3f}  zoom {:.2f}", win_w_, win_h_, l.view_w, l.view_h, picture_.width, picture_.height, l.scale, city_.zoom()),
            std::format("mouse {:.0f},{:.0f}  tick rate {:.1f}/s", guest_x_, guest_y_, game::rates().ticks),
            std::format("draws {}  upload {} KiB  textures {} MiB", s.draws, s.uploaded_bytes / 1024, s.texture_bytes >> 20)};
        for (auto& line : game::describe(game::read_state())) lines.push_back(std::move(line));
        overlay_.update(*canvas_, lines, iv);
        quads.push_back(overlay_.quad(std::max(1.0, std::round(win_h_ / 900.0))));
    }
    const auto result = canvas_->present(quads);
    if (result == PresentResult::Presented && presentation_.attempts())
        log::info(log::Cat::Renderer, "graphics are back after {} attempt(s)", presentation_.attempts());
    presentation_.finish(result, clock::now());
    return result == PresentResult::Presented;
}

// ---- input --------------------------------------------------------------------------------------------------------
void Display::zoom(int notches) {
    if (left_held_ || right_held_ || picture_.scene.page || !picture_.scene.mission) return;
    if (notches) city_.turn(notches, layout().scale, settings_.filter == Filter::Integer);
    else city_.toggle();
    game::zoom::want_layers(city_.wants_zoom());
    log::debug(log::Cat::Input, "zoom from {:.2f}, {}", city_.zoom(), notches);
    dirty_ = true;
}
void Display::step_city(double ms) {
    if (!enlarged() && !(picture_.layers.valid && city_.glides())) return;
    const Layout whole = layout();
    const auto part = [](double at, double start, double end) { return end > start ? std::clamp((at - start) / (end - start), 0.0, 1.0) : 0.5; };
    const bool to_middle = !pointer_inside_ || on_panel(whole.guest_x(pointer_px_), whole.guest_y(pointer_py_));
    city_.glide(ms, to_middle ? 0.5 : part(pointer_px_, whole.x, whole.right()), to_middle ? 0.5 : part(pointer_py_, whole.y, whole.bottom()));
    const game::Scene& s = picture_.scene;
    // The game scrolls its picture only to the border of the map. From there on the part of it goes on.
    const auto rest = [&](int way, int view, int picture, int map) { return way < 0 ? view <= 0 : way > 0 && view + picture >= map; };
    const bool x = rest(s.scrolls.x, s.view.x, picture_.width, s.map.x), y = rest(s.scrolls.y, s.view.y, picture_.height, s.map.y);
    const bool goes_on = (x || y) && !menu_ && focused_;
    if (goes_on) city_.move(x ? s.scrolls.x * s.scroll_speed * ms : 0, y ? s.scrolls.y * s.scroll_speed * ms : 0);
    if (goes_on || city_.glides()) dirty_ = true;
    const Layout city = city_.layout(whole);
    game::zoom::show_part({int(city.view_x), int(city.view_y), int(city.view_w), int(city.view_h)});
}
bool Display::still_at_press() const {
    return std::abs(pointer_px_ - pressed_px_) <= kStillness && std::abs(pointer_py_ - pressed_py_) <= kStillness;
}
void Display::place_menu() {
    const bool was_open = menu_;
    menu_ = nullptr;
    if (enlarged()) for (const game::Cutout& c : picture_.layers.cutouts) if (c.kind == game::Cutout::Kind::Menu) menu_ = &c;
    menu_x_ = menu_y_ = 0;
    if (!menu_) { on_menu_middle_ = false; return; }
    const Layout whole = layout(), city = city_.layout(whole);
    const double x = city.window_x(menu_->from.x + 0.5), y = city.window_y(menu_->from.y + 0.5);
    const int reach = int(std::ceil(game::zoom::kMenuReach * city.scale));
    menu_x_ = game::zoom::push_inside(int(x - whole.x), reach, int(whole.right() - whole.x));
    menu_y_ = game::zoom::push_inside(int(y - whole.y), reach, int(whole.bottom() - whole.y));
    if (!was_open) on_menu_middle_ = still_at_press() &&
        (std::abs(pointer_px_ - (x + menu_x_)) > city.scale || std::abs(pointer_py_ - (y + menu_y_)) > city.scale);
}
bool Display::on_panel(double x, double y) const {
    for (const game::Cutout& c : picture_.layers.cutouts)
        if (c.kind == game::Cutout::Kind::Panel && x >= c.area.left && x < c.area.left + c.area.width && y >= c.area.top && y < c.area.top + c.area.height) return true;
    return false;
}
Display::Aim Display::aim() const {
    const Layout whole = layout();
    const double x = std::clamp(whole.guest_x(pointer_px_), whole.view_x, whole.view_x + whole.view_w - 1), y = std::clamp(whole.guest_y(pointer_py_), whole.view_y, whole.view_y + whole.view_h - 1);
    if (!enlarged()) return {x, y, {.places = picture_.scene.places}};
    using Place = platform::MousePlace;
    uint8_t part = 0;
    // The strips that scroll the map: left, right, upper and lower border of the window.
    const bool strips[] = {int(x) < game::zoom::kBorder, int(x) >= picture_.width - game::zoom::kBorder, int(y) < game::zoom::kBorder, int(y) >= picture_.height - game::zoom::kBorder};
    for (int i = 0; i < 4; ++i) if (strips[i]) part |= uint8_t(Place::kFirstBorder << i);
    const int view_x = picture_.scene.view.x, view_y = picture_.scene.view.y;
    if (left_held_ || right_held_ ? grips_panel_ : on_panel(x, y)) return {x, y, {uint8_t(part | Place::kPanel), view_x, view_y, picture_.scene.places}};
    part |= Place::kCity;
    if (menu_ && on_menu_middle_) return {menu_->from.x + 0.5, menu_->from.y + 0.5, {part, view_x, view_y, picture_.scene.places}};
    const Layout city = city_.layout(whole);
    const auto inside = [](double v, double start, double size) { return std::clamp(v, start, start + size - 1e-6); };
    return {inside(city.guest_x(pointer_px_ - menu_x_), menu_ ? 0 : city.view_x, menu_ ? picture_.width : city.view_w), inside(city.guest_y(pointer_py_ - menu_y_), menu_ ? 0 : city.view_y, menu_ ? picture_.height : city.view_h), {part, view_x, view_y, picture_.scene.places}};
}
void Display::tell_pointer() {
    // Motion and release can both arrive before another picture. Once moved, the pointer stays free.
    if (on_menu_middle_ && !still_at_press()) on_menu_middle_ = false;
    const Aim a = aim();
    guest_x_ = a.x; guest_y_ = a.y;
    if (box_shown()) dirty_ = true;
    platform::post_mouse_move(int(a.x), int(a.y), a.place);
}
void Display::set_pointer(double px, double py) {
    const Layout l = layout();
    pointer_px_ = std::clamp(px, l.x, l.window_x(l.view_x + l.view_w - 1));
    pointer_py_ = std::clamp(py, l.y, l.window_y(l.view_y + l.view_h - 1));
}
void Display::pointer(double px, double py) {
    pointer_px_ = px; pointer_py_ = py; pointer_inside_ = true;
    if (enlarged()) for (const game::Cutout& c : picture_.layers.cutouts) if (c.kind == game::Cutout::Kind::MouseText && !c.pixels.empty()) dirty_ = true; // it follows
    tell_pointer();
    if (!focused_) leave_edges();
}
// Any key ends a film, so Alt+Tab and Alt+Enter would. The game hears of Alt with the first key or button that it goes with.
void Display::send_alt() {
    if (std::exchange(alt_waits_, false)) platform::post_key(0x12, 0x38, false, true, false);
}
void Display::button(platform::Button b, bool down) {
    if (down) send_alt();
    const Aim a = aim();
    if (down && !left_held_ && !right_held_) grips_panel_ = a.place.part & platform::MousePlace::kPanel;
    if (b == platform::Button::Left) {
        if (box_shown()) dirty_ = true;
        if (down) old_box_ = picture_.scene.box;
        left_held_ = down;
    } else if (b == platform::Button::Right) {
        right_held_ = down;
        if (down) { pressed_px_ = pointer_px_; pressed_py_ = pointer_py_; }
    }
    guest_x_ = a.x; guest_y_ = a.y;
    log::debug(log::Cat::Input, "button {} {} at {},{}", int(b), down ? "down" : "up", int(a.x), int(a.y));
    platform::post_mouse_button(b, down, int(a.x), int(a.y), a.place);
    if (!down && enlarged()) tell_pointer();          // what it points at may no longer be decided by the button
}
void Display::set_fullscreen(bool on) {
    if (on && settings_.window_mode != WindowMode::Fullscreen) SDL_SetWindowFullscreenMode(window_, nullptr);
    SDL_SetWindowFullscreen(window_, on);
}
void Display::leave_edges() {
    if (enlarged()) {                                 // the borders of the window
        Aim a = aim();
        a.place.part &= platform::MousePlace::kCity | platform::MousePlace::kPanel;
        platform::post_mouse_move(int(a.x), int(a.y), a.place);
        return;
    }
    const Layout l = layout();
    platform::post_mouse_move(int(std::clamp(guest_x_, l.view_x + 8, l.view_x + l.view_w - 9)), int(std::clamp(guest_y_, l.view_y + 8, l.view_y + l.view_h - 9)));
}

// ---- controller ----------------------------------------------------------------------------------------------------
// Right stick: pointer. Left stick and D-pad: scroll the city. A or right trigger: left button, B or left trigger: right
// button. Shoulders: Shift (add) and Ctrl (remove, run). X: panels, Y: select all units, Start: game menu, View: keyboard.
// Right stick pressed: the city at twice its size.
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
        else if (const auto k = from_scancode(t.key)) platform::post_key(k->vk, k->scan, k->extended, now, false, platform::KeySource::Controller);
    }
}
void Display::pad_release() { for (uint32_t i = 1; i <= CrossDown; i <<= 1) pad_hold(i, false); }
void Display::pad_button(int b, bool down) {
    if (!focused_) return;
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
    case SDL_GAMEPAD_BUTTON_RIGHT_STICK: if (down && has_zoom()) zoom(0); break;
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
    const double speed = 700 * settings_.mouse_sensitivity * dt * layout().scale;
    set_pointer(pointer_px_ + x * speed, pointer_py_ + y * speed);
    pointer_inside_ = true;
    tell_pointer();
    pad_moved_ = clock::now();
    const float density = SDL_GetWindowPixelDensity(window_);
    SDL_WarpMouseInWindow(window_, float(pointer_px_ / density), float(pointer_py_ / density));
}
void Display::handle(const SDL_Event& e) {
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
        alt_waits_ = false;
        shortcut_ = 0;
        pad_release();
        platform::post_focus(false);
        leave_edges();                                // another window may cover this one without a leave event
        break;
    case SDL_EVENT_MOUSE_MOTION:
        // The desktop answers every warp with a motion event, late and rounded; the stick knows better.
        if (clock::now() - pad_moved_ > std::chrono::milliseconds(150)) {
            const float density = SDL_GetWindowPixelDensity(window_);
            pointer(e.motion.x * density, e.motion.y * density);
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        const float density = SDL_GetWindowPixelDensity(window_);
        pointer(e.button.x * density, e.button.y * density);
        const bool down = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        if (e.button.button == SDL_BUTTON_LEFT) button(platform::Button::Left, down);
        else if (e.button.button == SDL_BUTTON_RIGHT) button(platform::Button::Right, down);
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL: {
        static float rest = 0; // high-resolution wheels report fractions of a notch
        rest += e.wheel.y;
        if (has_zoom() && picture_.scene.mission && !picture_.scene.page) { if (const int notches = int(rest)) { rest -= float(notches); zoom(notches); } break; }
        for (; rest >= 1; rest -= 1) platform::post_mouse_wheel(120, int(guest_x_), int(guest_y_));
        for (; rest <= -1; rest += 1) platform::post_mouse_wheel(-120, int(guest_x_), int(guest_y_));
        break;
    }
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: {
        if (!focused_) break;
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
        const auto next_draw = [&] { return canvas_ ? presentation_.next_draw(dirty_ || uncapped, due) : std::nullopt; };
        SDL_Event e;
        // Sleep until something happens: a new guest picture, input, or the frame limiter's slot for a pending picture.
        int timeout = pad_ ? 8 : overlay_on_ ? 100 : 250;
        if (const auto at = next_draw(); at && (visible_ || uncapped))
            timeout = std::clamp(int(std::chrono::ceil<std::chrono::milliseconds>(*at - now).count()), 0, timeout);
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
        const auto at = next_draw();
        if (!at || clock::now() < *at) continue;
        dirty_ = false;
        if (!draw()) continue;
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
