#pragma once
// HGWater: a picture of moving water. Two tables with the height of every pixel take turns; each new one is made from the other.
#include "ui/calls.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct HGWater : XIIIObject {
    static constexpr std::string_view kType = ".?AVHGWater@@";
    Ptr<Ptr<int32_t>> heights;                    // two tables
    int32_t old, current;                         // indices of them
    int32_t damping;                              // the height loses one part of so many; 0: nothing
    int32_t drop_size, drop_height;
    uint32_t unknown;
    int32_t red, green, blue;                     // of calm water; a part that is 0 stays 0
    Ptr<XIIIGraphicNode> picture;

    int32_t* heights_of(int32_t which) const { return heights.get()[which].get(); }
};
static_assert(sizeof(HGWater) == 0x34);
#pragma pack(pop)

namespace water {
HGWater* construct(HGWater*, int32_t width, int32_t height);
void set_movement(HGWater*, float loss, int32_t drop_size, int32_t drop_height);
void set_color(HGWater*, uint32_t color, uint32_t unknown);
void advance_by(HGWater*, int32_t steps);
void advance(HGWater*);
XIIIGraphicNode* draw(HGWater*);
void drop(HGWater*, int32_t size, int32_t height); // at a random place
} // namespace water
} // namespace hgn::ui
