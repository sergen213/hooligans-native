#pragma once
// The ground: tiles with water below them, and the blood on it, which is drawn into the picture of the tiles.
#include "play/world.h"
#include "ui/sprite.h"
#include "ui/water.h"

namespace hgn::play {
inline constexpr int32_t kTileSize = 40;
#pragma pack(push, 1)
struct TileGraphic : XIIISprite {                 // HGTileGraphic: a picture of the tiles on the screen; only new parts are drawn when it scrolls
    int32_t left_tile, top_tile;
    int32_t columns, rows;
    Ptr<TileMap> map;
    Ptr<XIIIGraphicNode> picture;
    Ptr<XIIIGraphicNode> water_picture;
    Ptr<uint8_t> water_tiles;                     // for each tile of the picture: water can be seen there
    Ptr<HGWater> water;
    bool water_is_drawn;                          // every second time the water only moves
    uint8_t has_water;
};
static_assert(sizeof(TileGraphic) == 0xe2);
struct CleanPatch : SpaceObject {                 // HGCleanPatch: some tiles that are drawn again, with a margin of one tile
    int32_t left_tile, top_tile, columns, rows;
    int32_t margin_x, margin_y;
    int32_t offset_x, offset_y;
    Ptr<XIIIGraphicNode> picture;
    uint32_t unknown_48;
};
static_assert(sizeof(CleanPatch) == 0x4c);
struct Gore : SpaceObject {                       // HGGore: a stain of blood
    static constexpr std::string_view kType = ".?AVHGGore@@";
    Ptr<XIIIGraphicNode> graphic;
    int32_t step;                                 // of the mission
    float part;                                   // 1: as large as it gets
    int16_t sort;
};
static_assert(sizeof(Gore) == 0x32);
#pragma pack(pop)

namespace tiles {
Tile* create_tile();
TileSet* create_set();
void load(TileSet*, int32_t count);
bool is_water(const MissionFiles*, int32_t tile_x, int32_t tile_y);

void on_populate(TileGraphic*);
void on_free(TileGraphic*);
void do_select_frame(TileGraphic*);
bool on_click(TileGraphic*, Input*);
bool on_double_click(TileGraphic*, Input*);
bool on_mouse_down(TileGraphic*, Input*);
template <bool Down> bool on_key(TileGraphic*, Input* input) { return call<bool>(the_mission(), MissionLevel::kKey, uint32_t(input->key), uint32_t(input->flags), Down); }
void draw(TileGraphic*);
void draw_water(TileGraphic*);
void scroll(TileGraphic*, int32_t columns, int32_t rows);
void follow(TileGraphic*, int32_t x, int32_t y);  // after its layer was scrolled by so much; the original does not use the numbers
void show(TileGraphic*, int32_t x, int32_t y);    // pixels
CleanPatch* create_patch(TileGraphic*, int32_t x, int32_t y, int32_t columns, int32_t rows, int32_t offset_x, int32_t offset_y); // null when it is not on the map
void paste(TileGraphic*, CleanPatch*);            // and destroys it
void redraw(TileGraphic*, int32_t x, int32_t y, int32_t columns, int32_t rows); // with the blood
} // namespace tiles

namespace patch {
CleanPatch* construct(CleanPatch*, int32_t x, int32_t y, int32_t columns, int32_t rows, int32_t offset_x, int32_t offset_y);
void on_free(CleanPatch*);
void draw_stain(CleanPatch*, Gore*);
bool take(CleanPatch*, SpaceObject*);
} // namespace patch

namespace gore {
Gore* create();
Gore* construct(Gore*, int32_t step, int32_t x, int32_t y, int16_t sort, float part);
bool on_load_from(Gore*, XIIIObject*);
bool grow(Gore*, float more);                     // true when it has another picture now
bool added(Gore*, SpaceObject* other);            // a new stain becomes part of this one
SpaceNode* create_node(SpaceNode*, const Point*, const Point*);
SpaceNode* create_node_class();
SpaceNode* create_map();
void set_size(SpaceNode*, int32_t width, int32_t height);
void add(MissionLevel*, int32_t x, int32_t y, int16_t sort, float part);
bool load_picture(GoreResource*, XIIIStream*);
bool save_picture(GoreResource*, XIIIStream*);
} // namespace gore
} // namespace hgn::play
