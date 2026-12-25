#pragma once
// XIIIBevel: a frame that makes a control look raised or sunken. It has a sprite for each side.
#include "ui/control.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct Bevel : XIIISprite {
    enum Slot : uint32_t { kSetStyle = kXIIISpriteSlots, kSetSides, kSetFramed, kSetLeftSide, kSetTopSide, kSetRightSide, kSetBottomSide, kCreateSide, kCreateSprite, kCreate, kAttach, kBevelSlots };

    uint32_t style, sides;
    Ptr<XIIIObject> framed;                       // a control or an item
    Ptr<XIIISprite> left_side, top_side, right_side, bottom_side;
};
static_assert(sizeof(Bevel) == 0xd8);
#pragma pack(pop)

namespace bevel {
// The outer half of the frame has its look in the lower four bits of the style, the inner half in the next four.
enum Style : uint32_t { kRaised = 1, kSunken = 2, kFlat = 4, kInvisible = 8, kOuter = 0xf, kInner = 0xf0, kInnerShift = 4, kOnlyWithFocus = 0x8000 };
enum Sides : uint32_t { kLeft = 1, kTop = 2, kRight = 4, kBottom = 8, kAllSides = 15 };

Bevel* construct(Bevel*);
void do_abort_reference_to(Bevel*, XIIIObject*);
void set_up(Bevel*, XIIIObject* framed, uint32_t style, uint32_t sides);
XIIIObject* set_framed(Bevel*, XIIIObject*);
template <auto Member> XIIISprite* set_side(Bevel* b, XIIISprite* side) { return change_reference(b, b->*Member, side); }
bool can_force(Bevel*);
void draw_outer(Bevel*, XIIIGraphicNode*, const Color*, uint32_t side);
void draw_inner(Bevel*, XIIIGraphicNode*, const Color*, uint32_t side);
XIIISprite* create_side(Bevel*, uint32_t side, int32_t left, int32_t top, int32_t width, int32_t height, Ptr<XIIIGraphicNode>* graphic);
bool create_around(Bevel*, int32_t left, int32_t top, int32_t width, int32_t height, int32_t bevel_width);
void attach(Bevel*, XIIISprite* framed);
void do_populate(Bevel*);
} // namespace bevel
} // namespace hgn::ui
