#include "play/tiles.h"
#include "base/debug.h"
#include "base/random.h"
#include "ui/control.h"
#include "ui/sequence.h"
#include <cstdlib>

namespace hgn::play {
namespace {
Point tiles_of_pixels(const Point& p) { return {p.x / kTileSize, p.y / kTileSize}; }
XIIIGraphicList* graphics() { return the_mission()->graphics.get(); }
void visit_stains(CleanPatch* p) { if (p->node) p->node->copy_to(p); }
void leave_gore_map(SpaceObject* o) {
    SpaceNode* const map = the_mission()->gore.get();
    if (map->next_object.get() == o) map->next_object = o->next;
    o->unlink();
}
} // namespace

namespace tiles {
Tile* create_tile() {
    auto* const t = guest::ptr<Tile>(allocate(sizeof(Tile)));
    if (!t) return nullptr;
    construct_xiii_object(kProgram, t);
    use_table(t, tables::kTile);
    t->graphic.value = 0;
    return t;
}
TileSet* create_set() {
    auto* const s = guest::ptr<TileSet>(allocate(sizeof(TileSet)));
    if (!s) return nullptr;
    construct_objects(kProgram, s, true);
    use_table(s, tables::kTileSet);
    return s;
}
void load(TileSet* s, int32_t count) {
    struct Name { char text[272]; };
    port::Temporary<Name> name;
    std::strcpy(name->text, "TILE0000");
    XIIIGraphicList* const all = files()->graphics.get();
    s->array.reserve(count, 4);
    for (int32_t i = 0; i < count; ++i) {
        for (int32_t place = 7, rest = i; place > 3; --place, rest /= 10) name->text[place] = char('0' + rest % 10);
        auto* const graphic = static_cast<XIIIGraphicNode*>(all->add_named(name->text));
        call(graphic, XIIIGraphicNode::kSetDefaultSourceKey);
        Tile* const t = create_tile();
        if (t) t->graphic.value = guest::to_guest(graphic);
        if (i < s->array.count) s->items()[i].value = guest::to_guest(t);
    }
}
bool is_water(const MissionFiles* f, int32_t tile_x, int32_t tile_y) {
    constexpr uint32_t kWater = 1 << 17;          // of a cell of the simulation; a tile covers 2 by 4
    const logic::KnowledgeMap& cells = *f->cells;
    const int32_t x = tile_x * 2, y = tile_y * 4;
    if (!cells.contains(x, y)) return false;
    uint32_t all = 0;
    for (int32_t i = 0; i < 8; ++i) all |= cells.cells.get()[(y + i / 2) * cells.width + x + i % 2];
    return all & kWater;
}

// ---- the picture on the screen -------------------------------------------------------------------------
namespace {
void draw_tiles(TileGraphic* g, bool only_water) {
    const TileSet* const set = files()->tiles.get();
    if (!g->map || !set) return;
    uint32_t number = 0;
    for (int32_t row = 0; row < g->rows; ++row)
        for (int32_t column = 0; column < g->columns; ++column) {
            const int32_t x = column * kTileSize, y = row * kTileSize;
            bool is_water = false;
            if (XIIIGraphicNode* const water = g->water_picture.get()) {
                is_water = g->water_tiles.get()[number++ & 0xffff];
                if (is_water) g->picture->copy_part(water, (g->left_tile * kTileSize + x) % water->width, (g->top_tile * kTileSize + y) % water->height, x, y, kTileSize, kTileSize);
            }
            if (only_water && !is_water) continue;
            if (const uint16_t tile = g->map->at(g->left_tile + column, g->top_tile + row)) g->picture->copy(set->graphic(tile), x, y);
        }
}
void find_water(TileGraphic* g) {
    g->has_water = 0;
    int32_t number = 0;
    for (int32_t row = 0; row < g->rows; ++row)
        for (int32_t column = 0; column < g->columns; ++column) {
            const bool here = is_water(files(), g->left_tile + column, g->top_tile + row);
            g->water_tiles.get()[number++] = here;
            g->has_water = g->has_water | here;
        }
}
void draw_again(TileGraphic* g, int32_t x, int32_t y, int32_t columns, int32_t rows) {
    CleanPatch* const p = create_patch(g, x, y, columns, rows, 0, 0);
    if (!p) return;
    visit_stains(p);
    paste(g, p);
}
} // namespace
void draw(TileGraphic* g) { draw_tiles(g, false); }
void draw_water(TileGraphic* g) { draw_tiles(g, true); }
void on_populate(TileGraphic* g) {
    constexpr uint32_t kBestMemory = 2;
    Sequence* const sequence = sprite::add_sequence(g, 24, -1);
    const uint32_t memory = platform::get_graphic_memory();
    platform::set_graphic_memory(kBestMemory);
    g->columns = (g->cell()->width + kTileSize - 1) / kTileSize + 1;
    g->rows = (g->cell()->height + kTileSize - 1) / kTileSize + 1;
    Frame* frame = sequence::add_black(sequence, g->columns * kTileSize, g->rows * kTileSize);
    g->picture.value = frame->data;
    if (!g->picture || !g->picture->data) {
        debug("(INT) Could not create tile graphic of size ({},{}) in optimal memory\n", int32_t(g->columns), int32_t(g->rows));
        destroy_object(frame);
        platform::set_graphic_memory(memory);
        frame = sequence::add_black(sequence, g->columns * kTileSize, g->rows * kTileSize);
    }
    g->picture.value = frame->data;
    draw(g);
    g->select_sequence(sequence);
    call(g, XIIISprite::kSetTransparencyCheck, false);
    call(g, XIIISprite::kSetInput, true);
    call(g, XIIISprite::kSetKeyboardInput, true);
    platform::set_graphic_memory(memory);
    g->water_tiles.value = allocate(uint32_t(g->rows * g->columns));
    auto* const water = guest::ptr<HGWater>(allocate(sizeof(HGWater)));
    g->water.value = guest::to_guest(water ? water::construct(water, 160, 160) : nullptr);
    water::set_color(g->water.get(), files()->water_color, 0);
    water::advance_by(g->water.get(), 100);
}
void on_free(TileGraphic* g) {
    if (g->water_tiles) guest::free(g->water_tiles.value);
    g->water_tiles.value = 0;
    destroy(g->water);
}
void do_select_frame(TileGraphic* g) {
    if (!g->has_water) return;
    if (g->water_is_drawn) {
        water::advance(g->water.get());
    } else {
        g->water_picture.value = guest::to_guest(water::draw(g->water.get()));
        draw_water(g);
    }
    g->water_is_drawn = !g->water_is_drawn;
}
void scroll(TileGraphic* g, int32_t dx, int32_t dy) {
    const int32_t w = std::abs(dx), h = std::abs(dy);
    const auto from = [](int32_t d) { return d < 0 ? 0 : d * kTileSize; };
    const auto to = [](int32_t d) { return d < 0 ? -d * kTileSize : 0; };
    g->picture->copy_part(g->picture.get(), from(dx), from(dy), to(dx), to(dy), (g->columns - w) * kTileSize, (g->rows - h) * kTileSize);
    g->left_tile = g->left_tile + dx;
    g->top_tile = g->top_tile + dy;
    find_water(g);
    // The new columns, the new rows without them, and the corner.
    const int32_t new_x = dx > 0 ? g->columns - w + g->left_tile : int32_t(g->left_tile), old_x = dx < 0 ? w + g->left_tile : int32_t(g->left_tile);
    const int32_t new_y = dy > 0 ? g->rows - h + g->top_tile : int32_t(g->top_tile), old_y = dy < 0 ? g->top_tile + h : int32_t(g->top_tile);
    draw_again(g, new_x, old_y, w, g->rows - h);
    draw_again(g, old_x, new_y, g->columns - w, h);
    draw_again(g, new_x, new_y, w, h);
}
void follow(TileGraphic* g, int32_t, int32_t) {
    const Layer* const layer = tile_layer().get();
    const auto limit = [](int32_t at, int32_t part, int32_t all) { return at + part < all ? std::max(at, 0) : all - part; };
    const int32_t x = limit(layer->offset_x / kTileSize, g->columns, g->map->width), y = limit(layer->offset_y / kTileSize, g->rows, g->map->height);
    if (x != g->left_tile || y != g->top_tile) scroll(g, x - g->left_tile, y - g->top_tile);
    g->left_tile = x;
    g->top_tile = y;
    g->set_location(x * kTileSize, y * kTileSize);
}
void show(TileGraphic* g, int32_t x, int32_t y) {
    g->left_tile = x / kTileSize;
    g->top_tile = y / kTileSize;
    find_water(g);
    draw_again(g, g->left_tile, g->top_tile, g->columns, g->rows);
    g->set_location(g->left_tile * kTileSize, g->top_tile * kTileSize);
}

// ---- patches -------------------------------------------------------------------------------------------
CleanPatch* create_patch(TileGraphic* g, int32_t x, int32_t y, int32_t columns, int32_t rows, int32_t offset_x, int32_t offset_y) {
    const TileSet* const set = files()->tiles.get();
    if (!set) return nullptr;
    if (x < 0) {
        columns += x;
        x = 0;
    }
    if (y < 0) {
        rows += y;
        y = 0;
    }
    if (columns <= 0 || rows <= 0) return nullptr;
    const TileMap& map = *g->map;
    if (columns + x > map.width) columns = map.width - x;
    if (rows + y > map.height) rows = map.height - y;
    if (columns <= 0 || rows <= 0) return nullptr;
    auto* const p = guest::ptr<CleanPatch>(allocate(sizeof(CleanPatch)));
    if (p) patch::construct(p, x, y, columns, rows, offset_x, offset_y);
    if (the_mission()->gore) p->insert_below(the_mission()->gore.get());
    XIIIGraphicNode* const picture = p->picture.get();
    for (int32_t row = 0; row < rows; ++row)
        for (int32_t column = 0; column < columns; ++column) {
            const int32_t to_x = p->margin_x + column * kTileSize, to_y = p->margin_y + row * kTileSize;
            if (XIIIGraphicNode* const water = g->water_picture.get(); water && is_water(files(), x + column, y + row))
                picture->copy_part(water, (x + column) * kTileSize % water->width, (y + row) * kTileSize % water->height, to_x, to_y, kTileSize, kTileSize);
            if (const uint16_t tile = map.at(x + column, y + row)) picture->copy(set->graphic(tile), to_x, to_y);
        }
    return p;
}
void paste(TileGraphic* g, CleanPatch* p) {
    if (p->picture->canvas) p->picture->release_lock();
    port::Temporary<platform::Copy> copy;
    const auto one_axis = [](int32_t at, int32_t size, int32_t* from, int32_t* to, int32_t* length) {
        *length = size * kTileSize;
        *to = at * kTileSize;
        if (*to >= 0) return;
        *from -= *to;
        *length += *to;
        *to = 0;
    };
    copy->from_left = p->margin_x;
    copy->from_top = p->margin_y;
    one_axis(p->left_tile - g->left_tile, p->columns, &copy->from_left, &copy->to_left, &copy->width);
    one_axis(p->top_tile - g->top_tile, p->rows, &copy->from_top, &copy->to_top, &copy->height);
    if (copy->width > 0 && copy->height > 0) {
        const port::Temporary<platform::ColorKeys> no_keys;
        platform::partial_graphic_to_graphic(p->picture->data, g->picture->data, &*copy, &*no_keys, true);
    }
    if (the_mission()->gore) leave_gore_map(p);
    destroy_object(p);
}
void redraw(TileGraphic* g, int32_t x, int32_t y, int32_t columns, int32_t rows) { draw_again(g, x, y, columns, rows); }

// ---- mouse ---------------------------------------------------------------------------------------------
namespace {
bool click(TileGraphic* g, const Input* input, uint32_t way) {
    const XIIICell* const c = g->cell();
    const int32_t x = input->x - c->left, y = input->y - c->top;
    if (x < 0 || x >= c->width || y < 0 || y >= c->height) return false;
    const Layer* const layer = tile_layer().get();
    const uint32_t flags = (input->key & key::kRightButton ? 2 : 1) | (input->flags & 32) | way;
    call(the_mission(), MissionLevel::kClickGround, (layer->offset_x + x + 10) / kCellWidth, (layer->offset_y + y + 5) / kCellHeight, flags);
    return false;
}
} // namespace
bool on_click(TileGraphic* g, Input* input) { return click(g, input, (input->flags & 12) << 1); }
bool on_double_click(TileGraphic* g, Input* input) { return click(g, input, (input->flags & 12) << 1 | 64); }
bool on_mouse_down(TileGraphic* g, Input* input) { return click(g, input, (input->flags & 4) << 1 | 4); }
} // namespace tiles

namespace patch {
CleanPatch* construct(CleanPatch* p, int32_t x, int32_t y, int32_t columns, int32_t rows, int32_t offset_x, int32_t offset_y) {
    space::construct_object(p, tables::kCleanPatch);
    p->left_tile = x;
    p->top_tile = y;
    p->columns = columns;
    p->rows = rows;
    p->margin_x = p->margin_y = kTileSize;
    p->place = {(x - 1) * kTileSize, (y - 1) * kTileSize};
    p->size = {(columns + 2) * kTileSize, (rows + 2) * kTileSize};
    p->offset_x = offset_x;
    p->offset_y = offset_y;
    p->picture.value = guest::to_guest(graphics()->borrow(p->size.x, p->size.y));
    return p;
}
void on_free(CleanPatch* p) {
    if (p->picture->canvas) p->picture->release_lock();
    graphics()->take_back(p->picture.get());
}
void draw_stain(CleanPatch* p, Gore* stain) {
    const int32_t x = stain->place.x - p->place.x, y = stain->place.y - p->place.y;
    XIIIGraphicNode *const from = stain->graphic.get(), *const to = p->picture.get();
    if (!from->alpha) {
        to->copy(from, x, y);
        return;
    }
    const addr to_pixels = to->canvas ? to->canvas : to->create_lock();
    if (!to_pixels) return;
    const addr from_pixels = from->canvas ? from->canvas : from->create_lock();
    if (!from_pixels) return;
    platform::select_pixel_at(from->canvas, 0, 0);
    platform::select_pixel_at(to->canvas, x, y);
    platform::blend_alpha(to_pixels, from_pixels, from->alpha, stain->size.x, stain->size.y);
}
bool take(CleanPatch* p, SpaceObject* o) {
    auto* const stain = object_cast<Gore>(o);
    if (!stain) return false;
    draw_stain(p, stain);
    return true;
}
} // namespace patch

// ---- blood ---------------------------------------------------------------------------------------------
namespace gore {
namespace {
GoreResourceSet* pictures() { return variable<GoreResourceSet>(0x546590).get(); }
XIIIGraphicNode* picture(const Gore* g) { return pictures() ? pictures()->stain(g->sort, g->part) : nullptr; }
template <class T, T* (*Construct)(T*, addr)> T* create_with(addr table) {
    auto* const o = guest::ptr<T>(allocate(sizeof(T)));
    return o ? Construct(o, table) : nullptr;
}
} // namespace
Gore* create() {
    auto* const g = static_cast<Gore*>(guest::ptr<SpaceObject>(allocate(sizeof(Gore))));
    if (!g) return nullptr;
    space::construct_object(g, tables::kGore);
    g->graphic.value = 0;
    g->step = 0;
    g->part = 0;
    g->sort = 0;
    return g;
}
Gore* construct(Gore* g, int32_t step, int32_t x, int32_t y, int16_t sort, float part) {
    space::construct_object(g, tables::kGore);
    g->part = part;
    g->sort = sort;
    g->step = step;
    const XIIIGraphicNode* const p = picture(g);
    g->graphic.value = guest::to_guest(p);
    g->place = {x - p->width / 2, y - p->height / 2};
    g->size = {p->width, p->height};
    return g;
}
bool on_load_from(Gore* g, XIIIObject*) {
    if (!pictures()) return false;
    g->graphic.value = guest::to_guest(picture(g));
    return bool(g->graphic);
}
bool grow(Gore* g, float more) {
    const double sum = double(more) + g->part;
    g->part = float(sum);
    if (sum > 1.0) g->part = 1;
    const XIIIGraphicNode *const old = g->graphic.get(), *const now = pictures()->stain(g->sort, g->part);
    if (now == old) return false;
    g->graphic.value = guest::to_guest(now);
    g->place = {old->width / 2 + g->place.x - now->width / 2, old->height / 2 + g->place.y - now->height / 2};
    g->size = {now->width, now->height};
    return true;
}
bool added(Gore* g, SpaceObject* o) {
    auto* const other = object_cast<Gore>(o);
    if (!other) return false;
    grow(g, other->part);
    g->step = other->step;
    // The new one gets the rectangle that has to be drawn again. The original makes it too small on the left and at the top.
    for (int32_t Point::* const axis : {&Point::x, &Point::y}) {
        const int32_t place = g->place.*axis, end = g->size.*axis + place;
        if (other->place.*axis + other->size.*axis < end) other->size.*axis = end - other->place.*axis;
        if (place < other->place.*axis) {
            other->size.*axis += place - other->place.*axis;
            other->place.*axis = place;
        }
        other->size.*axis = std::max(other->size.*axis, 0);
    }
    return true;
}
SpaceNode* create_node_class() { return create_with<SpaceNode, space::construct_node>(tables::kGoreMapNode); }
SpaceNode* create_node(SpaceNode*, const Point*, const Point*) { return create_node_class(); } // the original forgets the place, so nothing ever lies in such a node
SpaceNode* create_map() { return create_with<SpaceNode, space::construct_node>(tables::kGoreMap); }
void set_size(SpaceNode* map, int32_t width, int32_t height) { map->size = {width, height}; }
void add(MissionLevel* level, int32_t cell_x, int32_t cell_y, int16_t sort, float part) {
    if (!(part > 0)) return;
    base::Random random(kProgram);
    Point at = middle_of_cell(cell_x, cell_y);
    at.x += random.around_middle(-10, 10);
    at.y += random.around_middle(-5, 5);
    if (!level->gore) return;
    auto* const g = static_cast<Gore*>(guest::ptr<SpaceObject>(allocate(sizeof(Gore))));
    if (g) construct(g, the_mission()->step, at.x, at.y, sort, part);
    g->insert_below(level->gore.get());
    const bool is_part_of_another = g->node && g->node->root()->announce(g);
    if (is_part_of_another) {
        if (level->gore->next_object.get() == g) level->gore->next_object = g->next;
        g->unlink();
    }
    const Point place = g->place, size = g->size;
    if (is_part_of_another) destroy_object(g);
    const Point tile = tiles_of_pixels(place), count = tiles_of_pixels({size.x + kTileSize - 1, size.y + kTileSize - 1});
    if (count.x <= 0 || count.y <= 0) return;
    TileGraphic* const ground = tile_layer()->graphic.get();
    CleanPatch* const p = tiles::create_patch(ground, tile.x, tile.y, count.x, count.y, place.x % kTileSize, place.y % kTileSize);
    if (!p) return debug("(INT) Couldn't create cleanpatch ({},{})-[{},{}]\n", tile.x, tile.y, count.x, count.y);
    visit_stains(p);
    tiles::paste(ground, p);
}
bool load_picture(GoreResource* r, XIIIStream* stream) {
    port::Temporary<Ptr<char>> name;
    if (!stream->read_text(&*name)) return false;
    r->graphic.value = guest::to_guest(files()->graphics->add_file(name->get()));
    guest::free(name->value);
    return bool(r->graphic);
}
bool save_picture(GoreResource* r, XIIIStream* stream) {
    if (!r->graphic) return false;
    const port::Temporary<Ptr<char>> name;
    *name = r->graphic->name;
    return port::Original<bool(XIIIStream*, Ptr<char>*)>{"hooligans", 0x455770}(stream, &*name);
}
} // namespace gore
} // namespace hgn::play
