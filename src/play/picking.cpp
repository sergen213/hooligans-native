#include "play/picking.h"
#include "platform/events.h"
#include "platform/input.h"
#include "platform/pointer.h"
#include "play/extras.h"
#include "play/running.h"
#include "ui/selector.h"
#include "ui/sprite.h"
#include <algorithm>
#include <utility>

namespace hgn::play::picking {
// ---- the choice, without the game --------------------------------------------------------------------------------
int32_t nearest(std::span<const Candidate> people, Point pointer, float farthest) {
    int32_t best = -1;
    double best_distance = 0;                     // squared
    for (size_t i = 0; i < people.size(); ++i) {
        const Candidate& c = people[i];
        const double x = double(c.middle.x) - pointer.x, y = double(c.middle.y) - pointer.y, distance = x * x + y * y;
        if (distance > double(farthest) * double(farthest)) continue;
        if (best >= 0) {
            const Candidate& b = people[size_t(best)];
            if (distance != best_distance ? distance > best_distance : c.is_own != b.is_own ? b.is_own : c.depth <= b.depth) continue;
        }
        best = int32_t(i);
        best_distance = distance;
    }
    return best;
}
bool is_rectangle(Point down, Point up) {
    constexpr int32_t kLargestClick = 3;          // pixels both ways, with the one under the mouse
    const auto size = [](int32_t from, int32_t to) { return to > from ? to - from + 1 : from - to; };
    return size(down.x, up.x) > kLargestClick && size(down.y, up.y) > kLargestClick;
}
bool is_still(Point down, Point up) {
    constexpr int32_t kWobble = 8;
    return std::abs(up.x - down.x) <= kWobble && std::abs(up.y - down.y) <= kWobble;
}
Chosen choose(const Places& p, Point pointer, float farthest) {
    if (p.has_answer && p.pointer.x == pointer.x && p.pointer.y == pointer.y) return p.marked;
    const auto marked = std::ranges::find_if(p.people, [&](const Candidate& c) { return Chosen{c.number, c.thing} == p.marked; });
    if (marked != p.people.end() && nearest({&*marked, 1}, pointer, farthest) == 0) return p.marked;
    const int32_t i = nearest(p.people, pointer, farthest);
    return i < 0 ? Chosen{} : Chosen{p.people[size_t(i)].number, p.people[size_t(i)].thing};
}
Places& History::begin() {
    Places& next = all_[(newest_ + 1) % kLength];
    next.people.clear();
    next.marked = {};
    next.has_answer = false;
    return next;
}
void History::keep(bool is_mark_drawn) {
    const size_t place = (newest_ + 1) % kLength;
    Places &next = all_[place], &last = all_[newest_];
    if (count_ && last.view.x == next.view.x && last.view.y == next.view.y && last.people == next.people && (!is_mark_drawn || last.marked == next.marked)) {
        last.pointer = next.pointer;
        last.marked = next.marked;
        last.has_answer = next.has_answer;
        return;
    }
    if (!++number_) ++number_;                    // 0 has a meaning
    next.number = number_;
    newest_ = place;
    count_ = std::min(count_ + 1, kLength - 1);   // the oldest one is about to be filled again
}
const Places* History::find(uint32_t number) const {
    for (size_t i = 0; i < count_; ++i) if (const Places& p = all_[(newest_ + kLength - i) % kLength]; p.number == number) return &p;
    return newest();
}

// ---- exactly under the pointer -----------------------------------------------------------------------------------
namespace {
bool g_takes_near = false;
History g_history;
const Thing* g_marked = nullptr;                  // only while the picture is drawn
Point g_pressed_mouse{};                          // where the button went down, on the screen

Chosen chosen(const Thing* t) { return t ? Chosen{int32_t(t->info->number), guest::to_guest(t)} : Chosen{}; }
const Thing* living(Chosen c) {
    const Thing* const t = c.number ? the_mission()->things->find(c.number) : nullptr;
    return t && guest::to_guest(t) == c.thing && can_be_taken(t) ? t : nullptr;
}

Point pointer_in_layer() {
    const ThingLayer* const layer = thing_layer().get();
    return {::hgn::platform::g_mouse_x - layer->left + layer->offset_x, ::hgn::platform::g_mouse_y - layer->top + layer->offset_y};
}
bool is_at(const Thing* t, int32_t x, int32_t y) { // as the game decides it: the whole rectangle of small people counts
    constexpr int32_t kSmall = 1;                 // kind of resource; not the riot police
    if (t->sprite->resource->kind != kSmall) return !appearance::is_transparent(t->sprite.get(), uint32_t(x), y);
    const Area a = area_of(t->sprite->frame.get());
    x -= t->sprite->left + a.left;
    y -= t->sprite->top + a.top;
    return x >= 0 && y >= 0 && x < a.width && y < a.height;
}
// A click goes from the front to the back until somebody uses it. People of a player do; vehicles do something and pass it on; people of
// nobody only pass it on. Of two vehicles the front one counts: the pointer and the right button mean that one.
const Thing* taken_by_click(const std::vector<const Thing*>& candidates) {
    if (candidates.size() == 1) return candidates[0];
    const Thing *vehicle = nullptr, *nobody = nullptr;
    size_t left = candidates.size();
    for (const auto* r = ::hgn::platform::last_region(); r && left; r = ::hgn::platform::previous_region(r)) {
        const auto found = std::ranges::find_if(candidates, [&](const Thing* t) { return guest::to_guest(t->sprite.get()) == r->owner; });
        if (found == candidates.end()) continue;
        --left;
        const Thing* const t = *found;
        if (t->is_unit() && t->info->owner) return t;
        const Thing*& first = t->is_unit() ? nobody : vehicle;
        if (!first) first = t;
    }
    return vehicle ? vehicle : nobody;
}
const Thing* exactly_at(Point p) {
    static std::vector<const Thing*> candidates;
    candidates.clear();
    each_near(p.x, p.y, kLargest, kLargest, [&](const Thing* t) { if (is_at(t, p.x, p.y)) candidates.push_back(t); });
    return taken_by_click(candidates);
}

// ---- beside the pointer ------------------------------------------------------------------------------------------
const ::hgn::platform::Region* region_of(const Thing* t) { return guest::ptr<const ::hgn::platform::Region>(t->sprite->data); }
bool got_click(const Thing* t) {                  // not when the map has moved it under the mouse since
    const ::hgn::platform::Region* const r = region_of(t);
    return r && r->with_mouse && r->button == ::hgn::platform::kLeftButton && t->sprite->hovered;
}
const Thing* building_at(Point p) {               // a click there opens its page
    constexpr int32_t kNotShown = 8;
    const int32_t x = ::hgn::platform::g_mouse_x, y = ::hgn::platform::g_mouse_y;
    const ThingArray& all = *the_mission()->things;
    for (int32_t i = 0; i < all.count; ++i) {
        const Thing* const t = all.find(i);
        if (!t || !t->shown || !t->sprite || !t->sprite->data) continue;
        if (!region_of(t)->contains(x, y)) continue;
        const int32_t kind = t->building_kind();
        if (kind && kind != kNotShown && !appearance::is_transparent(t->sprite.get(), uint32_t(p.x), p.y)) return t;
    }
    return nullptr;
}
constexpr int32_t kMiddle = 14;                   // of a person above his feet, in all actions
void note_people(Places& to) {                    // those that a click could take
    const ThingLayer* const layer = thing_layer().get();
    to.view = {layer->offset_x - layer->left, layer->offset_y - layer->top};
    const int32_t half_width = layer->width / 2, half_height = layer->height / 2, margin = int32_t(reach) + 1 + kMiddle + kLargest; // the place where somebody is drawn may be behind him
    each_near(layer->offset_x + half_width, layer->offset_y + half_height, half_width + margin, half_height + margin, [&](const Thing* t) {
        if (!t->is_unit() || !t->info->owner) return; // a click does nothing to people of nobody
        const Point shift = extras::shift_of(t->sprite.get());
        const int32_t feet = t->sprite->top + shift.y;
        to.people.push_back({{t->sprite->left + shift.x, feet - kMiddle}, t->info->owner == files()->player, feet, int32_t(t->info->number), guest::to_guest(t)});
    });
}
bool is_dragged() {
    // An enlarged city glides under the mouse. Nobody can tell that from a drag, so there only the rectangle of the game counts.
    return !(::hgn::platform::mouse_place().part & ::hgn::platform::MousePlace::kCity) && !is_still(g_pressed_mouse, {::hgn::platform::g_mouse_x, ::hgn::platform::g_mouse_y});
}
Point pressed_at() {                              // in the layer of the ground, which lies like that of the things
    const auto* const s = static_cast<const ui::XIIISelector*>(the_mission()->selector.get());
    return {s->start_x, s->start_y};
}
bool draws_rectangle(Point p) {
    const auto* const s = static_cast<const ui::XIIISelector*>(the_mission()->selector.get());
    return s && s->selecting && (is_rectangle(pressed_at(), p) || is_dragged());
}

// Whom the player saw marked when the button went down. The game hears of it later, when people have already taken their next step.
Chosen seen_at_press() {
    const ::hgn::platform::MousePlace seen = ::hgn::platform::mouse_place();
    const Places* const p = seen.places ? g_history.find(seen.places) : g_history.newest();
    if (!p) return {};
    // Of an enlarged city the platform has found the place on the map.
    const Point now = pointer_in_layer(), then{::hgn::platform::g_mouse_x + p->view.x, ::hgn::platform::g_mouse_y + p->view.y};
    return choose(*p, seen.part & ::hgn::platform::MousePlace::kCity ? now : then, reach);
}
// The click has gone through all things without one that uses it, and reached the ground.
bool click_beside(RunningMission* m, uint32_t flags) {
    constexpr uint32_t kDown = 4, kDouble = 64;
    static Chosen pressed, pressed_before;
    static bool is_pressed = false;               // the button went down on the ground, too, and not on a menu
    static bool was_double = false;               // the ground gets the second click of a double click twice, people get it once
    if (flags & kDown) {
        pressed_before = std::exchange(pressed, m->panels_hovered ? Chosen{} : seen_at_press());
        is_pressed = true;
        g_pressed_mouse = {::hgn::platform::g_mouse_x, ::hgn::platform::g_mouse_y};
        return false;
    }
    if (!(flags & kDouble ? is_pressed : std::exchange(is_pressed, false))) return false;
    if (!(flags & kDouble) && std::exchange(was_double, false)) return true;
    const Point p = pointer_in_layer();
    if (m->panels_hovered || !m->selector || is_rectangle(pressed_at(), p) || is_dragged()) return false;
    if (flags & kDouble && pressed != pressed_before) return false; // two people one after the other; the second click follows
    const Thing* const t = living(pressed);
    if (!t || !t->is_unit() || !t->info->owner) return false;
    for (const Thing* const other : {exactly_at(p), building_at(p)}) if (other && !other->is_unit() && got_click(other)) return false;
    was_double = flags & kDouble;
    return call<bool>(m, MissionLevel::kClickThing, t, flags);
}
} // namespace

// ---- in a mission ------------------------------------------------------------------------------------------------
void install() {
    g_takes_near = true;
    running::click_beside = &click_beside;
    extras::begin_with_picking();
}
void begin_picture(bool is_mark_drawn) {
    const RunningMission* const m = running::mission();
    g_marked = nullptr;
    const Point p = pointer_in_layer();
    const bool is_free = !m->panels_hovered && !m->menu_is_open;
    if (is_free) g_marked = exactly_at(p);
    if (!g_takes_near) return;
    Places& now = g_history.begin();
    note_people(now);
    if (is_free && !g_marked && !draws_rectangle(p) && !building_at(p)) g_marked = living(choose(now, p, reach));
    now.pointer = p;
    now.marked = chosen(g_marked);
    now.has_answer = true;
    g_history.keep(is_mark_drawn);
}
const Thing* marked() { return g_marked; }
uint32_t places() { return g_history.newest() ? g_history.newest()->number : 0; }
void forget() {
    g_history.forget();
    g_marked = nullptr;
}
Area area_of(const Frame* f) {
    const XIIIGraphicNode* const g = f ? f->graphic() : nullptr;
    return g ? Area{f->left + g->blit.left, f->top + g->blit.top, g->width, g->height} : Area{};
}
bool can_be_taken(const Thing* t) {
    if (!t->shown || !t->sprite || t->container || t->sprite->invisible || !(t->info->health > 0)) return false;
    return t->is_unit() ? !t->is_out_of_play() : t->is_vehicle();
}
} // namespace hgn::play::picking
