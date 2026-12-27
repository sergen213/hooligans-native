#include "play/health.h"
#include "platform/events.h"
#include "platform/screen.h"
#include "play/extras.h"
#include "play/marks.h"
#include "play/picking.h"
#include "ui/sprite.h"
#include <algorithm>
#include <vector>

namespace hgn::play::health {
namespace {
using picking::Area;
constexpr uint32_t kTabKey = 9, kAltKey = 18;
constexpr uint16_t kOwn = 0x07e0, kForeign = 0xf800, kNobodys = 0xffff; // green, red, white

Canvas canvas() {
    ::hgn::platform::Graphic* const screen = ::hgn::platform::get_background();
    return {screen->pixels.get(), screen->width, screen->height};
}
bool shows_all() { return ::hgn::platform::key_down(kTabKey) && !::hgn::platform::key_down(kAltKey); } // Alt+Tab leaves the game

// ---- drawing -----------------------------------------------------------------------------------------------------
Area area_of(const XIIISprite* s) { return picking::area_of(s->frame.get()); }
void add_seen(Outline& o, const XIIISprite* s) {
    const Area a = area_of(s);
    if (!a.width || s->invisible) return;
    const XIIIGraphicNode* const g = s->frame->graphic();
    if (!g->data || g->alpha_blending || g->blit.keys.source.mode != ::hgn::platform::ColorKey::One) return;
    const auto* const picture = guest::ptr<const ::hgn::platform::Graphic>(g->data);
    const auto clear = uint16_t(platform::convert_rgb(&g->blit.keys.source.first));
    for (int32_t y = 0; y < std::min(picture->height, a.height); ++y) {
        const uint16_t* const from = picture->row(y);
        uint8_t* const to = &o.seen[size_t(a.top - o.top + y) * size_t(o.width) + size_t(a.left - o.left)];
        for (int32_t x = 0; x < std::min(picture->width, a.width); ++x) to[x] |= from[x] != clear;
    }
}
template <class F> void each_picture(const Thing* t, F f) { // the signs above people are none of their body
    f(t->sprite.get());
    if (!t->is_unit()) sprite::for_each_part(t->sprite.get(), f);
}
const Outline& outline_of(const Thing* t) {
    static Outline o;
    int32_t left = INT32_MAX, top = INT32_MAX, right = INT32_MIN, bottom = INT32_MIN;
    each_picture(t, [&](const XIIISprite* s) {
        const Area a = area_of(s);
        if (!a.width) return;
        left = std::min(left, a.left);
        top = std::min(top, a.top);
        right = std::max(right, a.left + a.width);
        bottom = std::max(bottom, a.top + a.height);
    });
    o = {left, top, right - left, bottom - top, std::move(o.seen)};
    o.seen.assign(size_t(o.width) * size_t(o.height), 0);
    each_picture(t, [&](const XIIISprite* s) { add_seen(o, s); });
    return o;
}
uint16_t color_of(const Thing* t) {
    const int32_t owner = t->info->owner;
    return !owner ? kNobodys : owner == files()->player ? kOwn : kForeign;
}
Point head_of(const Thing* t) {                   // relative to its place
    int32_t left = INT32_MAX, right = INT32_MIN, top = 0;
    each_picture(t, [&](const XIIISprite* s) {
        if (const Area a = area_of(s); a.width) {
            left = std::min(left, a.left);
            right = std::max(right, a.left + a.width);
        }
        // the highest of the whole action, so that the bar does not dance
        for (const XIIINode* n = s->sequence ? s->sequence->first.get() : nullptr; n; n = n->next.get()) top = std::min(top, picking::area_of(static_cast<const Frame*>(n)).top);
    });
    return {t->is_unit() || left > right ? 0 : (left + right) / 2, top}; // people stand on their place, vehicles beside it
}
} // namespace

void after_sprite(const XIIISprite* s, int32_t left, int32_t top) {
    const ThingLayer* const layer = thing_layer().get();
    if (!layer || s->cell() != layer) return;
    const Thing* const marked = picking::marked();
    if (!marked || s != marked->sprite.get()) return;
    const Area a = area_of(s);
    // All parts lie inside of the outline, so it does not matter which of them have been drawn.
    draw_outline(canvas(), outline_of(marked), left - a.left, top - a.top, color_of(marked));
}
void after_things() {
    const Thing* const marked = picking::marked();
    const bool all = shows_all();
    if (!all && !marked) return;
    const ThingLayer* const layer = thing_layer().get();
    const Canvas screen = canvas();
    const auto draw = [&](const Thing* t) {
        const XIIISprite* const s = t->sprite.get();
        const Point shift = extras::shift_of(s), head = head_of(t);
        constexpr int32_t kGap = 2;
        draw_bar(screen, s->left + shift.x + head.x + layer->left - layer->offset_x, s->top + shift.y + head.y + layer->top - layer->offset_y - kGap, t->info->health);
    };
    if (all) picking::each_near(layer->offset_x + screen.width / 2, layer->offset_y + screen.height / 2, screen.width / 2 + picking::kLargest, screen.height / 2 + picking::kLargest, draw);
    if (marked) draw(marked);                     // above the others
}
} // namespace hgn::play::health
