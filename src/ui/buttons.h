#pragma once
// XIIIButton and its small relatives: the check button, the button that jumps to the start or the end of what a scroll bar moves, and
// those that skip a loading picture or refresh a control.
#include "ui/control.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct CheckButton : XIIIButton {                 // XIIICheckButton
    enum Slot : uint32_t { kDoCheck = kXIIIButtonSlots, kDoUncheck, kSetChecked, kOnCheck, kOnUncheck, kCheckButtonSlots };
    struct Pictures { Ptr<Sequence> down, up, hilited, dimmed; };

    Pictures off, on;
    bool checked;
};
static_assert(sizeof(CheckButton) == 0x161);
struct HomeButton : CheckButton { Ptr<XIIIScrollBar> scroll_bar; }; // XIIIHomeButton
static_assert(sizeof(HomeButton) == 0x165);
#pragma pack(pop)

struct ButtonFiles { const char *up, *hilited, *dimmed, *down; }; // names of pictures; null: none
ButtonFiles standard_files(uint32_t first);       // four of the engine's standard pictures

namespace button {
XIIIButton* construct(XIIIButton*);
void do_clear(XIIIButton*);
void do_abort_reference_to(XIIIButton*, XIIIObject*);
template <auto Member> auto* set_part(XIIIButton* b, XIIIObject* value) { return change_reference(b, b->*Member, value); }

// Making it ready. Without a name of a sound it gets those of the engine.
void set_up(XIIIButton*, int32_t left, int32_t top, bool enabled, const char* up, const char* hilited, const char* dimmed, const char* down, const char* click_sound, const char* hilite_sound);
void set_up_empty(XIIIButton*, int32_t left, int32_t top, int32_t width, int32_t height, bool enabled, const char* hilited, const char* dimmed, const char* down, const char* click_sound, const char* hilite_sound);
void begin(XIIIButton*, int32_t* step);           // the step is for the message about an exception
void add_up(XIIIButton*, const char* file);
void add_states(XIIIButton*, const char* hilited, const char* dimmed, const char* down);
void add_sounds(XIIIButton*, const char* click_sound, const char* hilite_sound);
void finish(XIIIButton*, int32_t* step, int32_t left, int32_t top, bool enabled);
Sequence* add_picture(XIIIButton*, const char* file);

void show_state(XIIIButton*, int32_t mouse_x, int32_t mouse_y); // selects the sequence for its state
void show_state_now(XIIIButton*);
void set_pressed(XIIIButton*, bool);
void do_select_frame(XIIIButton*);
void do_force(XIIIButton*);
void do_abort_drop(XIIIButton*);
void do_drop(XIIIButton*, XIIISprite* receiver);
void do_disable(XIIIButton*);
bool do_validate(XIIIButton*);
void before_execute(XIIIButton*);
void after_execute(XIIIButton*);
void do_stop_sound(XIIIButton*, XIIIMediaNode*);
bool do_key_down(XIIIButton*, Input*);
bool do_mouse_click(XIIIButton*, Input*);
bool do_mouse_double_click(XIIIButton*, Input*);
bool do_mouse_down(XIIIButton*, Input*);
bool do_mouse_up(XIIIButton*, Input*);
bool do_mouse_move(XIIIButton*, Input*);
bool do_mouse_leave(XIIIButton*, Input*);
} // namespace button

namespace check_button {
CheckButton* construct(CheckButton*);
void do_clear(CheckButton*);
void set_up(CheckButton*, int32_t left, int32_t top, bool checked, bool enabled, const char* up, const char* checked_up, const char* hilited, const char* checked_hilited, const char* dimmed, const char* checked_dimmed,
    const char* down, const char* checked_down, const char* click_sound, const char* hilite_sound);
bool set_checked(CheckButton*, bool);
void check(CheckButton*);
void uncheck(CheckButton*);
void do_execute(CheckButton*);
} // namespace check_button

namespace home_button {
HomeButton* construct(HomeButton*);
void do_abort_reference_to(HomeButton*, XIIIObject*);
void do_populate(HomeButton*);
void do_check(HomeButton*);                       // to the start
void do_uncheck(HomeButton*);                     // to the end
bool do_mouse_down(HomeButton*, Input*);
} // namespace home_button

namespace loader_button {
XIIIButton* construct(XIIIButton*);
void do_execute(XIIIButton*);
} // namespace loader_button

namespace refresh_button {
XIIIButton* construct(XIIIButton*);
void set_up(XIIIButton*, int32_t left, int32_t top);
void do_execute(XIIIButton*);
} // namespace refresh_button
} // namespace hgn::ui
