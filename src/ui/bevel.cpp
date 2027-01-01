#include "ui/bevel.h"
#include "base/cell.h"
#include "ui/body.h"
#include "ui/cells.h"
#include "ui/tables.h"
#include <algorithm>

namespace hgn::ui::bevel {
Bevel* construct(Bevel* b) {
    sprite::construct(b);
    use_table(b, tables::kBevel);
    b->framed.value = b->left_side.value = b->top_side.value = b->right_side.value = b->bottom_side.value = 0;
    b->style = kRaised | kRaised << kInnerShift;
    b->sides = kAllSides;
    return b;
}
void do_abort_reference_to(Bevel* b, XIIIObject* object) {
    sprite::do_abort_reference_to(b, object);
    forget(b->framed, object) || forget(b->left_side, object) || forget(b->top_side, object) || forget(b->right_side, object) || forget(b->bottom_side, object);
}
void set_up(Bevel* b, XIIIObject* framed, uint32_t style, uint32_t sides) {
    ListPopulation population(b);
    population.begin();
    call(b, Bevel::kSetFramed, framed);
    call(b, Bevel::kSetStyle, style);
    call(b, Bevel::kSetSides, sides);
    population.finish();
}
XIIIObject* set_framed(Bevel* b, XIIIObject* framed) {
    change_reference(b, b->framed, framed);
    if (auto* const sprite = object_cast<XIIISprite>(b->framed.get())) body::attach(sprite->body.get(), b);
    return b->framed.get();
}
bool can_force(Bevel* b) {
    if (!(b->style & kOnlyWithFocus)) return true;
    const auto* const control = object_cast<XIIIControl>(b->framed.get());
    return control && control->focused;
}

// Lines that become shorter on both ends, so that the corners meet at an angle.
namespace {
template <class Line> void draw(XIIIGraphicNode* graphic, const Color* color, int32_t count, int32_t length, Line line) {
    graphic->create_lock();
    graphic->pen_color = platform::convert_rgb(color);
    for (int32_t i = 0; i < count; ++i) line(i, length - 2 * i);
    graphic->release_lock();
}
void draw_part(XIIIGraphicNode* graphic, const Color* color, uint32_t side, int32_t first, int32_t count, bool to_the_edge) {
    const int32_t w = graphic->width, h = graphic->height;
    const bool upright = side == kLeft || side == kRight;
    const int32_t length = to_the_edge ? (upright ? h : w) - 1 : upright ? h + 2 * (count - w) : w + 2 * (count - h);
    draw(graphic, color, count, length, [&](int32_t i, int32_t left) {
        const int32_t near = first + i, far = (upright ? w : h) - 1 - first - i;
        // The inner lines at the right and at the bottom start in the middle, and go back from there.
        const int32_t across = side == kLeft || side == kTop ? near : to_the_edge ? far : count - 1 - i;
        platform::select_pixel_at(graphic->canvas, upright ? across : near, upright ? near : across);
        platform::next_line(graphic->canvas, upright ? 0 : left, upright ? left : 0, graphic->pen_color);
    });
}
} // namespace
void draw_outer(Bevel* b, XIIIGraphicNode* graphic, const Color* color, uint32_t side) {
    if (graphic && b->style & kOuter) draw_part(graphic, color, side, 0, ((side == kLeft || side == kRight ? graphic->width : graphic->height) + 1) / 2, true);
}
void draw_inner(Bevel* b, XIIIGraphicNode* graphic, const Color* color, uint32_t side) {
    if (!graphic || !(b->style & kInner)) return;
    const int32_t half = (side == kLeft || side == kRight ? graphic->width : graphic->height) / 2;
    draw_part(graphic, color, side, half, half, false);
}
XIIISprite* create_side(Bevel* b, uint32_t side, int32_t left, int32_t top, int32_t width, int32_t height, Ptr<XIIIGraphicNode>* graphic) {
    if (!b->list) return nullptr;
    auto* const sprite = call<XIIISprite*>(b, Bevel::kCreateSprite);
    if (!b->list->append(sprite)) return nullptr;
    sprite->set_location(left, top);
    auto* const only = static_cast<Sequence*>(sprite->create_node());
    if (sprite->append(only)) {
        const XIIIEngine* const engine = the_engine();
        // Bevels of the same size and style share their pictures.
        XIIIGraphicNode* const paper = engine->level->graphics->add_filled(width, height, &engine->transparent_color, true, (b->style & 0xff) | side << 16);
        if (const Frame* const frame = sequence::add_graphic(only, paper, 0, 0, 1)) {
            graphic->value = frame->data;
            call(frame->graphic(), XIIIGraphicNode::kSetDefaultSourceKey);
            return sprite;
        }
        destroy_object(only);
    }
    destroy_object(sprite);
    return nullptr;
}
namespace {
struct Colors { Color left, top, right, bottom; };
Colors colors_of(uint32_t style) {
    const XIIIEngine* const engine = the_engine();
    const Color* const c = engine->colors;
    if (style & kRaised) return {c[0], c[1], c[2], c[3]};
    if (style & kSunken) return {c[2], c[3], c[0], c[1]};
    if (style & kFlat) return {c[4], c[4], c[4], c[4]};
    if (style & kInvisible) return {engine->transparent_color, engine->transparent_color, engine->transparent_color, engine->transparent_color};
    return {};
}
} // namespace
bool create_around(Bevel* b, int32_t left, int32_t top, int32_t width, int32_t height, int32_t bevel_width) {
    if (!b->framed || width <= 0 || height <= 0) return false;
    const int32_t w = bevel_width > 0 ? bevel_width : the_engine()->bevel_width;
    if (w <= 0) return false;
    struct Looks { Colors outer, inner; };
    port::Temporary<Looks> looks;
    looks->outer = colors_of(b->style);
    looks->inner = colors_of(b->style >> kInnerShift);
    struct Graphics { Ptr<XIIIGraphicNode> left, top, right, bottom; }; // a side that is not wanted has none; the original crashes then
    port::Temporary<Graphics> graphics;
    const auto create = [&](uint32_t side, uint32_t set_slot, int32_t x, int32_t y, int32_t side_width, int32_t side_height, Ptr<XIIIGraphicNode>* graphic) {
        return !(b->sides & side) || call<addr>(b, set_slot, call<addr>(b, Bevel::kCreateSide, side, x, y, side_width, side_height, graphic));
    };
    if (!create(kLeft, Bevel::kSetLeftSide, left - w, top - w, w, height + 2 * w, &graphics->left)) return false;
    const bool has_top = create(kTop, Bevel::kSetTopSide, left - w, top - w, width + 2 * w, w, &graphics->top);
    const bool has_right = has_top && create(kRight, Bevel::kSetRightSide, left + width, top - w, w, height + 2 * w, &graphics->right);
    const bool has_bottom = has_right && create(kBottom, Bevel::kSetBottomSide, left - w, top + height, width + 2 * w, w, &graphics->bottom);
    if (!has_bottom) {                            // the original does not find all that it has made
        if (has_right) destroy_object(b->left_side.get());
        if (has_top) destroy_object(b->bottom_side.get());
        destroy_object(b->right_side.get());
        return false;
    }
    draw_outer(b, graphics->right.get(), &looks->outer.right, kRight);
    draw_outer(b, graphics->bottom.get(), &looks->outer.bottom, kBottom);
    draw_outer(b, graphics->left.get(), &looks->outer.left, kLeft);
    draw_outer(b, graphics->top.get(), &looks->outer.top, kTop);
    draw_inner(b, graphics->left.get(), &looks->inner.left, kLeft);
    draw_inner(b, graphics->top.get(), &looks->inner.top, kTop);
    draw_inner(b, graphics->right.get(), &looks->inner.right, kRight);
    draw_inner(b, graphics->bottom.get(), &looks->inner.bottom, kBottom);
    return b->left_side || b->top_side || b->right_side || b->bottom_side;
}
void attach(Bevel* b, XIIISprite* framed) {
    body::attach(framed->body.get(), b);
    for (XIIISprite* const side : {b->top_side.get(), b->left_side.get(), b->bottom_side.get(), b->right_side.get()}) if (side) body::attach(b->body.get(), side);
    if (framed->prevented) framed->prevent_animation();
    else if (b->style & kOnlyWithFocus) b->prevent_animation();
}
void do_populate(Bevel* b) {
    const auto put_around = [b](XIIISprite* framed, const control::Bounds& place, int32_t width) {
        if (call<bool>(b, Bevel::kCreate, place.left, place.top, place.width, place.height, width)) call(b, Bevel::kAttach, framed);
    };
    if (const auto* const item = object_cast<XIIIItem>(b->framed.get())) {
        const auto* const first = static_cast<const XIIIItem*>(item->first.get());
        if (!first) return;
        control::Bounds place{};
        for (const XIIIItem* entry = first; entry; entry = static_cast<const XIIIItem*>(entry->next.get())) {
            const int32_t w = entry->control->paper->width, h = entry->control->paper->height;
            place.width = first->horizontal ? place.width + w : std::max(place.width, w);
            place.height = first->horizontal ? std::max(place.height, h) : place.height + h;
        }
        if (const XIIIPage* const around = item->control.get()) {
            place.left = around->left;
            place.top = around->top;
        }
        return put_around(first->control.get(), place, item->control ? int32_t(item->control->bevel_width) : 0);
    }
    auto* const bar = object_cast<XIIIScrollBar>(b->framed.get());
    auto* const control = bar ? bar : object_cast<XIIIControl>(b->framed.get());
    if (!control) return;
    port::Temporary<control::Bounds> place;
    call(control, XIIISprite::kGetMaximumBounds, &place->left, &place->top, &place->width, &place->height, bar != nullptr, true);
    put_around(control, *place, control->bevel_width);
}
} // namespace hgn::ui::bevel
