#pragma once
// Parts of the menu that move: the slider of the options, cells whose lines can be scrolled with their bar, and the running text.
#include "screens/menu.h"
#include "screens/plate_button.h"

namespace hgn::screens {
#pragma pack(push, 1)
struct Slider : XIIIPage {                        // HGMenuSlider
    Ptr<XIIICell> cell;
    Ptr<XIIIPage> knob;
    int32_t setting;
    int32_t position;                             // of the knob, in pixels
    int32_t grip;                                 // where the mouse holds it
    bool dragged;
};
static_assert(sizeof(Slider) == 0x16b);

struct ScrollCell : XIIICell {                    // HGScrollCell
    enum Slot : uint32_t { kScrollLines = kXIIICellSlots, kScrollPages };
    int32_t line_height;
    Ptr<ScrollBar> bar;
};
static_assert(sizeof(ScrollCell) == 0x70);
struct ScrollBar : XIIIPage {                     // HGScrollBar
    Ptr<XIIIGraphicNode> panel;                   // that it is on
    Ptr<ChangeButton> up_button, down_button;
    Ptr<ClickPage> track;                         // a click there scrolls a page
    Ptr<XIIIPage> thumb;
    Ptr<ScrollCell> scrolled;
    int32_t length;
    int32_t delay;                                // of the buttons
};
static_assert(sizeof(ScrollBar) == 0x176);

struct Story : ScrollCell { Ptr<XIIIPage> lines, picture; }; // HGScrolltje: a text of the developers. No page shows it
static_assert(sizeof(Story) == 0x78);
#pragma pack(pop)

namespace slider {
Slider* construct(Slider*, XIIICell*, int32_t setting);
void on_populate(Slider*);
void on_prevent(Slider*);
void on_force(Slider*);
bool on_mouse_down(Slider*, Input*);
bool on_mouse_move(Slider*, Input*);
bool on_mouse_up(Slider*, Input*);
void set(Slider*, int32_t percent);
} // namespace slider

namespace scroll_cell {
void set_bar(ScrollCell*, ScrollBar*);
void set_size(ScrollCell*, int32_t width, int32_t lines, int32_t line_height, int32_t less); // less: pixels that are missing at the end
void scroll_lines(ScrollCell*, int32_t);
void scroll_pages(ScrollCell*, int32_t);          // half a page each
void on_prevent(ScrollCell*);
void on_force(ScrollCell*);
} // namespace scroll_cell

namespace menu_scroll_bar {
void on_populate(ScrollBar*);
void on_prevent(ScrollBar*);
void on_force(ScrollBar*);
void show_location(ScrollBar*, float part);       // 0 to 1
void scroll_lines(ScrollBar*, int32_t);
void click(ScrollBar*, int32_t y);                // of the mouse: above or below the thumb
} // namespace menu_scroll_bar

namespace story {
Story* construct(Story*);
void on_populate(Story*);
void on_prevent(Story*);
void on_force(Story*);
void on_select_frame(XIIIPage* lines);            // moves the text up
} // namespace story
} // namespace hgn::screens
