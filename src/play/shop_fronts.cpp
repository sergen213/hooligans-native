#include "play/shop_fronts.h"
#include "ui/calls.h"

namespace hgn::play::shop_fronts {
namespace {
constexpr auto kC = port::Convention::Cdecl;
constexpr port::Original<void(addr, addr, uint8_t)> blend_pixel{"xiiigame", 0x10010df0, kC};
constexpr port::Original<void(addr)> next_pixel_x{"xiiigame", 0x100108d0, kC};
constexpr int32_t kBadge = 98, kHalf = 78;        // sides of a badge; and of its small copy, half the diagonal of the sign
int32_t tile_of(int32_t cells, int32_t pixels) { return cells * pixels / kTileSize; }
Point corner_of(const ShopFront* f) { return {tile_of(f->direction == 1 ? f->x - 4 : f->x - 3, kCellWidth), tile_of(f->y + 1, kCellHeight)}; } // first tile
bool has_sign(int32_t direction) { return direction == 1 || direction == 7; }
void redraw(Point p) {
    TileGraphic* const g = tile_layer()->graphic.get();
    tiles::paste(g, tiles::create_patch(g, p.x, p.y, ShopFront::kColumns, ShopFront::kRows, 0, 0));
}
void put_back(const ShopFront* f) {
    TileMap* const map = files()->map.get();
    const Point p = corner_of(f);
    for (int32_t i = 0; i < ShopFront::kTiles; ++i) map->at(p.x + i % ShopFront::kColumns, p.y + i / ShopFront::kColumns) = f->tiles[i];
}
XIIIGraphicNode* create_canvas(int32_t w, int32_t h) {
    const port::Temporary<Color> purple;
    *purple = {255, 0, 255};
    return the_mission()->graphics->add_filled(w, h, &*purple, false, 0);
}
} // namespace
ShopFronts* construct(ShopFronts* s) {
    construct_xiii_list(kProgram, s);
    use_table(s, tables::kShopFronts);
    for (int32_t i = 0; i < ShopFronts::kPlayers; ++i) s->badges[i].value = s->right[i].value = s->left[i].value = 0;
    return s;
}
void set_badge(ShopFronts* s, int32_t player, XIIIGraphicNode* badge) { s->badges[player].value = guest::to_guest(badge); }
void make_signs(ShopFronts* s) {
    for (int32_t i = 0; i < ShopFronts::kPlayers; ++i) {
        const XIIIGraphicNode* const badge = s->badges[i].get();
        s->right[i].value = badge ? guest::to_guest(make_sign(badge, true)) : 0;
        s->left[i].value = badge ? guest::to_guest(make_sign(badge, false)) : 0;
    }
}
// The badge stands on one corner and is then pressed to half its height: a square on the ground.
XIIIGraphicNode* make_sign(const XIIIGraphicNode* badge, bool to_right) {
    if (badge->width != kBadge || badge->height != kBadge) return nullptr;
    XIIIGraphicNode *const small = create_canvas(kHalf, kHalf), *const turned = create_canvas(2 * kHalf, 2 * kHalf);
    const port::Temporary<platform::ColorKeys> no_keys;
    platform::stretch_graphic(badge->data, small->data, &no_keys->source);
    if (const addr from = small->create_lock()) {
        if (const addr to = turned->create_lock()) {
            for (int32_t row = 0; row < kHalf; ++row) {
                platform::select_pixel_at(turned->canvas, kHalf - row, row);
                for (int32_t i = 0; i < kHalf; ++i) {
                    if (to_right) platform::select_pixel_at(small->canvas, i, row);
                    else platform::select_pixel_at(small->canvas, kHalf - 1 - row, i);
                    platform::set_pixel_color(to, platform::get_pixel_color(from));
                    platform::next_pixel_line(to, kHalf - row + i + 1);
                }
            }
            const uint32_t purple = platform::get_color(255, 0, 255); // the gaps that turning leaves
            for (int32_t y = 0; y < 2 * kHalf; ++y)
                for (int32_t x = 0; x < 2 * kHalf; ++x) {
                    if (platform::get_pixel_color_at(to, x, y) != purple) continue;
                    const uint32_t before = platform::get_pixel_color_at(to, x - 1, y), after = platform::get_pixel_color_at(to, x + 1, y);
                    if (before != purple && after != purple) platform::set_pixel_color_at(to, x, y, to_right ? after : before);
                }
            turned->release_lock();
        }
        small->release_lock();
    }
    XIIIGraphicNode* const flat = create_canvas(2 * kHalf, kHalf);
    platform::stretch_graphic(turned->data, flat->data, &no_keys->source);
    destroy_object(turned);
    destroy_object(small);
    return flat;
}
void add(ShopFronts* s, int32_t x, int32_t y, int32_t player, int32_t direction) {
    if (!s->badges[player] || !has_sign(direction)) return;
    for (const XIIINode* n = s->first.get(); n; n = n->next.get())
        if (const auto* const f = static_cast<const ShopFront*>(n); f->x == x && f->y == y && f->player == player) return;
    auto* const f = guest::ptr<ShopFront>(allocate(sizeof(ShopFront)));
    construct_xiii_node(kProgram, f);
    use_table(f, tables::kShopFront);
    f->x = x;
    f->y = y;
    f->player = player;
    f->direction = direction;
    const Point tile = corner_of(f), cell{direction == 1 ? x - 4 : x - 3, y + 1};
    XIIIGraphicNode* const sign = (direction == 1 ? s->right : s->left)[player].get();
    paint(tile.x, tile.y, (cell.x - 2 * tile.x) * kCellWidth, (cell.y - 4 * tile.y) * kCellHeight, sign, f);
    redraw(tile);
    s->append(f);
}
void paint(int32_t tile_x, int32_t tile_y, int32_t offset_x, int32_t offset_y, XIIIGraphicNode* sign, ShopFront* f) {
    if (!sign) return;
    TileMap* const map = files()->map.get();
    TileSet* const set = files()->tiles.get();
    const int32_t first = set->array.count;
    set->array.reserve(first + ShopFront::kTiles, 4);
    for (int32_t i = 0; i < ShopFront::kTiles; ++i) {
        const int32_t column = i % ShopFront::kColumns, row = i / ShopFront::kColumns;
        uint16_t& place = map->at(tile_x + column, tile_y + row);
        const uint16_t old = place;
        XIIIGraphicNode* const picture = files()->graphics->add_empty(kTileSize, kTileSize);
        picture->copy(static_cast<Tile*>(set->items()[old].get())->graphic.get(), 0, 0);
        blend(picture, sign, column * kTileSize - offset_x, row * kTileSize - offset_y);
        auto* const tile = guest::ptr<Tile>(allocate(sizeof(Tile)));
        if (tile) {
            construct_xiii_object(kProgram, tile);
            use_table(tile, tables::kTile);
            tile->graphic.value = guest::to_guest(picture);
        }
        if (first + i >= 0 && first + i < set->array.count) set->items()[first + i].value = guest::to_guest(tile);
        place = uint16_t(first + i);
        f->tiles[i] = old;
        f->first_tile = first;
    }
}
void blend(XIIIGraphicNode* tile, XIIIGraphicNode* sign, int32_t x, int32_t y) {
    const addr to = tile->create_lock();
    if (!to) return;
    if (const addr from = sign->create_lock()) {
        constexpr uint8_t kShare = 110;
        const uint32_t purple = platform::get_color(255, 0, 255);
        platform::select_pixel_at(tile->canvas, 0, 0);
        platform::select_pixel_at(sign->canvas, x, y);
        for (int32_t row = 0; row < kTileSize; ++row, ++y) {
            for (int32_t i = x; i < x + kTileSize; ++i) {
                if (i >= 0 && y >= 0 && i < sign->width && y < sign->height && platform::get_pixel_color(from) != purple) blend_pixel(to, from, kShare);
                next_pixel_x(to);
                next_pixel_x(from);
            }
            platform::next_pixel_line(to, 0);
            platform::next_pixel_line(from, x);
        }
    }
    tile->release_lock();                         // the sign stays locked, a fault of the original
}
void remove(ShopFronts* s, int32_t x, int32_t y, int32_t player) {
    if (!s->badges[player]) return;
    for (XIIINode* n = s->first.get(); n; n = n->next.get()) {
        auto* const f = static_cast<ShopFront*>(n);
        if (f->x != x || f->y != y || f->player != player) continue;
        if (!has_sign(f->direction)) return;
        const Point tile = corner_of(f);
        put_back(f);
        TileSet* const set = files()->tiles.get(); // the others move up; the set keeps its size
        const int32_t first = f->first_tile;
        for (int32_t i = first; i < set->array.count - ShopFront::kTiles; ++i) if (i >= 0) set->items()[i] = set->items()[i + ShopFront::kTiles];
        s->remove(f);
        destroy_object(f);
        for (XIIINode* m = s->first.get(); m; m = m->next.get())
            if (auto* const other = static_cast<ShopFront*>(m); first < other->first_tile) other->first_tile = other->first_tile - ShopFront::kTiles;
        const TileMap* const map = files()->map.get();
        for (int32_t i = 0; i < map->width * map->height; ++i)
            if (uint16_t& t = map->tiles.get()[i]; first + ShopFront::kTiles <= t) t = uint16_t(t - ShopFront::kTiles);
        return redraw(tile);
    }
}
void clear(ShopFronts* s) {
    for (XIIINode *n = s->first.get(), *next; n; n = next) {
        next = n->next.get();
        const auto* const f = static_cast<const ShopFront*>(n);
        if (!files()) {
            s->remove(n);
            destroy_object(n);
            continue;
        }
        if (!has_sign(f->direction)) return;
        const Point tile = corner_of(f);
        put_back(f);
        s->remove(n);
        destroy_object(n);
        redraw(tile);
    }
    if (!files()) return;
    for (int32_t i = 0; i < ShopFronts::kPlayers; ++i) if (s->badges[i]) s->right[i].value = s->left[i].value = 0;
}
} // namespace hgn::play::shop_fronts
