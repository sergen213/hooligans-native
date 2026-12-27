#include "play/motion.h"
#include "base/graphic.h"
#include "play/world.h"
#include "ui/sprite.h"
#include <algorithm>
#include <cstdlib>
#include <unordered_map>
#include <utility>
#include <vector>

namespace hgn::play::motion {
namespace {
std::unordered_map<addr, Known> g_now, g_before;  // by the sprite: in this step and in the last one
std::unordered_map<addr, Point> g_ways;           // of the sprites that move, see way_from()
std::vector<Point> g_seen_ways;                   // the different ones among those in the view
double g_part = 1;

bool is_same(Point a, Point b) { return a.x == b.x && a.y == b.y; }
bool is_shown(const XIIISprite* s) { return s->animating && !s->invisible; }

template <class F> void each_shown(const Layer* layer, F f) {
    for (const XIIINode* n = layer->first.get(); n; n = n->next.get())
        if (const auto* const s = static_cast<const XIIISprite*>(n); is_shown(s)) f(s);
}
void find_way(const XIIISprite* s) {
    const addr key = guest::to_guest(s);
    const Known now{{s->left, s->top}, s->frame_counter, s->table};
    g_now.emplace(key, now);
    const auto before = g_before.find(key);
    if (before == g_before.end()) return;
    if (const Point way = way_from(before->second, now); way.x || way.y) g_ways.emplace(key, way);
}
// What belongs to a person goes with him, also a circle that is new and signs that have just been started again.
void take_along(const XIIISprite* s) {
    if (!(s->flags & sprite_flag::kAppearance)) return;
    const auto own = g_ways.find(guest::to_guest(s));
    if (own == g_ways.end()) return;
    const Point way = own->second;
    const auto* const person = static_cast<const Appearance*>(s);
    for (const addr other : {person->mark.value, person->shadow.value}) if (other) g_ways.insert_or_assign(other, way);
    sprite::for_each_part(const_cast<XIIISprite*>(s), [&](const XIIISprite* part) { g_ways.insert_or_assign(guest::to_guest(part), way); });
}
bool is_in_view(const Layer* l, const XIIISprite* s, Point way) { // before or after the step
    const Frame* const f = s->frame.get();
    const XIIIGraphicNode* const g = f ? f->graphic() : nullptr;
    if (!g) return false;
    const auto meets = [](int32_t from, int32_t size, int32_t view_from, int32_t view_size) { return from < view_from + view_size && from + size > view_from; };
    const int32_t left = s->left + f->left + g->blit.left, top = s->top + f->top + g->blit.top;
    return meets(left + std::min(way.x, 0), g->width + std::abs(way.x), l->offset_x, l->width)
        && meets(top + std::min(way.y, 0), g->height + std::abs(way.y), l->offset_y, l->height);
}
void note_if_seen(const Layer* l, const XIIISprite* s) {
    const auto own = g_ways.find(guest::to_guest(s));
    if (own == g_ways.end()) return;
    const Point way = own->second;
    if (std::ranges::any_of(g_seen_ways, [&](Point other) { return is_same(way, other); })) return;
    if (is_in_view(l, s, way)) g_seen_ways.push_back(way);
}
} // namespace

bool begin_step() {
    std::swap(g_now, g_before);
    g_now.clear();
    g_ways.clear();
    g_seen_ways.clear();
    const Layer* const layers[]{thing_layer().get(), projectile_layer().get()};
    for (const Layer* const l : layers) each_shown(l, find_way);
    if (g_ways.empty()) return false;
    each_shown(layers[0], take_along);
    for (const Layer* const l : layers) each_shown(l, [l](const XIIISprite* s) { note_if_seen(l, s); });
    return !g_seen_ways.empty();
}
bool set_part(double part) {
    const double before = std::exchange(g_part, part);
    return std::ranges::any_of(g_seen_ways, [&](Point way) { return !is_same(rest_of_way(way, before), rest_of_way(way, part)); });
}
Point shift_of(const XIIISprite* s) {
    if (g_part >= 1) return {};
    const auto way = g_ways.find(guest::to_guest(s));
    return way == g_ways.end() ? Point{} : rest_of_way(way->second, g_part);
}
void forget() {
    g_now.clear();
    g_before.clear();
    g_ways.clear();
    g_seen_ways.clear();
}
} // namespace hgn::play::motion
