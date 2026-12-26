// The layers of a mission: ground, things and projectiles. The things are drawn from the back to the front. A car is not simply behind or
// in front of a man: it covers an area, and only its cells tell which one it is. So a car is a composite with a list of what is drawn
// together with it.
#include "base/debug.h"
#include "play/arrays.h"
#include "play/effects.h"
#include "play/tiles.h"
#include "play/world.h"
#include "ui/cells.h"
#include "ui/effects.h"
#include "ui/sprite.h"

namespace hgn::play::layers {
// ---- sizes and scrolling ---------------------------------------------------------------------------------
Layer* construct(Layer* l, int32_t left, int32_t top, int32_t width, int32_t height) {
    construct_cell(kProgram, l);
    use_table(l, tables::kLayer);
    l->corner = {left, top};
    l->extent = {width, height};
    return l;
}
void on_populate(Layer* l) { call(l, XIIICell::kSetBounds, l->corner.x, l->corner.y, l->extent.x, l->extent.y); }
void set_size_in_tiles(Layer* l, int32_t width, int32_t height) { call(l, XIIICell::kSetVirtualSize, width * kTileSize, height * kTileSize); }
bool scroll_by(Layer* l, int32_t x, int32_t y) {
    x = std::max(x + l->offset_x, 0);
    y = std::max(y + l->offset_y, 0);
    if (x + l->width > l->virtual_width) x = l->virtual_width - l->width;
    if (y + l->height > l->virtual_height) y = l->virtual_height - l->height;
    if (x == l->offset_x && y == l->offset_y) return false;
    call(l, XIIICell::kScrollTo, x, y);
    return true;
}
bool scroll_to(Layer* l, int32_t x, int32_t y) {
    call(l, XIIICell::kScrollTo, x, y);
    return true;
}
void copy_to(Layer* l, XIIIGraphicNode* picture) {
    for (XIIINode* node = l->first.get(); node; node = node->next.get()) {
        const auto* const s = static_cast<const XIIISprite*>(node);
        const Frame* const f = s->frame.get();
        XIIIGraphicNode* const g = f ? f->graphic() : nullptr;
        if (!g || !g->data || g->alpha) continue; // hidden ones as well: the original asks for the address of is_animating() instead of calling it
        picture->copy(g, f->left + s->left - l->offset_x, f->top + s->top - l->offset_y);
    }
}
bool is_animating(const XIIIAnimator* a) { return a->animating; }

void on_populate_tiles(TileLayer* l) {
    on_populate(l);
    auto* const g = guest::ptr<TileGraphic>(allocate(sizeof(TileGraphic)));
    if (g) {
        sprite::construct(g);
        use_table(g, tables::kTileGraphic);
        g->columns = g->rows = 0;                 // left_tile, top_tile come later
        g->left_tile = g->top_tile = 0;
        g->map.value = g->picture.value = g->water_picture.value = g->water_tiles.value = g->water.value = 0;
        g->water_is_drawn = false;
        g->has_water = 0;
    }
    l->graphic.value = guest::to_guest(g);
    l->append(g);
    l->graphic->populate();
}
bool scroll_tiles_by(TileLayer* l, int32_t x, int32_t y) {
    if (!scroll_by(l, x, y)) return false;
    tiles::follow(l->graphic.get(), x, y);
    return true;
}
bool scroll_tiles_to(TileLayer* l, int32_t x, int32_t y) {
    if (!scroll_to(l, x, y)) return false;
    tiles::show(l->graphic.get(), x, y);
    return true;
}
void set_map(TileLayer* l, TileMap* map) {
    l->map.value = guest::to_guest(map);
    if (!l->graphic) return;
    l->graphic->map.value = guest::to_guest(map);
    tiles::draw(l->graphic.get());
}
void do_select_frame(Layer* l) {
    for (XIIINode *node = l->first.get(), *next; node; node = next) {
        next = node->next.get();
        Projectile* const p = object_cast<Projectile>(node);
        if (p && !p->animating) destroy_object(p);
    }
}
void on_populate_desktop(XIIICell* c) {
    constexpr int32_t kBorder = 4;
    const int32_t width = c->width, height = c->height;
    add_border(c, 0, 0, width, kBorder, MissionLevel::kUp);
    add_border(c, 0, 0, kBorder, height, MissionLevel::kToLeft);
    add_border(c, 0, height - kBorder, width, kBorder, MissionLevel::kDown);
    add_border(c, width - kBorder, 0, kBorder, height, MissionLevel::kToRight);
}
XIIISprite* add_border(XIIICell* c, int32_t left, int32_t top, int32_t width, int32_t height, int32_t direction) {
    auto* const s = guest::ptr<ScrollField>(allocate(sizeof(ScrollField)));
    if (s) construct_scroll_field(kProgram, s);
    c->append(s);
    s->populate();
    s->set_location(left, top);
    s->set_size(width, height);
    s->direction = direction;
    return s;
}

// ---- where things are ------------------------------------------------------------------------------------
namespace {
constexpr int32_t kNoLayer = -1;
int32_t z_of(const XIIISprite* s) { return s->flags & sprite_flag::kAppearance ? static_cast<const Appearance*>(s)->thing->info->z : kNoLayer; }
struct Depth { int32_t x, y, z; };
// A composite without parts has the largest number as its min_y. The original wraps around there, which decides what is drawn first.
int32_t sum(int32_t a, int32_t b) { return int32_t(uint32_t(a) + uint32_t(b)); }
int32_t difference(int32_t a, int32_t b) { return int32_t(uint32_t(a) - uint32_t(b)); }
Depth depth_of(const XIIINode* node) {
    if (node->flags & sprite_flag::kOwnDepth) {
        const auto* const p = static_cast<const HGEffectParticle*>(node);
        return {p->ground_x, p->ground_y, int32_t(p->of_safe)};
    }
    if (node->flags & sprite_flag::kComposite) {
        const auto* const c = static_cast<const Composite*>(node);
        const Thing* const t = c->thing.get();
        return {t->sprite->left, sum(t->sprite->top, c->min_y), t->info->z};
    }
    const auto* const s = static_cast<const XIIISprite*>(node);
    return {s->left, s->top, z_of(s)};
}
int32_t distance(const void* a, const void* b) { return int32_t(guest::to_guest(a) - guest::to_guest(b)); }
int32_t compare_depth(const XIIINode* a, const XIIINode* b) {
    const Depth d = depth_of(a), e = depth_of(b);
    if (d.z != e.z) return difference(d.z, e.z);
    if (d.y != e.y) return difference(d.y, e.y);
    if (d.x != e.x) return difference(d.x, e.x);
    return distance(a, b);
}
// The search may ask for the column to the left of the first one: that is the field before the array.
int32_t back_of(const Composite* c, int32_t column) { return (&c->first_column)[column - c->first_column + 1]; }
constexpr int32_t kMarginLeft = 9, kMarginRight = 14;
int32_t cells_between(const Composite* c, const XIIISprite* s) {
    const XIIISprite* const base = c->thing->sprite.get();
    return std::max(back_of(c, s->left / kCellWidth - base->left / kCellWidth) + base->top / kCellHeight - s->top / kCellHeight + 1, 0);
}
} // namespace
int32_t cells_in_front(const Composite* c, const XIIISprite* s) {
    if (!c->has_ground() || c->thing->info->z != z_of(s)) return 0;
    const XIIISprite* const base = c->thing->sprite.get();
    const int32_t low = base->left + c->min_x - kMarginLeft, high = base->left + c->max_x + kMarginRight;
    if (s->left < low) return s->top <= base->top + c->min_y;
    return s->left <= high && s->top <= base->top + c->max_y ? cells_between(c, s) : 0;
}
int32_t cells_inside(const Composite* c, const XIIISprite* s) {
    if (!c->has_ground() || c->thing->info->z != z_of(s)) return 0;
    const XIIISprite* const base = c->thing->sprite.get();
    if (s->left < base->left + c->min_x - kMarginLeft || s->left > base->left + c->max_x + kMarginRight) return 0;
    return s->top >= base->top + c->min_y && s->top <= base->top + c->max_y ? cells_between(c, s) : 0;
}
int32_t compare_in_composite(const Ptr<XIIISprite>* first, const Ptr<XIIISprite>* second) {
    const XIIISprite *const a = first->get(), *const b = second->get();
    const bool a_is_base = a->flags & sprite_flag::kBase, b_is_base = b->flags & sprite_flag::kBase;
    if (a_is_base || b_is_base) return a_is_base - b_is_base; // the car is in front
    return compare_depth(a, b);
}
int32_t compare_composites(const Ptr<Composite>* first, const Ptr<Composite>* second) {
    const Composite *const a = first->get(), *const b = second->get();
    if (a == b) return 0;
    if (!a->has_ground() || !b->has_ground()) return distance(a, b);
    if (const int32_t z = a->thing->info->z - b->thing->info->z) return z;
    const XIIISprite *const s = a->thing->sprite.get(), *const t = b->thing->sprite.get();
    // The first column and row that both have.
    constexpr int32_t kNone = INT32_MAX;
    int32_t column = kNone;
    for (int32_t i = (s->left + a->min_x) / kCellWidth; i <= (s->left + a->max_x) / kCellWidth; ++i)
        if (i * kCellWidth >= t->left + b->min_x && i * kCellWidth <= t->left + b->max_x) {
            column = i;
            break;
        }
    if (column != kNone) {                        // the original looks for a row as well, but does not use the result
        const int32_t difference = back_of(a, column - s->left / kCellWidth) - back_of(b, column - t->left / kCellWidth) + s->top / kCellHeight - t->top / kCellHeight;
        if (difference) return difference;
    }
    if (const int32_t y = s->top - t->top + a->min_y - b->min_y) return y;
    if (const int32_t x = s->left - t->left) return x;
    return distance(a, b);
}
int32_t compare_sprites(const Ptr<XIIISprite>* first, const Ptr<XIIISprite>* second) {
    const XIIINode *const a = first->get(), *const b = second->get();
    const bool a_is_composite = a->flags & sprite_flag::kComposite, b_is_composite = b->flags & sprite_flag::kComposite;
    if (a_is_composite && b_is_composite)
        return compare_composites(reinterpret_cast<const Ptr<Composite>*>(first), reinterpret_cast<const Ptr<Composite>*>(second));
    if (a_is_composite || b_is_composite) {       // what is behind a car is also behind all cars after it
        const auto* const composite = static_cast<const Composite*>(a_is_composite ? a : b);
        const auto* const s = static_cast<const XIIISprite*>(a_is_composite ? b : a);
        const CompositeArray& all = *the_thing_layer()->composites;
        for (int32_t i = 0; i < all.count; ++i) {
            if (cells_in_front(all[i], s)) return a_is_composite ? 1 : -1;
            if (all[i] == composite) break;
        }
    }
    return compare_depth(a, b);
}
int32_t compare_addresses(const addr* a, const addr* b) { return int32_t(*a - *b) >> 2; }

// ---- composites ------------------------------------------------------------------------------------------
void measure(Composite* c) {
    const Thing* const t = c->thing.get();
    arrays::insert_sorted(c->sprites, t->sprite.get());
    c->min_x = c->min_y = Composite::kNoMinimum;
    c->max_x = c->max_y = Composite::kNoMaximum;
    c->first_column = INT32_MAX;
    for (int32_t& b : c->back) b = Composite::kColumns; // meant as their number, but it is a large row, too
    const logic::GroundMap* const ground = t->info->ground.get();
    const int32_t direction = t->info->direction;
    int32_t x = 0, y = 0;
    for (int32_t i = 0; ground->point(direction, i, x, y);) {
        c->first_column = std::min<int32_t>(c->first_column, x);
        x *= kCellWidth;
        y *= kCellHeight;
        c->min_x = std::min<int32_t>(c->min_x, x);
        c->max_x = std::max<int32_t>(c->max_x, x);
        c->min_y = std::min<int32_t>(c->min_y, y);
        c->max_y = std::max<int32_t>(c->max_y, y);
        ++i;
    }
    for (int32_t i = 0; ground->point(direction, i, x, y); ++i) c->back[x - c->first_column] = std::min<int32_t>(c->back[x - c->first_column], y);
}
void destruct_composite(Composite* c) {
    use_table(c, tables::kComposite);
    constexpr port::Original<void(XIIINode*)> destruct_node{"hooligans", 0x44fe60};
    destruct_node(c);
    c->sprites.reserve(0, arrays::kSize);
}
namespace {
addr compare_key() { return port::place("hooligans", 0x447f40); }
addr keep_element() { return port::place("hooligans", 0x43e140); } // a function that does nothing
Composite* create_composite() {
    auto* const c = guest::ptr<Composite>(allocate(sizeof(Composite)));
    if (!c) return nullptr;
    arrays::construct<XIIISprite>(&c->sprites, port::place("hooligans", 0x447e80), port::place("hooligans", 0x4369a0), compare_key());
    construct_xiii_node(kProgram, c);
    use_table(c, tables::kComposite);
    c->sprites.compare = port::place("hooligans", 0x43d420);
    c->sprites.destroy = keep_element();
    c->min_x = c->min_y = Composite::kNoMinimum;
    c->max_x = c->max_y = Composite::kNoMaximum;
    return c;
}
template <class Wanted> Composite* find_composite(Wanted base) { // of a sprite; the layer is always that of the mission
    const CompositeArray& all = *the_thing_layer()->composites;
    for (int32_t i = 0; i < all.count; ++i) if (guest::to_guest(all[i]->thing->sprite.get()) == guest::to_guest(base)) return all[i];
    return nullptr;
}
void order(XIIISprite* s) { appearance::order_parts(static_cast<Appearance*>(s)); }
} // namespace

// ---- things ----------------------------------------------------------------------------------------------
Array* construct_sprites(Array* a, bool owns) {
    arrays::construct<XIIISprite>(a, owns ? port::place("hooligans", 0x447e80) : 0, port::place("hooligans", 0x4369a0), 0);
    a->compare = port::place("hooligans", 0x447ee0);
    a->compare_key = compare_key();
    return a;
}
Array* construct_composites(Array* a) { return arrays::construct<Composite>(a, keep_element(), port::place("hooligans", 0x43d6d0), compare_key()); }
ThingLayer* construct_things(ThingLayer* l, int32_t left, int32_t top, int32_t width, int32_t height) {
    construct(l, left, top, width, height);
    use_table(l, tables::kThingLayer);
    variable<ThingLayer>(0x546248).value = guest::to_guest(l);
    auto* const sprites = guest::ptr<SpriteArray>(allocate(sizeof(SpriteArray)));
    if (sprites) arrays::construct<XIIISprite>(sprites, port::place("hooligans", 0x40bc30), port::place("hooligans", 0x43d980), compare_key());
    l->sprites.value = guest::to_guest(sprites);
    auto* const composites = guest::ptr<CompositeArray>(allocate(sizeof(CompositeArray)));
    if (composites) construct_composites(composites);
    l->composites.value = guest::to_guest(composites);
    l->frames.value = 0;
    l->shows_frames = false;
    return l;
}
void clear_array(Array* a) { a->reserve(0, arrays::kSize); }
void on_free_things(ThingLayer* l) {
    for (Array* const a : {static_cast<Array*>(l->composites.get()), static_cast<Array*>(l->sprites.get())}) {
        if (!a) continue;
        clear_array(a);
        guest::free(guest::to_guest(a));
    }
}
void add_sprite(ThingLayer* l, XIIISprite* s) {
    arrays::insert_sorted(*l->sprites, s);
    l->append(s);
}
void remove_sprite(ThingLayer* l, XIIISprite* s) { // it stays in the cell until the next picture
    if (!(s->flags & sprite_flag::kInComposite)) return arrays::remove(*l->sprites, s);
    Composite* const c = find_composite(s);       // finds nothing: the sprite of a car is never inside of one
    if (!c) return;
    arrays::remove(c->sprites, s);
    s->flags = s->flags & ~sprite_flag::kInComposite;
}
void add_effect(ThingLayer* l, base::List* effect) {
    for (base::Node* node = effect->first.get(); node; node = node->next.get())
        arrays::insert_sorted(*l->sprites, guest::ptr<XIIISprite>(static_cast<base::DataNode*>(node)->data));
}
void remove_effect(ThingLayer* l, base::List* effect) {
    for (base::Node* node = effect->first.get(); node; node = node->next.get()) {
        auto* const s = guest::ptr<XIIISprite>(static_cast<base::DataNode*>(node)->data);
        if (!(s->flags & sprite_flag::kInComposite)) {
            arrays::remove(*l->sprites, s);
        } else if (Composite* const c = find_composite(node)) { // the original compares with the node of the list
            arrays::remove(c->sprites, s);
            s->flags = s->flags & ~sprite_flag::kInComposite;
        }
    }
}
void add_thing(ThingLayer* l, Thing* t) {
    Appearance* const s = t->sprite.get();
    if (s->list) return;
    if (!t->is_vehicle() || !t->info->ground) {
        l->append(s);
        order(s);
        arrays::insert_sorted(*l->sprites, s);
        return;
    }
    Composite* const c = create_composite();
    c->thing.value = guest::to_guest(t);
    c->flags = c->flags | sprite_flag::kComposite;
    arrays::insert_sorted(c->sprites, s);
    arrays::insert_sorted(*l->composites, c);
    arrays::insert_sorted(*l->sprites, c);
    s->flags = s->flags | sprite_flag::kBase;
    l->append(s);
    order(s);
}
void remove_thing(ThingLayer* l, Thing* t) {
    Appearance* const s = t->sprite.get();
    if (s->list.get() != l) return;
    Composite* const c = find_composite(s);
    if (c && s->flags & sprite_flag::kBase) {
        for (int32_t i = 0; i < c->sprites.count; ++i) if (XIIISprite* const inside = c->sprites[i]; inside != c->thing->sprite.get()) arrays::insert_sorted(*l->sprites, inside);
        arrays::remove(*l->composites, c);
        arrays::remove(*l->sprites, c);
        s->flags = s->flags & ~sprite_flag::kBase;
        l->remove(s);
        order(s);
        return c->delete_this();
    }
    arrays::remove(c ? c->sprites : *l->sprites, s);
    l->remove(s);
    order(s);
}
void order_composites(ThingLayer* l) {
    for (int32_t i = 0; i < l->composites->count; ++i) { // everything out of the composites
        Composite* const c = (*l->composites)[i];
        for (int32_t k = 0; k < c->sprites.count; ++k) {
            XIIISprite* const s = c->sprites[k];
            if (s->flags & sprite_flag::kBase) continue;
            arrays::insert_sorted(*l->sprites, s);
            s->flags = s->flags & ~sprite_flag::kInComposite;
        }
        c->sprites.reserve(0, arrays::kSize);
        measure(c);
    }
    sort(*l->composites);
    for (int32_t i = l->sprites->count - 1; i >= 0; --i) { // and in again
        XIIISprite* const s = (*l->sprites)[i];
        if (s->flags & sprite_flag::kComposite) continue;
        for (int32_t k = 0; k < l->composites->count; ++k) {
            Composite* const c = (*l->composites)[k];
            if (cells_inside(c, s)) {
                arrays::insert_sorted(c->sprites, s);
                s->flags = s->flags | sprite_flag::kInComposite;
                l->sprites->remove(i, 1, arrays::kSize);
                break;
            }
            if (cells_in_front(c, s)) break;
        }
    }
    for (int32_t i = 0; i < l->composites->count; ++i) sort((*l->composites)[i]->sprites);
}
void sort(Array& a) { a.sort(a.data.get(), a.count, arrays::kSize); }
void do_select_frame_things(ThingLayer* l) {
    order_composites(l);
    sort(*l->sprites);
    for (XIIINode *node = l->first.get(), *next; node; node = next) {
        next = node->next.get();
        l->remove(node);
    }
    if (l->shows_frames) show_frames(l);
    const auto append = [l](XIIISprite* s) {
        l->append(s);
        if (s->flags & sprite_flag::kAppearance) order(s);
    };
    for (int32_t i = 0; i < l->sprites->count; ++i) {
        XIIISprite* const s = (*l->sprites)[i];
        if (s->flags & sprite_flag::kAppearance || !(s->flags & sprite_flag::kComposite)) {
            append(s);
            continue;
        }
        const Composite* const c = guest::ptr<Composite>(guest::to_guest(s));
        for (int32_t k = 0; k < c->sprites.count; ++k) append(c->sprites[k]);
    }
}

// ---- rectangles for developers ---------------------------------------------------------------------------
namespace {
void destroy_frames(ThingLayer* l) {
    for (int32_t i = 0; i < l->frames->count; ++i) {
        XIIISprite* const page = (*l->frames)[i];
        page->stop_animation();
        l->remove(page);
        destroy_object(page);
    }
    clear_array(l->frames.get());
}
void add_frame(ThingLayer* l, int32_t left, int32_t top, int32_t width, int32_t height, Color c) {
    auto* const page = guest::ptr<XIIIPage>(allocate(sizeof(XIIIPage)));
    if (page) construct_page(kProgram, page);
    l->append(page);
    const port::Temporary<Color> color;
    *color = c;
    page->create(left, top, width, height, &*color, nullptr, true);
    page->paper->set_alpha_factor(128);
    page->force_animation();
    arrays::insert_sorted(*l->frames, page);
}
} // namespace
Array* construct_frames(Array* a, int32_t wanted, int32_t growth) {
    *a = {};
    a->compare = port::place("hooligans", 0x4369a0);
    a->step = growth > 1 ? growth : arrays::kGrowth;
    a->reserve(wanted, arrays::kSize);
    return a;
}
void switch_frames(ThingLayer* l) {
    if (!l->shows_frames) {
        if (!l->frames) {
            auto* const a = guest::ptr<SpriteArray>(allocate(sizeof(SpriteArray)));
            if (a) {
                construct_frames(a, 0, 0);
                a->compare_key = compare_key();
                a->compare = port::place("hooligans", 0x4369a0);
                a->destroy = keep_element();
            }
            l->frames.value = guest::to_guest(a);
        }
        l->shows_frames = true;
        return;
    }
    destroy_frames(l);
    clear_array(l->frames.get());
    guest::free(l->frames.value);                  // the pointer stays: switching them on again uses memory that is gone
    l->shows_frames = false;
}
void show_frames(ThingLayer* l) {
    if (!l->frames) return;
    destroy_frames(l);
    constexpr Color kWhite{255, 255, 255}, kRed{0, 0, 255}, kGreen{0, 255, 0}, kBlue{255, 0, 0}, kCyan{255, 255, 0};
    const auto add = [l](const XIIISprite* s, Color c) { add_frame(l, s->left - 9, s->top - 4, kCellWidth, kCellHeight, c); };
    for (int32_t i = 0; i < l->sprites->count; ++i) {
        XIIISprite* const s = (*l->sprites)[i];
        if (s->flags & sprite_flag::kAppearance) {
            bool behind = false;
            for (int32_t k = 0; k < l->composites->count && !behind; ++k) behind = cells_in_front((*l->composites)[k], s) != 0;
            add(s, behind ? kCyan : kBlue);
        } else if (s->flags & sprite_flag::kComposite) {
            const Composite* const c = guest::ptr<Composite>(guest::to_guest(s));
            const XIIISprite* const base = c->thing->sprite.get();
            add_frame(l, base->left + c->min_x, base->top + c->min_y, c->max_x - c->min_x, c->max_y - c->min_y, kWhite);
            for (int32_t k = 0; k < c->sprites.count; ++k)
                if (const XIIISprite* const inside = c->sprites[k]; inside->flags & sprite_flag::kAppearance) add(inside, inside->flags & sprite_flag::kBase ? kRed : kGreen);
        }
    }
}
} // namespace hgn::play::layers
