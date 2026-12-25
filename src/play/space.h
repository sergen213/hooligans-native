#pragma once
// XIIIBSPNode and its relatives: rectangles sorted into a tree of halves, so that what lies in a part of the map is found quickly. The
// original has the class as a template for any number of axes; the game uses two axes and pixels.
#include "ui/calls.h"

namespace hgn::play {
using namespace hgn::ui;
namespace platform = hgn::ui::platform;
struct SpaceNode;
struct SpaceObject;

#pragma pack(push, 1)
struct SpaceBounds : XIIIObject {                 // XIIIBSPBounds
    static constexpr std::string_view kType = ".?AV?$XIIIBSPBounds@$01H@@";
    enum Slot : uint32_t { kLoadPlace = kXIIIObjectSlots, kSavePlace, kLoadSize, kSaveSize, kDraw, kDrawPart, kGetColor, kSpaceBoundsSlots };
    Point place, size;

    Point end() const { return {place.x + size.x, place.y + size.y}; }
    bool touches(const SpaceBounds& o) const { return !(o.end().x < place.x || end().x < o.place.x || o.end().y < place.y || end().y < o.place.y); }
    bool contains(const SpaceBounds& o) const { return o.place.x >= place.x && o.end().x <= end().x && o.place.y >= place.y && o.end().y <= end().y; }
};
static_assert(sizeof(SpaceBounds) == 0x18);

struct SpaceObject : SpaceBounds {                // XIIIBSPObject
    static constexpr std::string_view kType = ".?AV?$XIIIBSPObject@$01H@@";
    // Each answers whether it did something: kAdded for what is there already when an object is added, kSee when a view or a building
    // looks at what it touches, kTake for a patch that gets what lies inside of it.
    enum Slot : uint32_t { kAdded = kSpaceBoundsSlots, kSee, kTake, kSpaceObjectSlots };
    Ptr<SpaceNode> node;
    Ptr<SpaceObject> next, previous;

    void unlink();                                // out of the list of its node
    void insert_below(SpaceNode* from);           // into the smallest node that contains it; new nodes are made when they are needed
    void insert_from(SpaceNode* old);             // after a move: looks upwards first and destroys nodes that are empty
};
static_assert(sizeof(SpaceObject) == 0x24);

struct SpaceNode : SpaceBounds {
    static constexpr std::string_view kType = ".?AV?$XIIIBSPNode@$01H@@";
    enum Slot : uint32_t { kGetSmallest = kSpaceBoundsSlots, kLoadObjects, kSaveObjects, kLoadLow, kSaveLow, kLoadHigh, kSaveHigh, kCreateNode, kSpaceNodeSlots };
    enum Half : uint8_t { kLow, kHigh };
    Ptr<SpaceObject> first;
    Ptr<SpaceObject> next_object;                 // while the objects are visited, one of them may go away
    Ptr<SpaceNode> parent;
    Ptr<SpaceNode> halves[2];                     // of the longer side

    SpaceNode* root();
    void link(SpaceObject*);
    // Calls a function for each object that touches the bounds, except the bounds themselves. Bits of all answers.
    uint8_t announce(SpaceObject* added);         // kAdded of what is there
    uint8_t show_to(SpaceObject* viewer);         // kSee of the viewer
    uint8_t copy_to(SpaceObject* patch);          // kTake of the patch, only for what lies inside of it
    SpaceNode* create_half(Half);                 // null when this node is small enough
    void destroy_half(Half);

private:
    template <class Wanted, class Function> uint8_t visit(SpaceObject* with, Wanted, Function);
};
static_assert(sizeof(SpaceNode) == 0x2c);
#pragma pack(pop)

namespace space {
SpaceBounds* construct_bounds(SpaceBounds*, Point place, Point size, addr table);
SpaceObject* construct_object(SpaceObject*, addr table);
SpaceNode* construct_node(SpaceNode*, addr table);
void destruct_object(SpaceObject*);               // also leaves its node
SpaceNode* create_node(SpaceNode* parent, const Point* place, const Point* size);
int32_t smallest_node(SpaceNode*);
void do_clear(SpaceNode*);                        // destroys the objects and both halves

bool load_place(SpaceBounds*, XIIIStream*);
bool save_place(SpaceBounds*, XIIIStream*);
bool load_size(SpaceBounds*, XIIIStream*);
bool save_size(SpaceBounds*, XIIIStream*);
bool load_objects(SpaceNode*, XIIIStream*);
bool save_objects(SpaceNode*, XIIIStream*);
bool load_half(SpaceNode*, XIIIStream*, SpaceNode::Half);
bool save_half(SpaceNode*, XIIIStream*, SpaceNode::Half);

// Drawings for developers, on a locked picture. The axes say what is drawn to the right and downwards. False when nothing of it is on the
// picture.
bool draw(SpaceBounds*, XIIIGraphicNode*, float scale, int32_t axis_x, int32_t axis_y);
bool draw_part(SpaceBounds*, XIIIGraphicNode*, const SpaceBounds* part, float scale, int32_t axis_x, int32_t axis_y);
bool draw_node(SpaceNode*, XIIIGraphicNode*, float scale, int32_t axis_x, int32_t axis_y);
bool draw_node_part(SpaceNode*, XIIIGraphicNode*, const SpaceBounds* part, float scale, int32_t axis_x, int32_t axis_y);
void next_line(XIIIGraphicNode*, int32_t x, int32_t y);
template <uint8_t Blue, uint8_t Green, uint8_t Red> Color* color(SpaceBounds*, Color* to) {
    *to = {Blue, Green, Red};
    return to;
}
} // namespace space

// What the x87 processor of the original makes of a number: rounded towards zero, the lower half of 64 bits.
inline int32_t truncate(double v) { return v > -9.2e18 && v < 9.2e18 ? int32_t(int64_t(v)) : 0; }
} // namespace hgn::play
