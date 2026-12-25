#pragma once
// XIIIEditBox: a page on which the player writes.
#include "ui/control.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct EditBox : XIIIPage {
    static constexpr uint32_t kSize = 0x1000;     // characters, the last one is the end
    enum Slot : uint32_t {
        kSetCursor = kXIIIPageSlots, kDoSynchronize, kSetCursorX, kSetCursorY, kFindCursor, kPutCursorAt, kSetRecording, kGetLastLine, kIsFull, kInsert, kDelete, kDeleteBefore,
        kShowText, kCutText, kDoUpdate, kSetText, kSetPosition, kSetBlinkPeriod, kSetCursorColor, kSetSpaces, kSetTabulators, kSetLinesAllowed, kSetUsesKeys, kSetEditable, kSetMaximumLength,
        kCopyText, kGetText, kGetLong, kGetInteger, kGetDouble, kAssignChars, kAssignText, kAssignUnsigned, kAssignInteger, kAssignDouble, kOnUpdate, kEditBoxSlots
    };

    char text[kSize];
    Point places[kSize];                          // of each character on the paper
    Ptr<XIIIGraphicNode> cursor;                  // its picture
    int32_t cursor_x, cursor_y;
    int32_t position;                             // number of the character behind the cursor
    int32_t blink_period, blink_counter;
    Color cursor_color;
    int32_t end_x, end_y;                         // where the text ends
    int32_t wanted_x;                             // while the cursor goes up and down; -1: none
    int32_t maximum_length;                       // 0: as much as fits
    bool cursor_hidden, cursor_was_hidden;
    bool recording;                               // places are remembered while the text is drawn
    bool spaces, tabulators, lines, redraw_text, uses_keys, editable;
};
static_assert(sizeof(EditBox) == 0x918a);
#pragma pack(pop)

namespace edit_box {
EditBox* construct(EditBox*);
void do_clear(EditBox*);
void do_abort_reference_to(EditBox*, XIIIObject*);
void do_populate(EditBox*);
void set_up(EditBox*, int32_t left, int32_t top, int32_t width, int32_t height, int32_t blink_period, const Color* cursor_color, const Color* paper, XIIIFontNode*, bool proportional);
template <auto Member> void set(EditBox* e, bool on) { e->*Member = on; }
template <auto Member> void set_place(EditBox* e, int32_t value) { e->*Member = value; }
uint32_t set_maximum_length(EditBox*, uint32_t);

// ---- drawing
void do_select_frame(EditBox*);
void do_enter(EditBox*, XIIIControl*);
void do_leave(EditBox*, XIIIControl*);
void show_text(EditBox*);
void cut_text(EditBox*);                          // removes what does not fit on the paper
void update(EditBox*);
void on_position(EditBox*, uint32_t index, int32_t x, int32_t y);
void scroll_horizontal(EditBox*, int32_t);
void scroll_vertical(EditBox*, int32_t);
bool do_scroll_in_view(EditBox*, int32_t* x, int32_t* y); // to the cursor; -1: no change

// ---- cursor
XIIIGraphicNode* set_cursor(EditBox*, XIIIGraphicNode*);
void set_cursor_color(EditBox*, const Color*);
void set_blink_period(EditBox*, int32_t);
uint32_t set_position(EditBox*, uint32_t);
void find_cursor(EditBox*);
void put_cursor_at(EditBox*, int32_t x, int32_t y);

// ---- text
bool get_last_line(EditBox*, int32_t* y);         // that fits; false when the text goes beyond it
bool is_full(EditBox*);
char insert(EditBox*, char);                      // the character, or 0 when it does not fit
bool delete_character(EditBox*);
bool delete_before(EditBox*);
void clear_text(EditBox*);
void synchronize(EditBox*);                       // after the text was changed from outside
void do_synchronize(EditBox*);
const char* set_text(EditBox*, const char*);
const char* assign_chars(EditBox*, const char*);  // null: no text
Text* assign_text(EditBox*, Text* result, char* data, int32_t capacity, int32_t length); // a Text by value, which the bridge cannot take
uint32_t assign_unsigned(EditBox*, uint32_t);
int32_t assign_integer(EditBox*, int32_t);
double assign_double(EditBox*, double value, int32_t digits, int32_t decimals);
char* copy_text(EditBox*, char* to);
Text* get_text(EditBox*, Text* result);
int32_t get_integer(EditBox*);
double get_double(EditBox*);

// ---- input
bool do_key_down(EditBox*, Input*);
bool do_key_press(EditBox*, Input*);
bool do_mouse_click(EditBox*, Input*);
bool do_mouse_double_click(EditBox*, Input*);
bool do_mouse_down(EditBox*, Input*);
} // namespace edit_box
} // namespace hgn::ui
