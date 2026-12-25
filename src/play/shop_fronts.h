#pragma once
// HGPubMarkers: a pub shows the sign of the player who owns it. The sign is painted into copies of the tiles in front of the pub, and these
// copies take the places of the tiles on the map.
#include "play/tiles.h"

namespace hgn::play {
#pragma pack(push, 1)
struct ShopFront : XIIINode {                     // one painted pub
    static constexpr int32_t kColumns = 5, kRows = 3, kTiles = kColumns * kRows;
    int32_t x, y;                                 // cell of the pub
    int32_t player, direction;                    // direction: 1 or 7, others have no sign
    uint16_t tiles[kTiles];                       // that were there before
    int32_t first_tile;                           // of the copies in the set
};
static_assert(sizeof(ShopFront) == 0x5a);
struct ShopFronts : XIIIList {
    static constexpr int32_t kPlayers = 8;
    Ptr<XIIIGraphicNode> badges[kPlayers], right[kPlayers], left[kPlayers]; // by player: as he made it, and in the view of the map
};
static_assert(sizeof(ShopFronts) == 0x94);
#pragma pack(pop)

namespace shop_fronts {
inline ShopFronts* all() { return variable<ShopFronts>(0x5451f4).get(); }
ShopFronts* construct(ShopFronts*);
void set_badge(ShopFronts*, int32_t player, XIIIGraphicNode*);
void make_signs(ShopFronts*);
XIIIGraphicNode* make_sign(const XIIIGraphicNode* badge, bool to_right); // null unless the badge has the right size
void add(ShopFronts*, int32_t x, int32_t y, int32_t player, int32_t direction);
void remove(ShopFronts*, int32_t x, int32_t y, int32_t player);
void clear(ShopFronts*);                          // after a mission
void paint(int32_t tile_x, int32_t tile_y, int32_t offset_x, int32_t offset_y, XIIIGraphicNode* sign, ShopFront*);
void blend(XIIIGraphicNode* tile, XIIIGraphicNode* sign, int32_t x, int32_t y); // the part of the sign from this place on
} // namespace shop_fronts
} // namespace hgn::play
