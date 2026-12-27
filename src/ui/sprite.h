#pragma once
// XIIISprite: something in a cell that has a place and shows one of its sequences. It can move by itself, be dragged with the mouse, and
// have other sprites as parts of its body, which follow it.
#include "ui/sequence.h"

namespace hgn::ui::sprite {
XIIISprite* construct(XIIISprite*);
void do_free(XIIISprite*);
void do_clear(XIIISprite*);
void do_abort_reference_to(XIIISprite*, XIIIObject*);
void do_attach(XIIISprite*, XIIINode* sequence);  // the first one is selected
void do_detach(XIIISprite*, XIIINode* sequence);
bool send_message(XIIISprite*, int32_t message, XIIINode* receiver);

// ---- files
bool load_sequence(XIIISprite*, XIIIStream*);     // its number
bool save_sequence(XIIISprite*, XIIIStream*);
bool load_frame(XIIISprite*, XIIIStream*);
bool save_frame(XIIISprite*, XIIIStream*);
bool load_body(XIIISprite*, XIIIStream*);
bool save_body(XIIISprite*, XIIIStream*);
bool load_movie(XIIISprite*, XIIIStream*);
bool save_movie(XIIISprite*, XIIIStream*);
bool load_input(XIIISprite*, XIIIStream*);
bool save_input(XIIISprite*, XIIIStream*);

// ---- sequences
Sequence* select_sequence(XIIISprite*, Sequence*);
void rewind(XIIISprite*, bool to_first_sequence);
Frame* select_frame(XIIISprite*, Frame*);           // null: none
void set_counters(XIIISprite*, int32_t sequence, int32_t duration);
void set_default_frames_per_pulse(XIIISprite*, uint32_t);
Sequence* add_sequence(XIIISprite*, int32_t frames_per_pulse, int32_t repeats); // 0 frames per pulse: those of the sprite
XIIIMediaNode* set_movie(XIIISprite*, XIIIMediaNode*);
XIIIMediaNode* open_movie(XIIISprite*, const char* file, const Color* background, bool stretch, bool destroy_old); // as the only sequence
XIIIMediaNode* play_movie(XIIISprite*, const char* file, const Color* background, bool stretch, bool destroy_old);

// ---- place
void set_location(XIIISprite*, int32_t left, int32_t top);
void get_maximum_size(XIIISprite*, int32_t* width, int32_t* height);
void get_maximum_bounds(XIIISprite*, int32_t* left, int32_t* top, int32_t* width, int32_t* height, bool with_body, bool all_sequences);
void set_actual_bounds(XIIISprite*, int32_t left, int32_t top, int32_t width, int32_t height);
int32_t x_on_screen(const XIIISprite*, int32_t x); // of a place in the cell
int32_t y_on_screen(const XIIISprite*, int32_t y);
int32_t x_in_cell(XIIISprite*, int32_t x);        // of a place on the screen
int32_t y_in_cell(XIIISprite*, int32_t y);
void change_cell(XIIISprite*, XIIICell*);         // stays at the same place of the screen
XIIINode* move_before(XIIISprite*, XIIINode* marker);
XIIINode* move_after(XIIISprite*, XIIINode* marker);
void move_to_first(XIIISprite*);
void move_to_last(XIIISprite*);                   // in front of the others

// ---- input
bool can_use_input(XIIISprite*);
bool set_uses_input(XIIISprite*, bool);
void create_region(XIIISprite*);
void destroy_region(XIIISprite*);
bool is_transparent(XIIISprite*, int32_t x, int32_t y); // the pixel of the frame at this place of the cell
bool find_mouse(XIIISprite*, int32_t x, int32_t y); // sets mouse_inside
template <uint32_t Event> bool input_event(XIIISprite* s, Input* input) { // an XIIIEngine::Event; true when it was used
    const bool done = call<bool>(s, XIIISprite::kDoKeyDown + Event, input);
    return call<bool>(s, XIIISprite::kOnKeyDown + Event, input) | done;
}
bool default_input_result(XIIISprite*, Input*);

// ---- drag and drop
void drag(XIIISprite*, int32_t x, int32_t y);     // place of the mouse
void do_drag(XIIISprite*);                        // puts it into a cell of its own over the whole screen
void drop(XIIISprite*);
void do_abort_drop(XIIISprite*);
void do_drop(XIIISprite*, XIIISprite* receiver);
XIIISprite* find_receiver(XIIISprite*);
bool set_dragging(XIIISprite*, bool);

// ---- animation
bool can_select_frame(XIIISprite*);               // at every step of the sequence
void do_prepare_frame(XIIISprite*);
void do_animate_frame(XIIISprite*);
struct Extras {                                   // ours, not in the original
    bool (*hides)(const XIIISprite*) = nullptr;   // this one is not drawn
    void (*drawn)(const XIIISprite*, int32_t left, int32_t top) = nullptr; // the picture has just been drawn at this place of the screen
    Point (*shift)(const XIIISprite*) = nullptr;  // it is drawn so far from its place; the mouse and the game do not see that
};
inline Extras extras;
void do_next_frame(XIIISprite*);
bool can_start(XIIISprite*);
void do_start(XIIISprite*);
void after_start(XIIISprite*);
bool can_stop(XIIISprite*);
void do_stop(XIIISprite*);
template <void (XIIIAnimator::*Function)()> void for_body(XIIISprite* s);

// ---- motion
void move(XIIISprite*);
void moved(XIIISprite*);
void start_motion(XIIISprite*);
void stop_motion(XIIISprite*);
void do_move(XIIISprite*);
void do_moved(XIIISprite*);
void set_motion(XIIISprite*, int32_t x, int32_t y); // for each step
void set_motion_duration(XIIISprite*, int32_t);
void set_motion_delay(XIIISprite*, int32_t);

template <auto Member> void set_flag(XIIISprite* s, bool on) { s->*Member = on; }

// f(XIIISprite*) for each part of the body
template <class F> void for_each_part(XIIISprite* s, F f) {
    for (XIIINode* node = s->body ? s->body->first.get() : nullptr; node; node = node->next.get()) if (node->data) f(guest::ptr<XIIISprite>(node->data));
}
template <void (XIIIAnimator::*Function)()> void for_body(XIIISprite* s) { for_each_part(s, [](XIIISprite* part) { (part->*Function)(); }); }
} // namespace hgn::ui::sprite
