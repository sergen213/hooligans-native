#pragma once
// XIIIScrollBar: scrolls a complex control. Its parts are two buttons for steps, the thumb, which is dragged, and for a vertical bar a
// button in the corner that goes to the start or the end.
#include "ui/buttons.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct ScrollButton : XIIIButton {                // XIIIScrollButton
    enum Slot : uint32_t { kSetScrollBar = kXIIIButtonSlots, kSetAction, kScrollButtonSlots };
    enum Action : int32_t { kThumb, kStepLeft, kStepRight, kStepUp, kStepDown };

    Ptr<XIIIScrollBar> scroll_bar;
    int32_t action;
};
static_assert(sizeof(ScrollButton) == 0x148);
#pragma pack(pop)

namespace scroll_bar {
struct Range { int32_t maximum, step, page_step; };

XIIIScrollBar* construct(XIIIScrollBar*);
void do_abort_reference_to(XIIIScrollBar*, XIIIObject*);
void do_complete(XIIIScrollBar*);
// Puts the parts together, which must have their pictures. The room for the thumb is empty, or shows a picture from a file.
void set_up(XIIIScrollBar*, int32_t left, int32_t top, int32_t size, int32_t maximum, int32_t step, int32_t page_step, bool horizontal, ScrollButton* back, ScrollButton* forward, ScrollButton* thumb, bool enabled,
    const char* file, const char* hilited, const char* dimmed, const char* down, const char* click_sound, const char* hilite_sound);
void set_up_plain(XIIIScrollBar*, int32_t left, int32_t top, int32_t size, int32_t maximum, int32_t step, int32_t page_step, bool horizontal, ScrollButton* back, ScrollButton* forward, ScrollButton* thumb, bool enabled);
void set_up_colored(XIIIScrollBar*, int32_t left, int32_t top, int32_t size, int32_t maximum, int32_t step, int32_t page_step, bool horizontal, const Color*, ScrollButton* back, ScrollButton* forward, ScrollButton* thumb,
    bool enabled);
void set_up_usual(XIIIScrollBar*, int32_t left, int32_t top, int32_t size, int32_t maximum, int32_t step, int32_t page_step, bool horizontal, const Color*); // with the engine's pictures

void do_enable(XIIIScrollBar*);
void do_disable(XIIIScrollBar*);
int32_t set_location(XIIIScrollBar*, int32_t);    // limited to the range
int32_t do_set_location(XIIIScrollBar*, int32_t);
void show_location(XIIIScrollBar*);               // moves the thumb and enables what can be used
int32_t location_of_thumb(XIIIScrollBar*);        // for its place now
void follow_thumb(XIIIScrollBar*);                // while it is dragged
void do_step_back(XIIIScrollBar*);
void do_step_forward(XIIIScrollBar*);
void step_back(XIIIScrollBar*);
void step_forward(XIIIScrollBar*);
void thumb_moved(XIIIScrollBar*);
bool scroll_to_mouse(XIIIScrollBar*, int32_t x, int32_t y); // one page towards the mouse; true when there is more
void do_move(XIIIScrollBar*);
int32_t set_maximum(XIIIScrollBar*, int32_t);
int32_t set_step(XIIIScrollBar*, int32_t);
int32_t set_page_step(XIIIScrollBar*, int32_t);
void set_horizontal(XIIIScrollBar*, bool);
XIIINode* create_button(XIIINode*);
XIIINode* create_home_button(XIIINode*);
bool get_home_place(XIIIScrollBar*, int32_t* left, int32_t* top); // where both bars of a control meet
HomeButton* set_home_button(XIIIScrollBar*, HomeButton*);
bool can_receive(XIIIScrollBar*, XIIISprite*);
bool do_mouse_down(XIIIScrollBar*, Input*);
bool do_mouse_up(XIIIScrollBar*, Input*);
bool do_mouse_leave(XIIIScrollBar*, Input*);
} // namespace scroll_bar

namespace scroll_button {
ScrollButton* construct(ScrollButton*);
void do_abort_reference_to(ScrollButton*, XIIIObject*);
void do_move(ScrollButton*);                      // again and again while it is pressed
void set_scroll_bar(ScrollButton*, XIIIScrollBar*);
int32_t set_action(ScrollButton*, int32_t);
void after_drop(ScrollButton*);
void do_dragging(ScrollButton*, int32_t x, int32_t y);
bool do_mouse_down(ScrollButton*, Input*);
bool do_mouse_up(ScrollButton*, Input*);
bool do_mouse_leave(ScrollButton*, Input*);
} // namespace scroll_button
} // namespace hgn::ui
