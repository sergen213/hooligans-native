#include "game/zoom.h"
#include "base/resources.h"
#include "platform/clock.h"
#include "platform/host.h"
#include "platform/input.h"
#include "platform/screen.h"
#include "play/action_names.h"
#include "play/extras.h"
#include "play/game.h"
#include "play/info.h"
#include "play/panels.h"
#include "play/popup.h"
#include "play/running.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>

namespace hgn::game::zoom {
bool belongs(uint8_t part, bool is_city, int border_direction, bool inside) {
    if (part == platform::MousePlace::kWholePicture) return inside;
    if (border_direction >= 0) return part & platform::MousePlace::kFirstBorder << border_direction; // the border of the window counts
    return inside && (is_city || part & platform::MousePlace::kPanel);
}
int push_inside(int place, int reach, int size) {
    if (2 * reach > size) return size / 2 - place;
    return std::clamp(place, reach, size - reach) - place;
}
void cut(Cutout& c, const uint16_t* before, const uint16_t* after, int stride, Cut what) {
    const auto [left, top, width, height] = c.area;
    const auto counts = [&](int x, int y) { return what == Cut::All || before[y * width + x] != after[y * stride + x] || (what == Cut::ChangedOrBlack && !after[y * stride + x]); };
    int x0 = width, y0 = height, x1 = 0, y1 = 0;
    for (int y = 0; y < height; ++y) {
        if (what == Cut::Changed && std::memcmp(before + y * width, after + y * stride, size_t(width) * 2) == 0) continue;
        int first = 0, last = width;
        while (first < width && !counts(first, y)) ++first;
        if (first == width) continue;
        while (!counts(last - 1, y)) --last;
        x0 = std::min(x0, first);
        x1 = std::max(x1, last);
        y0 = std::min(y0, y);
        y1 = y + 1;
    }
    c.drawn = x1 > x0 ? Area{left + x0, top + y0, x1 - x0, y1 - y0} : Area{};
    c.pixels.assign(size_t(c.drawn.width) * size_t(c.drawn.height), 0);
    uint32_t* to = c.pixels.data();
    for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x, ++to) {
        if (!counts(x, y)) continue;
        const uint32_t v = after[y * stride + x], r = v >> 11, g = v >> 5 & 63, b = v & 31;
        *to = (r * 527 + 23) >> 6 | ((g * 259 + 33) >> 6) << 8 | ((b * 527 + 23) >> 6) << 16 | 0xff000000u; // as the renderer converts the picture
    }
}

namespace {
using play::RunningMission;
enum class Stage { Nothing, Panels, Interface };  // what is being drawn now: before the panels, the panels, what lies over them

std::atomic<bool> g_wanted{false};
bool g_installed = false;
Stage g_stage = Stage::Nothing;
Layers g_layers;
std::vector<std::vector<uint16_t>> g_before;      // of the areas of g_layers
uint32_t g_missions = 1;                          // the number of the present one
uint32_t g_jump = 0;
Spot g_jump_to;
guest::addr g_moved_menu = 0;                     // the opening of the command menu that was moved into the picture
std::mutex g_part_mutex;
Area g_part;

RunningMission* mission_on_screen() {
    const auto* const engine = play::engine();
    auto* const mission = play::running::mission();
    return engine && mission && !engine->loading && engine->level.get() == mission ? mission : nullptr;
}

// ---- the areas -----------------------------------------------------------------------------------------------------
Area on_picture(Area a) {
    const int right = std::min(a.left + a.width, platform::screen_width()), bottom = std::min(a.top + a.height, platform::screen_height());
    a.left = std::max(a.left, 0);
    a.top = std::max(a.top, 0);
    a.width = std::max(right - a.left, 0);
    a.height = std::max(bottom - a.top, 0);
    return a;
}
void save(const Area& a, std::vector<uint16_t>& to) {
    const platform::Graphic& g = *platform::get_background();
    to.resize(size_t(a.width) * size_t(a.height));
    for (int y = 0; y < a.height; ++y) std::memcpy(&to[size_t(y) * size_t(a.width)], g.row(a.top + y) + a.left, size_t(a.width) * 2);
}
void add(Cutout::Kind kind, const Area& area, Spot from = {}) {
    const Area a = on_picture(area);
    if (!a.width || !a.height) return;
    Cutout& c = g_layers.cutouts.emplace_back();
    c.kind = kind;
    c.area = a;
    c.from = from;
}
// A panel is as wide as its pictures; the cell of one of them is wider.
int width_of_pictures(const play::Panel& p) {
    int width = 0;
    for (const auto* n = p.first.get(); n; n = n->next.get()) {
        const auto* const sprite = static_cast<const play::XIIISprite*>(n);
        const auto* const picture = sprite->animating && !sprite->invisible && sprite->frame ? sprite->frame->graphic() : nullptr;
        if (picture) width = std::max(width, sprite->left + sprite->frame->left + picture->blit.left + picture->width);
    }
    return std::min<int>(width, p.width);
}
bool menu_is_shown() { const auto* const menu = play::popup::menu(); return menu && !menu->hidden; }
// The areas over the city: first what is drawn with the panels, then what is drawn with the interface over them.
size_t find_areas() {
    g_layers.cutouts.clear();
    namespace panels = play::panels;
    if (const auto* const w = panels::wait_window(); w && w->animating) { // covers everything
        add(Cutout::Kind::Panel, {0, 0, platform::screen_width(), platform::screen_height()});
        return g_layers.cutouts.size();
    }
    if (const auto* const m = panels::messages(); m && m->animating) add(Cutout::Kind::Label, {m->left, m->top, m->width, m->height});
    for (const play::Panel* const p : {static_cast<const play::Panel*>(panels::shortcuts()), static_cast<const play::Panel*>(panels::minimap_panel()),
                                       static_cast<const play::Panel*>(play::info_panel::panel()), static_cast<const play::Panel*>(panels::extension())})
        if (p && p->animating) add(Cutout::Kind::Panel, {p->left, p->top, width_of_pictures(*p), p->height});
    const size_t count = g_layers.cutouts.size();
    if (const auto* const c = panels::counters(); c && c->is_shown) for (int i = 0; i < c->teams; ++i) add(Cutout::Kind::Label, {0, 36 + i * 29, 170, 29});
    if (const auto* const c = play::variable<play::XIIIPage>(0x5451f8).get(); c && c->animating && !c->invisible) add(Cutout::Kind::Label, {c->left, c->top, c->text_width, c->text_height});
    if (menu_is_shown()) {
        const auto* const menu = play::popup::menu();
        const auto names = play::action_names::area();
        const int left = std::min(menu->left - kMenuReach, names.width ? names.left : INT32_MAX), top = std::min(menu->top - kMenuReach, names.width ? names.top : INT32_MAX);
        const int right = std::max(menu->left + kMenuReach, names.left + names.width), bottom = std::max(menu->top + kMenuReach, names.top + names.height);
        add(Cutout::Kind::Menu, {left, top, right - left, bottom - top}, {menu->left, menu->top});
    }
    if (const auto* const pointer = play::pointer::the(); pointer && pointer->text && !pointer->text->invisible)
        add(Cutout::Kind::MouseText, {pointer->left + 17, pointer->top - 11, pointer->text->text_width, pointer->text->text_height}, {pointer->left, pointer->top});
    return count;
}
// The original cuts the icons off at the border of the picture. That is no border for somebody who sees a part of it.
void keep_menu_inside() {
    auto* const menu = play::popup::menu();
    if (!menu || menu->opening.value == g_moved_menu) return;
    g_moved_menu = menu->opening.value;
    if (!menu->opening) return;
    const int by_x = push_inside(menu->left, kMenuReach, platform::screen_width()), by_y = push_inside(menu->top, kMenuReach, platform::screen_height());
    if (!by_x && !by_y) return;
    const auto move = [&](play::XIIISprite* s) { if (s) s->set_location(s->left + by_x, s->top + by_y); };
    move(menu);
    for (const auto& icon : menu->icons) move(icon.get());
    for (const auto& arrow : menu->arrows) move(arrow.get());
}
// Of the picture. The window pushes the menu into the part that it shows; that is as if the part was pushed the other way.
play::action_names::Box part_around_menu(play::Point middle) {
    Area part;
    { const std::lock_guard guard(g_part_mutex); part = g_part; }
    if (!g_wanted || !part.width) return {0, 0, platform::screen_width(), platform::screen_height()};
    return {part.left - push_inside(middle.x - part.left, kMenuReach, part.width), part.top - push_inside(middle.y - part.top, kMenuReach, part.height), part.width, part.height};
}
void frame_part_on_minimap() {
    auto* const panel = play::panels::minimap_panel();
    if (!panel || !panel->minimap || !panel->view_frame) return;
    Area part;
    { const std::lock_guard guard(g_part_mutex); part = g_part; }
    const play::MiniMap* const m = panel->minimap.get();
    const auto* const ground = play::tile_layer().get();
    const double x = double(m->scale) / play::kCellWidth, y = double(m->scale) / play::kCellHeight;
    if (part.width) play::panels::set_view_frame(panel->view_frame.get(), m->left + int(x * (part.left + ground->offset_x)), m->top + int(y * (part.top + ground->offset_y)), int(x * part.width), int(y * part.height));
}

// ---- while a picture is drawn ----------------------------------------------------------------------------------------
bool is_panel(const base::XIIIAnimator* a) {
    namespace panels = play::panels;
    const base::XIIIAnimator* const all[] = {panels::messages(), panels::shortcuts(), panels::minimap_panel(), play::info_panel::panel(), panels::extension(), panels::wait_window()};
    return std::ranges::find(all, a) != std::end(all);
}
void finish_areas(bool with_interface, const uint16_t* picture, int stride) {
    for (size_t i = 0; i < g_layers.cutouts.size(); ++i) {
        Cutout& c = g_layers.cutouts[i];
        if (g_before[i].empty() == with_interface) continue;
        const auto& before = with_interface ? g_before[i] : c.city;
        const bool covers_all = c.area.height == platform::screen_height(); // with black dots, which a black city would hide
        cut(c, before.data(), picture + ptrdiff_t(c.area.top) * stride + c.area.left, stride, covers_all ? Cut::ChangedOrBlack : c.kind == Cutout::Kind::Panel ? Cut::All : Cut::Changed);
    }
}
void layer_begins(const base::XIIIAnimator* a) {
    if (g_stage == Stage::Nothing) {
        if (!g_wanted || !is_panel(a) || !mission_on_screen()) return;
        keep_menu_inside();
        frame_part_on_minimap();
        const size_t panels = find_areas();
        g_before.resize(g_layers.cutouts.size());
        for (size_t i = 0; i < g_layers.cutouts.size(); ++i) {
            save(g_layers.cutouts[i].area, g_layers.cutouts[i].city);
            if (i < panels) g_before[i].clear();
            else g_before[i].resize(1);           // filled when the panels are drawn
        }
        g_stage = Stage::Panels;
    } else if (g_stage == Stage::Panels && a == mission_on_screen()->interface_cell.get()) {
        const platform::Graphic& g = *platform::get_background();
        finish_areas(false, g.pixels.get(), g.width);
        for (size_t i = 0; i < g_before.size(); ++i) if (!g_before[i].empty()) save(g_layers.cutouts[i].area, g_before[i]);
        g_stage = Stage::Interface;
    }
}

// ---- the mouse -------------------------------------------------------------------------------------------------------
constexpr guest::addr kScrollFieldTable = 0x4f28e4;
bool finds(const platform::Region& r, int32_t x, int32_t y) {
    const uint8_t part = platform::g_mouse_part;
    const bool inside = r.contains(x, y);
    const auto* const mission = part ? mission_on_screen() : nullptr;
    if (!mission) return inside;
    const auto* const sprite = guest::ptr<play::XIIISprite>(r.owner);
    const base::XIIIList* const cell = sprite->list.get();
    if (sprite->table == play::kProgram.at(kScrollFieldTable)) return belongs(part, true, static_cast<const base::ScrollField*>(sprite)->direction, inside);
    const bool is_city = cell == play::desktop().get() || cell == play::tile_layer().get() || cell == play::thing_layer().get() || cell == play::projectile_layer().get() || cell == mission->interface_cell.get();
    return belongs(part, is_city, -1, inside);
}
void follow(const platform::MousePlace& place, int32_t& x, int32_t& y) {
    if (!(place.part & platform::MousePlace::kCity) || !mission_on_screen() || menu_is_shown()) return; // the menu does not scroll
    const auto* const ground = play::tile_layer().get();
    x = std::clamp(x + place.view_x - ground->offset_x, 0, platform::screen_width() - 1);
    y = std::clamp(y + place.view_y - ground->offset_y, 0, platform::screen_height() - 1);
}
} // namespace

void install() {
    g_installed = true;
    play::extras::layer_begins = &layer_begins;
    play::extras::mission_ends = [] { ++g_missions; };
    play::mission::looks_at = [](int32_t x, int32_t y) { ++g_jump; g_jump_to = {x, y}; };
    platform::mouse_hooks = {&finds, &follow};
    play::action_names::view = &part_around_menu;
}
void want_layers(bool on) { g_wanted = on; }
void show_part(const Area& a) {
    const std::lock_guard guard(g_part_mutex);
    g_part = a;
}
const Layers& finish(const platform::Frame& f) {
    static bool framed = false;                   // the mini map shows our part
    g_layers.valid = g_stage == Stage::Interface && f.bpp == 16;
    if (g_layers.valid) finish_areas(true, reinterpret_cast<const uint16_t*>(f.pixels), f.pitch / 2);
    else g_layers.cutouts.clear();
    g_stage = Stage::Nothing;
    if (framed && !g_layers.valid && mission_on_screen()) play::panels::show_view(play::panels::minimap_panel(), play::view().get());
    framed = g_layers.valid;
    return g_layers;
}
void describe(Scene& s) {
    if (!g_installed) return;
    const RunningMission* const mission = play::running::mission();
    s.mission = mission ? g_missions : 0;
    s.jump = g_jump;
    s.jump_to = g_jump_to;
    if (!mission_on_screen()) return;
    const auto* const ground = play::tile_layer().get();
    s.view = {ground->offset_x, ground->offset_y};
    s.map = {ground->virtual_width, ground->virtual_height};
    const auto* const window = play::panels::wait_window();
    if (!mission->scrolls || (window && window->animating) || !platform::g_timer) return;
    const auto is_on = [&](int way) { return mission->scrolls & 0x11 << way ? 1 : 0; };
    s.scrolls = {is_on(play::MissionLevel::kToRight) - is_on(play::MissionLevel::kToLeft), is_on(play::MissionLevel::kDown) - is_on(play::MissionLevel::kUp)};
    s.scroll_speed = 2.0 * play::running::scroll_speed(play::running::mission()) / std::max(platform::g_timer->step, 1u);
}
} // namespace hgn::game::zoom
