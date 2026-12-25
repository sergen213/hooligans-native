#pragma once
// XIIIControl: a sprite that can be enabled, have the focus, be executed, have a caption beside it and a bevel around it.
#include "ui/sprite.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct XIIIDialogBox : XIIIComplexControl {       // not rewritten yet
    static constexpr std::string_view kType = ".?AVXIIIDialogBox@@";
    Ptr<XIIIControl> default_button;              // is executed by the Enter key
};
#pragma pack(pop)

namespace control {
XIIIControl* construct(XIIIControl*);
void do_free(XIIIControl*);
void do_clear(XIIIControl*);
void do_abort_reference_to(XIIIControl*, XIIIObject*);
void dump_fields(XIIIControl*);

// ---- state
void complete(XIIIControl*);                      // after its cell has all parts
void do_complete(XIIIControl*);                   // makes the bevel
void enable(XIIIControl*);
void disable(XIIIControl*);
template <void (*Function)(XIIIControl*)> void for_body(XIIIControl* c) {
    sprite::for_each_part(c, [](XIIISprite* part) { if (auto* const control = object_cast<XIIIControl>(part)) Function(control); });
}
bool is_enabled(XIIIControl*);
void do_prevent(XIIIControl*);
bool enter(XIIIControl*, XIIIControl* previous);
bool leave(XIIIControl*, XIIIControl* next);
void focus(XIIIControl*);                         // takes it from the other controls of the cell
bool can_leave(XIIIControl*, XIIIControl* next);
void set_focusable(XIIIControl*, bool);

// ---- actions
void execute(XIIIControl*);
void after_execute(XIIIControl*);                 // the buttons of a dialog accept or reject it
bool on_validate(XIIIControl*, bool valid);
void pop_up(XIIIControl*);
void do_pop_up(XIIIControl*);
void set_changed(XIIIControl*, bool);
void change(XIIIControl*);
void accept(XIIIControl*);
void reject(XIIIControl*);
XIIIObject* register_object(XIIIControl*, XIIIObject*); // null when it is registered already
XIIIObject* set_popup(XIIIControl*, XIIIObject* item); // only an item that is made for it
XIIINode* set_hot_mouse(XIIIControl*, XIIINode*);
void set_shortcut(XIIIControl*, uint32_t key, uint32_t modifiers);

// ---- drag and drop
bool set_dragging(XIIIControl*, bool);
bool skip_dragging_request(XIIIControl*);         // the mouse was not moved
void set_draggable(XIIIControl*, bool again);
void fix(XIIIControl*);                           // cannot be dragged any more
XIIISprite* find_receiver(XIIIControl*);          // under the control
bool can_receive(XIIIControl*, XIIISprite*);
void do_receive(XIIIControl*, XIIISprite*);
void set_receives(XIIIControl*, bool many);

// ---- label and bevel
XIIISprite* set_label(XIIIControl*, XIIISprite*);
XIIINode* create_label(XIIINode*);
XIIISprite* add_label(XIIIControl*, int32_t left, int32_t top, int32_t width, int32_t lines);
XIIISprite* attach_label_at(XIIIControl*, int32_t left, int32_t top, int32_t width, const char* caption);
XIIISprite* attach_label_of_width(XIIIControl*, int32_t width, const char* caption); // 0: as wide as the caption
XIIISprite* attach_label(XIIIControl*, const char* caption);
addr set_caption(XIIIControl*, const char*);
void show_caption(XIIIControl*);
XIIISprite* set_bevel(XIIIControl*, XIIISprite*);
XIIINode* create_bevel(XIIINode*);
int32_t set_size(XIIIControl*, int32_t);
int32_t set_bevel_width(XIIIControl*, int32_t);
void set_usual_bevel(XIIIControl*);
void set_no_bevel(XIIIControl*);
template <auto Member> void set_member(XIIIControl* c, int32_t value) { c->*Member = value; }

// ---- place of a scroll bar or a label
struct Bounds { int32_t left, top, width, height; };
bool find_place(XIIIControl*, XIIISprite* part, int32_t* left, int32_t* top, int32_t* width, int32_t* height, int32_t* own_left, int32_t* own_top, int32_t* own_width, int32_t* own_height, bool with_body, bool all_sequences);
bool find_place_of(XIIIControl*, XIIISprite* part, int32_t* left, int32_t* top, int32_t* width, int32_t* height, bool with_body, bool all_sequences);
bool calculate_bounds(XIIIControl*, XIIISprite* part, int32_t* left, int32_t* top, int32_t* width, int32_t* height, int32_t own_left, int32_t own_top, int32_t own_width, int32_t own_height);
XIIIObject* place_part(XIIIControl*, XIIISprite* part);
void place_at_side(XIIIControl*, int32_t side, int32_t thickness, bool like_menu, int32_t* left, int32_t* top, int32_t* width, int32_t* height); // of its cell

// ---- input
bool key_down(XIIIControl*, Input*);
bool key_up(XIIIControl*, Input*);
bool do_key_down(XIIIControl*, Input*);
bool do_mouse_click(XIIIControl*, Input*);
bool do_mouse_double_click(XIIIControl*, Input*);
bool do_mouse_down(XIIIControl*, Input*);
bool do_mouse_up(XIIIControl*, Input*);
bool do_mouse_move(XIIIControl*, Input*);
bool do_mouse_leave(XIIIControl*, Input*);
} // namespace control
namespace key {
enum : uint32_t { kTab = 9, kEnter = 13, kEscape = 27, kPageUp = 33, kPageDown, kEnd, kHome, kLeft, kUp, kRight, kDown, kDelete = 46, kMenu = 93 };
inline constexpr uint32_t kShift = 4, kModifiers = 0x6c; // in Input::flags, beside the buttons of the mouse
inline constexpr uint32_t kLeftButton = 1, kRightButton = 2, kAnyButton = 0x13;
} // namespace key
} // namespace hgn::ui
