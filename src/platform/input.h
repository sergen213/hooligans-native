#pragma once
// Who gets the events of mouse and keyboard. The program divides the screen into regions, one above the other. An event goes to the
// handlers of the program once for each region, from the top one down, until a handler returns true.
#include "platform/events.h"
#include "platform/heap.h"

namespace hgn::platform {
struct InputEvent {                               // what a handler gets
    addr owner;                                   // of the region
    uint32_t key;                                 // or button, or character
    uint32_t flags;                               // InputFlag
    int32_t x, y, unused;
};
static_assert(sizeof(InputEvent) == 24);
struct InputHandlers {                            // each is bool (*)(InputEvent*)
    addr key_down, key_up, character, click, double_click, button_down, button_up, mouse_move, mouse_enter, mouse_leave, joystick[3];
};
static_assert(sizeof(InputHandlers) == 0x34);

#pragma pack(push, 1)
struct Region {
    addr unused1;
    Ptr<Region> below, above;
    addr unused2;
    int32_t left, top, width, height;
    addr owner;
    uint32_t button, button_before;               // the last two that were pressed here
    uint32_t pressed_at, pressed_before;          // when
    bool with_mouse;                              // the mouse is here, and the program knows it
    bool knows_mouse;                             // it was told where the mouse is
    bool contains(int32_t x, int32_t y) const { return x >= left && x < left + width && y >= top && y < top + height; }
};
#pragma pack(pop)
static_assert(sizeof(Region) == 0x36);

// Ours, for the enlarged city: what lies at a place of the picture then depends on what the player has pointed at.
inline uint8_t g_mouse_part{};                    // MousePlace::part of the mouse
struct MouseHooks {
    bool (*finds)(const Region&, int32_t x, int32_t y) = nullptr; // whether the mouse is on this region; instead of Region::contains
    void (*follow)(const MousePlace&, int32_t& x, int32_t& y) = nullptr; // where that place is now, when the map was scrolled since the event
};
inline MouseHooks mouse_hooks;

void set_input_handlers(const InputHandlers*);
void set_input_clock(uint32_t (*)());             // milliseconds; decides what a double click is. The clock of the game unless a script sets its own
void start_input();
void stop_input();
bool input_started();
Region* create_region(addr owner, int32_t left, int32_t top, int32_t width, int32_t height); // above all others
void destroy_region(Region*);
void move_region(Region*, int32_t left, int32_t top, int32_t width, int32_t height);
addr compare_region(const Region*, const Region*); // the owner of the first one when they overlap, else 0
Region* last_region();                            // the top one
Region* previous_region(const Region*);           // the one below
void order_region(Region*);                       // puts it above all others
void tell_new_regions();                          // tells new and moved ones where the mouse is
void destroy_regions();

// Joysticks are not supported: controllers work as mouse and keyboard. So there is none, as on a computer without one.
uint32_t supported_joysticks();
bool valid_joystick(uint32_t);
addr create_joystick(uint32_t);
void destroy_joystick(addr);
uint32_t set_joystick_emulation(addr, uint32_t kind);

bool key_pressed(uint32_t key);
// Names some keys by what they do, with flags of the keyboard. False: the key keeps its meaning.
bool map_control_keys(uint32_t key, uint32_t flags, uint32_t* function, uint32_t* rest);

bool send_key(uint32_t key, bool down);           // to the handlers; true: one has used it
void send_character(uint32_t c);
void send_button(uint32_t button, uint32_t flags, bool down, int32_t x, int32_t y);
void send_mouse_move(uint32_t flags, int32_t x, int32_t y);
void check_windows_keys();                        // their release may go to the desktop
} // namespace hgn::platform
