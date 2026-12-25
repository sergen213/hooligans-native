#include "play/space.h"
#include "base/stream.h"
#include "play/tables.h"
#include <algorithm>

namespace hgn::play {
namespace {
// The longer side; both are the same: x.
int32_t Point::* longer_side(const Point& size) { return size.y > size.x ? &Point::y : &Point::x; }
} // namespace

// ---- objects -------------------------------------------------------------------------------------------
void SpaceObject::unlink() {
    if (previous) previous->next = next;
    else node->first = next;
    if (next) next->previous = previous;
    next.value = previous.value = node.value = 0;
}
void SpaceNode::link(SpaceObject* o) {
    const addr self = guest::to_guest(o);
    o->previous.value = 0;
    o->node.value = guest::to_guest(this);
    o->next = first;
    if (first) first->previous.value = self;
    first.value = self;
}
void SpaceObject::insert_below(SpaceNode* from) {
    if (from) for (;;) {
        SpaceNode* inside = nullptr;
        for (const SpaceNode::Half half : {SpaceNode::kLow, SpaceNode::kHigh}) {
            const bool is_new = !from->halves[half];
            SpaceNode* const found = is_new ? from->create_half(half) : from->halves[half].get();
            if (!found) continue;
            if (found->contains(*this)) { inside = found; break; }
            if (is_new) from->destroy_half(half);
        }
        if (!inside) return from->link(this);
        from = inside;
    }
}
void SpaceObject::insert_from(SpaceNode* at) {
    if (!at) return;
    while (!at->contains(*this)) {
        SpaceNode* const above = at->parent.get();
        if (!above) return at->link(this);
        if (!at->first && !at->halves[0] && !at->halves[1]) {
            if (above->halves[0].get() == at) above->destroy_half(SpaceNode::kLow);
            else if (above->halves[1].get() == at) above->destroy_half(SpaceNode::kHigh);
        }
        at = above;
    }
    insert_below(at);
}

// ---- nodes ---------------------------------------------------------------------------------------------
SpaceNode* SpaceNode::root() {
    SpaceNode* n = this;
    while (n->parent) n = n->parent.get();
    return n;
}
SpaceNode* SpaceNode::create_half(Half half) {
    const auto axis = longer_side(size);
    const int32_t all = std::max(size.*axis, 0), upper = all / 2, lower = all - upper;
    if (call<int32_t>(this, kGetSmallest) >= all) return nullptr;
    const port::Temporary<Point> at, extent;
    *at = place;
    *extent = size;
    if (half == kHigh) (*at).*axis += lower;
    (*extent).*axis = half == kHigh ? upper : lower;
    halves[half].value = call<addr>(this, kCreateNode, &*at, &*extent);
    halves[half]->parent.value = guest::to_guest(this);
    return halves[half].get();
}
void SpaceNode::destroy_half(Half half) {
    halves[half]->delete_this();
    halves[half].value = 0;
}
template <class Wanted, class Function> uint8_t SpaceNode::visit(SpaceObject* with, Wanted wanted, Function function) {
    uint8_t answers = 0;
    for (SpaceObject* o = first.get(); o; o = next_object.get()) {
        next_object = o->next;
        if (o != with && wanted(o)) answers |= function(o);
    }
    for (const auto& half : halves) if (half && half->touches(*with)) answers |= half->visit(with, wanted, function);
    next_object.value = 0;
    return answers;
}
uint8_t SpaceNode::announce(SpaceObject* added) {
    return visit(added, [=](SpaceObject* o) { return o->touches(*added); }, [=](SpaceObject* o) { return call<uint8_t>(o, SpaceObject::kAdded, added); });
}
uint8_t SpaceNode::show_to(SpaceObject* viewer) {
    return visit(viewer, [=](SpaceObject* o) { return o->touches(*viewer); }, [=](SpaceObject* o) { return call<uint8_t>(viewer, SpaceObject::kSee, o); });
}
uint8_t SpaceNode::copy_to(SpaceObject* patch) {
    return visit(patch, [=](SpaceObject* o) { return patch->contains(*o); }, [=](SpaceObject* o) { return call<uint8_t>(patch, SpaceObject::kTake, o); });
}

namespace space {
SpaceBounds* construct_bounds(SpaceBounds* b, Point place, Point size, addr table) {
    construct_xiii_object(kProgram, b);
    use_table(b, table);
    b->place = place;
    b->size = size;
    return b;
}
SpaceObject* construct_object(SpaceObject* o, addr table) {
    construct_bounds(o, {}, {}, table);
    o->node.value = o->next.value = o->previous.value = 0;
    return o;
}
SpaceNode* construct_node(SpaceNode* n, addr table) {
    construct_bounds(n, {}, {}, table);
    n->first.value = n->next_object.value = n->parent.value = n->halves[0].value = n->halves[1].value = 0;
    return n;
}
void destruct_object(SpaceObject* o) {
    if (o->node) {
        if (o->node->next_object.get() == o) o->node->next_object = o->next;
        o->unlink();
    }
    base::destruct_object(kProgram, o);
}
SpaceNode* create_node(SpaceNode*, const Point* place, const Point* size) {
    auto* const n = guest::ptr<SpaceNode>(allocate(sizeof(SpaceNode)));
    if (!n) return nullptr;
    construct_bounds(n, *place, *size, tables::kSpaceNode);
    n->first.value = n->parent.value = n->halves[0].value = n->halves[1].value = 0; // next_object stays as it is
    return n;
}
int32_t smallest_node(SpaceNode*) { return 1; }
void do_clear(SpaceNode* n) {
    for (SpaceObject* o = n->first.get(); o;) {
        SpaceObject* const next = o->next.get();
        destroy_object(o);
        o = next;
    }
    n->first.value = 0;
    for (auto& half : n->halves) destroy(half);
}

// ---- files ---------------------------------------------------------------------------------------------
namespace {
bool load_point(XIIIStream* stream, Point* p) {
    for (int32_t Point::* const axis : {&Point::x, &Point::y}) {
        port::Temporary<int32_t> value;
        if (!stream->read_integer(&*value)) return false;
        p->*axis = *value;
    }
    return true;
}
bool save_point(XIIIStream* stream, const Point& p) { return stream->write_integer(uint32_t(p.x)) && stream->write_integer(uint32_t(p.y)); }
} // namespace
bool load_place(SpaceBounds* b, XIIIStream* stream) { return load_point(stream, &b->place); }
bool save_place(SpaceBounds* b, XIIIStream* stream) { return save_point(stream, b->place); }
bool load_size(SpaceBounds* b, XIIIStream* stream) { return load_point(stream, &b->size); }
bool save_size(SpaceBounds* b, XIIIStream* stream) { return save_point(stream, b->size); }
bool load_objects(SpaceNode* n, XIIIStream* stream) {
    port::Temporary<int32_t> count;
    if (!stream->read_integer(&*count)) return false;
    SpaceObject* before = nullptr;
    for (int32_t i = 0; i < *count; ++i) {
        XIIIObject* const loaded = load_object(kProgram, stream, nullptr);
        auto* const o = object_cast<SpaceObject>(loaded);
        if (!o) {
            destroy_object(loaded);
            return false;
        }
        o->node.value = guest::to_guest(n);
        o->previous.value = guest::to_guest(before);
        (before ? before->next : n->first).value = guest::to_guest(o);
        before = o;
    }
    return true;
}
bool save_objects(SpaceNode* n, XIIIStream* stream) {
    uint32_t count = 0;
    for (const SpaceObject* o = n->first.get(); o; o = o->next.get()) ++count;
    if (!stream->write_integer(count)) return false;
    for (SpaceObject* o = n->first.get(); o; o = o->next.get()) if (!save_object(kProgram, o, stream, 0)) return false;
    return true;
}
bool load_half(SpaceNode* n, XIIIStream* stream, SpaceNode::Half half) {
    port::Temporary<bool> there;
    if (!stream->read_bool(&*there)) return false;
    n->halves[half].value = *there ? guest::to_guest(object_cast<SpaceNode>(load_object(kProgram, stream, nullptr))) : 0;
    return !*there || n->halves[half];
}
bool save_half(SpaceNode* n, XIIIStream* stream, SpaceNode::Half half) {
    if (!n->halves[half]) return stream->write_byte(0);
    return stream->write_byte(1) && save_object(kProgram, n->halves[half].get(), stream, 0);
}

// ---- drawings ------------------------------------------------------------------------------------------
namespace {
struct Side { int32_t at; bool is_drawn; };
struct Frame { Side left, top, right, bottom; };  // on the picture; a side is not drawn when it lies outside
int32_t on(const Point& p, int32_t axis) { return axis ? p.y : p.x; }

bool draw_frame(XIIIGraphicNode* map, Frame f) {
    if (f.left.at >= map->width || f.right.at < 0 || f.top.at >= map->height || f.bottom.at < 0) return false;
    if (f.left.at < 0) f.left = {0, false};
    if (f.right.at >= map->width) f.right = {map->width - 1, false};
    if (f.top.at < 0) f.top = {0, false};
    if (f.bottom.at >= map->height) f.bottom = {map->height - 1, false};
    const auto line = [map](int32_t x, int32_t y, int32_t w, int32_t h) {
        platform::select_pixel_at(map->canvas, x, y);
        next_line(map, w, h);
    };
    const int32_t w = f.right.at - f.left.at, h = f.bottom.at - f.top.at;
    if (f.left.is_drawn) line(f.left.at, f.top.at, 0, h);
    if (f.right.is_drawn) line(f.right.at, f.top.at, 0, h);
    if (f.top.is_drawn) line(f.left.at, f.top.at, w, 0);
    if (f.bottom.is_drawn) line(f.left.at, f.bottom.at, w, 0);
    return true;
}
void select_color(SpaceBounds* b, XIIIGraphicNode* map) {
    port::Temporary<Color> color;
    map->pen_color = platform::convert_rgb(call<const Color*>(b, SpaceBounds::kGetColor, &*color));
}
} // namespace
void next_line(XIIIGraphicNode* map, int32_t x, int32_t y) { platform::next_line(map->canvas, x, y, map->pen_color); }
bool draw(SpaceBounds* b, XIIIGraphicNode* map, float scale, int32_t axis_x, int32_t axis_y) {
    const auto scaled = [scale](int32_t v) { return truncate(v * double(scale)); };
    const int32_t x = scaled(on(b->place, axis_x)), y = scaled(on(b->place, axis_y));
    return draw_frame(map, {{x, true}, {y, true}, {x + scaled(on(b->size, axis_x)), true}, {y + scaled(on(b->size, axis_y)), true}});
}
bool draw_part(SpaceBounds* b, XIIIGraphicNode* map, const SpaceBounds* part, float scale, int32_t axis_x, int32_t axis_y) {
    const auto scaled = [scale](int32_t v) { return truncate(v * double(scale)); };
    const auto first = [&](int32_t axis) {
        const int32_t own = on(b->place, axis), other = on(part->place, axis);
        return own >= other ? Side{scaled(own - other), true} : Side{0, false};
    };
    const auto last = [&](int32_t axis) {
        const int32_t own = on(b->end(), axis), other = on(part->place, axis);
        return own < on(part->end(), axis) ? Side{scaled(own - other), true} : Side{scaled(on(part->size, axis)), false};
    };
    return draw_frame(map, {first(axis_x), first(axis_y), last(axis_x), last(axis_y)});
}
bool draw_node(SpaceNode* n, XIIIGraphicNode* map, float scale, int32_t axis_x, int32_t axis_y) {
    select_color(n, map);
    if (!draw(n, map, scale, axis_x, axis_y)) return false;
    for (const auto& half : n->halves) if (half) call<bool>(half.get(), SpaceBounds::kDraw, map, scale, axis_x, axis_y);
    for (SpaceObject* o = n->first.get(); o; o = o->next.get()) {
        select_color(o, map);
        call<bool>(o, SpaceBounds::kDraw, map, scale, axis_x, axis_y);
    }
    return true;
}
bool draw_node_part(SpaceNode* n, XIIIGraphicNode* map, const SpaceBounds* part, float scale, int32_t axis_x, int32_t axis_y) {
    select_color(n, map);
    if (!draw_part(n, map, part, scale, axis_x, axis_y)) return false;
    const auto draw_child = [&](SpaceBounds* child) { call<bool>(child, SpaceBounds::kDrawPart, map, part, scale, axis_x, axis_y); };
    for (const auto& half : n->halves) if (half && half->touches(*part)) draw_child(half.get());
    for (SpaceObject* o = n->first.get(); o; o = o->next.get()) if (o->touches(*part)) {
        select_color(o, map);
        draw_child(o);
    }
    return true;
}
} // namespace space
} // namespace hgn::play
