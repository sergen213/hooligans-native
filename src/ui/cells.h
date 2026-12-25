#pragma once
// Cells with more than sprites: XIIIComplexCell keeps room for a menu and for controls at its sides, XIIIDesktop fills the screen,
// XIIIModalCell darkens it behind a dialog, XIIIGauge shows how far something is.
#include "base/cell.h"
#include "ui/calls.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct XIIIItem : XIIIList {                      // entry of a menu, and a list of entries. Not rewritten yet
    static constexpr std::string_view kType = ".?AVXIIIItem@@";
    enum Slot : uint32_t { kShow = 90, kSetPlace = 95 };

    uint8_t unknown1[8];
    Ptr<XIIIPage> control;                        // that shows the entry
    uint8_t unknown2[24];
    bool is_popup, horizontal;
    uint8_t unknown3[13];
    int32_t side;                                 // of the cell: XIIIControl::Side + 1
    uint32_t bevel_style;
};
static_assert(offsetof(XIIIItem, is_popup) == 0x58 && offsetof(XIIIItem, bevel_style) == 0x6b);
void pop_up_at(XIIIItem*, int32_t x, int32_t y);

struct XIIISelector;
struct XIIIComplexCell : XIIICell {
    static constexpr std::string_view kType = ".?AVXIIIComplexCell@@";
    enum Slot : uint32_t { kFindFreeRoom = kXIIICellSlots, kSetMenu, kSetSelector, kXIIIComplexCellSlots };

    Ptr<XIIIItem> menu;                           // at one side
    Ptr<XIIISprite> selector;
    int32_t free_left, free_top, free_width, free_height; // what the menu and controls at the sides leave
};
static_assert(sizeof(XIIIComplexCell) == 0x80);

struct XIIIModalCell : XIIIComplexCell {
    static constexpr std::string_view kType = ".?AVXIIIModalCell@@";
    Ptr<XIIISprite> shade;                        // lies over everything while a dialog is open
};
static_assert(sizeof(XIIIModalCell) == 0x84);

struct XIIIDesktop : XIIIComplexCell {
    static constexpr std::string_view kType = ".?AVXIIIDesktop@@";
    Ptr<XIIISprite> background;                   // the selector, when it is a XIIIBackground
    Ptr<XIIIModalCell> modal_cell;
};
static_assert(sizeof(XIIIDesktop) == 0x88);

struct XIIIViewer : XIIIComplexControl {          // shows a cell of its own. Not rewritten yet
    static constexpr std::string_view kType = ".?AVXIIIViewer@@";
    Ptr<XIIICell> inside;
};

struct Gauge : XIIICell {                         // XIIIGauge
    enum Slot : uint32_t { kShow = kXIIICellSlots, kSetDirection = kShow + 4 };
    enum Direction : int32_t { kToRight, kToLeft, kDown, kUp };

    Ptr<XIIISprite> bar;                          // is moved into the cell
    addr picture;
    // The numbers beside the real ones have at most 15 bits: they are for calculations.
    int32_t minimum, scaled_minimum, maximum, scaled_maximum, value, scaled_value;
    int32_t direction;
};
static_assert(sizeof(Gauge) == 0x8c);
#pragma pack(pop)

namespace complex_cell {
XIIIComplexCell* construct(XIIIComplexCell*);
void do_clear(XIIIComplexCell*);
void do_abort_reference_to(XIIIComplexCell*, XIIIObject*);
void do_attach(XIIIComplexCell*, XIIINode*);
void set_bounds(XIIIComplexCell*, int32_t left, int32_t top, int32_t width, int32_t height);
XIIIItem* set_menu(XIIIComplexCell*, XIIIItem*);  // no popup
XIIISprite* set_selector(XIIIComplexCell*, XIIISprite*);
void find_free_room(XIIIComplexCell*);
} // namespace complex_cell

namespace desktop {
XIIIDesktop* construct(XIIIDesktop*);
void do_abort_reference_to(XIIIDesktop*, XIIIObject*);
XIIISprite* set_selector(XIIIDesktop*, XIIISprite*);
XIIISprite* set_background(XIIIDesktop*, XIIISprite*);
void fill_screen(XIIICell*);                      // do_populate
void do_activate(XIIIDesktop*);
} // namespace desktop

namespace modal_cell {
XIIIModalCell* construct(XIIIModalCell*);
void do_abort_reference_to(XIIIModalCell*, XIIIObject*);
void do_populate(XIIIModalCell*);                 // takes the modal sprites of the desktop
} // namespace modal_cell

namespace gauge {
Gauge* construct(Gauge*);
void set_up(Gauge*, int32_t left, int32_t top, int32_t minimum, int32_t maximum, const char* picture, int32_t direction);
int32_t scale(int32_t value, int32_t from, int32_t to); // limited to the range, and to 15 bits like both ends
int32_t set_minimum(Gauge*, int32_t);
int32_t set_maximum(Gauge*, int32_t);
int32_t set_value(Gauge*, int32_t);
void set_direction(Gauge*, int32_t);
void do_select_frame(Gauge*);
template <Gauge::Direction Direction> void show(Gauge*);
} // namespace gauge
} // namespace hgn::ui
