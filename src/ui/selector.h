#pragma once
// XIIISelector: draws a rectangle with the mouse, for example around units.
#include "ui/sprite.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct XIIISelector : XIIISprite {
    static constexpr std::string_view kType = ".?AVXIIISelector@@";
    enum Slot : uint32_t { kDoSelect = kXIIISpriteSlots, kCreateFrame, kOnSelect };

    Ptr<XIIICell> frame_cell;                     // as large as the rectangle, with a line at each side
    Ptr<XIIISprite> top_line, bottom_line, left_line, right_line;
    Ptr<XIIIGraphicNode> horizontal, vertical;
    int32_t start_x, start_y, x, y;               // in the cell
    int32_t width, height;                        // of the selector
    bool selecting, can_select;
};
static_assert(sizeof(XIIISelector) == 0xf2);
#pragma pack(pop)

namespace selector {
// The program around the game may draw the rectangle itself. Then the lines stay out of the picture.
struct Outside {
    const XIIISelector* active = nullptr;         // while the player draws a rectangle
    uint32_t number = 0;                          // of the latest one, from 1 on
};
inline Outside* outside = nullptr;

XIIISelector* construct(XIIISelector*);
void do_clear(XIIISelector*);
void do_abort_reference_to(XIIISelector*, XIIIObject*);
void allow(XIIISelector*);
void set_up(XIIISelector*, int32_t left, int32_t top, int32_t width, int32_t height, const Color*);
void create_frame(XIIISelector*, int32_t left, int32_t top, int32_t width, int32_t height, const Color*);
XIIICell* create_cell_behind(XIIISelector*, int32_t left, int32_t top, int32_t width, int32_t height); // hidden, on the screen
XIIISprite* create_line(XIIISelector*, XIIIGraphicNode*);
void do_select_frame(XIIISelector*);
bool do_key_down(XIIISelector*, Input*);          // Escape gives up
bool do_mouse_down(XIIISelector*, Input*);
bool do_mouse_up(XIIISelector*, Input*);
bool do_mouse_leave(XIIISelector*, Input*);
} // namespace selector
} // namespace hgn::ui
