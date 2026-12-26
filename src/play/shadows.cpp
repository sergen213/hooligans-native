#include "play/shadows.h"
#include "platform/screen.h"
#include "play/shade.h"
#include "play/world.h"
#include "ui/sprite.h"
#include <cstring>
#include <optional>
#include <unordered_map>

namespace hgn::play::shadows {
namespace {
using Picture = ::hgn::platform::Graphic;
constexpr uint8_t kDarkness = 90;                 // of 255, about that of the painted shadows
constexpr int32_t kBuilding = 5, kBuildingPart = 7; // kinds of resources

struct Known {
    int32_t action;
    bool covered;                                 // the house was drawn half transparent, so every other pixel was missing
    CastShadow shadow;
};
Shade g_shade;
std::unordered_map<addr, Known> g_buildings;      // by the thing
std::unordered_map<addr, CastShadow> g_moving;    // people and vehicles by their sprite; until the next step, because more pictures may show the same one
uint32_t g_step = 0;                              // of g_moving
std::unordered_map<addr, uint8_t> g_shaded;       // sprites of people who stand in the shadow of a house or a car, and how dark it is there

struct Part {                                     // of a sprite, relative to its place
    const Picture* picture;
    int32_t left, top;
    uint16_t clear;
    bool is_clear(int32_t x, int32_t y) const { return picture->row(y)[x] == clear; }
};
std::optional<Part> part_of(const XIIISprite* s) {
    const Frame* const f = s->frame.get();
    const XIIIGraphicNode* const g = f ? f->graphic() : nullptr;
    if (!g || !g->data || g->alpha_blending || g->blit.keys.source.mode != platform::ColorKey::One) return {};
    return Part{guest::ptr<const Picture>(g->data), f->left + g->blit.left, f->top + g->blit.top, uint16_t(platform::convert_rgb(&g->blit.keys.source.first))};
}
Outline outline_of(XIIISprite* s) {               // with all parts of its body
    std::vector<Part> parts;
    const auto take = [&](const XIIISprite* p) { if (const auto part = part_of(p)) parts.push_back(*part); };
    take(s);
    sprite::for_each_part(s, take);
    if (parts.empty()) return {};
    int32_t left = INT32_MAX, top = INT32_MAX, right = INT32_MIN, bottom = INT32_MIN;
    for (const Part& p : parts) {
        left = std::min(left, p.left);
        top = std::min(top, p.top);
        right = std::max(right, p.left + p.picture->width);
        bottom = std::max(bottom, p.top + p.picture->height);
    }
    Outline o{left, top, right - left, bottom - top, {}};
    o.seen.resize(size_t(o.width) * size_t(o.height));
    for (const Part& p : parts)
        for (int32_t y = 0; y < p.picture->height; ++y) {
            uint8_t* const row = &o.seen[size_t(p.top - top + y) * size_t(o.width) + size_t(p.left - left)];
            for (int32_t x = 0; x < p.picture->width; ++x) row[x] |= !p.is_clear(x, y);
        }
    return o;
}
bool is_painted(const Thing* t) { return std::strstr(thing::resource_name(t), "market"); } // stalls have their shadow on the ground, unlike all houses
const CastShadow& shadow_of_building(const Thing* t) {
    auto [known, is_new] = g_buildings.try_emplace(guest::to_guest(t));
    Known& k = known->second;
    if (is_new || k.action != t->action || (k.covered && !t->covered)) k = {t->action, t->covered, is_painted(t) ? CastShadow{} : shadow_of_body(outline_of(t->sprite.get()), kDarkness)};
    return k.shadow;
}
CastShadow shadow_of_person(const Appearance* s) {
    const auto p = part_of(s);
    if (!p) return {};
    Outline o{p->left, p->top, p->picture->width, p->picture->height, {}};
    o.seen.resize(size_t(o.width) * size_t(o.height));
    int32_t bottom = 0;
    for (int32_t y = 0; y < o.height; ++y)
        for (int32_t x = 0; x < o.width; ++x) if (!p->is_clear(x, y)) {
            o.seen[size_t(y) * size_t(o.width) + size_t(x)] = 1;
            bottom = y;
        }
    constexpr int32_t kFeet = 2;                  // the shadow begins between the feet, not at the toes
    return shadow_of_figure(o, float(bottom - kFeet), kDarkness);
}

const CastShadow& shadow_of_moving(const Thing* t) {
    auto [known, is_new] = g_moving.try_emplace(t->sprite.value);
    if (is_new) known->second = t->is_unit() ? shadow_of_person(t->sprite.get()) : shadow_of_body(outline_of(t->sprite.get()), kDarkness);
    return known->second;
}

bool is_seen(const Thing* t) { return t->shown && !t->container && !t->sprite->invisible; }
void before_things(const XIIIAnimator* a) {       // the ground has been drawn, the things come next
    const ThingLayer* const layer = thing_layer().get();
    if (!a || a != layer || XIIIAnimator::pass == XIIIAnimator::Pass::Advance) return;
    Picture* const screen = ::hgn::platform::get_background();
    if (const uint32_t step = the_engine()->frame_counter; step != g_step || XIIIAnimator::pass == XIIIAnimator::Pass::Whole) {
        g_step = step;
        g_moving.clear();
    }
    g_shaded.clear();
    g_shade.begin(screen->width, screen->height);
    const int32_t corner_x = layer->left - layer->offset_x, corner_y = layer->top - layer->offset_y;
    const auto each_thing = [&](auto f) {
        const ThingArray& all = *the_mission()->things;
        for (int32_t i = 0; i < all.count; ++i)
            if (const Thing* const t = all.find(i); t && t->sprite) f(t, t->sprite->left + corner_x, t->sprite->top + corner_y);
    };
    constexpr int32_t kReach = 600;               // no house is larger; its shadow may be seen when it is not
    each_thing([&](const Thing* t, int32_t x, int32_t y) {
        if (t->info->z != 0 || x < -kReach || y < -kReach || x > screen->width + kReach || y > screen->height + kReach) return;
        const int32_t kind = t->resource ? int32_t(t->resource->kind) : 0;
        if (kind == kBuilding || kind == kBuildingPart) g_shade.add(shadow_of_building(t), x, y);
        else if (t->is_vehicle() && is_seen(t)) g_shade.add(shadow_of_moving(t), x, y);
    });
    each_thing([&](const Thing* t, int32_t x, int32_t y) {
        if (!t->is_unit() || !is_seen(t)) return;
        constexpr int32_t kBeside = 6;            // so that it changes softly for somebody who walks
        if (const int dark = (g_shade.at(x - kBeside, y) + g_shade.at(x, y) + g_shade.at(x + kBeside, y)) / 3) g_shaded[guest::to_guest(t->sprite.get())] = uint8_t(dark);
    });
    each_thing([&](const Thing* t, int32_t x, int32_t y) { if (t->is_unit() && is_seen(t) && !t->is_out_of_play()) g_shade.add(shadow_of_moving(t), x, y); });
    g_shade.darken(screen->pixels.get());
}
bool is_dark_spot(const XIIISprite* s) { return s->table == kProgram.at(tables::kShadow); }
void darken_person(const XIIISprite* s, int32_t left, int32_t top) { // who stands in a shadow is dark as well
    const auto shaded = g_shaded.find(guest::to_guest(s));
    if (shaded == g_shaded.end()) return;
    const auto p = part_of(s);
    if (!p) return;
    Picture* const screen = ::hgn::platform::get_background();
    for (int32_t y = std::max(0, -top); y < std::min(p->picture->height, screen->height - top); ++y)
        for (int32_t x = std::max(0, -left); x < std::min(p->picture->width, screen->width - left); ++x)
            if (!p->is_clear(x, y)) screen->row(top + y)[left + x] = darkened(screen->row(top + y)[left + x], shaded->second);
}
} // namespace

void install() {
    XIIIAnimator::before_children = &before_things;
    sprite::extras = {&is_dark_spot, &darken_person};
}
void forget() {
    g_buildings.clear();
    g_moving.clear();
    g_shaded.clear();
}
} // namespace hgn::play::shadows
