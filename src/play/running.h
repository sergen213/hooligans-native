#pragma once
// HGGameLevel: the level of a mission with everything that the player uses: the orders of the mouse and the keys, the panels and the music.
#include "logic/orders.h"
#include "play/world.h"

namespace hgn::play {
#pragma pack(push, 1)
struct BoxSelector : SpaceObject {                // HGBSPSelector: gets to know all people inside the rectangle that the player draws
    int32_t mode;                                 // Selecting
    bool is_first;                                // nobody has been selected yet
};
static_assert(sizeof(BoxSelector) == 0x29);
struct RunningMission : MissionLevel {
    static constexpr int32_t kTracks = 100;
    bool music_begins;                            // set together with the first track, never read
    bool waits_for_others, starts_music;
    bool closes_window;                           // set when the counters of the teams were shown, never read
    uint32_t track;                               // of the CD
    int32_t steps_waited;                         // for the orders of the others
    Ptr<Thing> hovered;                           // the one in front
    Ptr<XIIIList> all_hovered;                    // nodes with the things under the mouse
    Ptr<BoxSelector> box;
    bool menu_is_open;                            // clicks are for the menu
    int32_t panels_hovered;
    Ptr<XIIICell> interface_cell;                 // over the whole screen
    Ptr<XIIIFontNode> digits;
    Ptr<XIIIList> unknown_e2;
    bool minimap_was_open, info_was_open, extension_was_open; // before the space key closed them
    int32_t next_track;
    uint32_t tracks[kTracks];
    int32_t has_ended;                            // steps since then; 0: no. A network match goes on for the others
    bool won;
    bool has_lost_connection;
};
static_assert(offsetof(RunningMission, all_hovered) == 0xcd && offsetof(RunningMission, digits) == 0xde && offsetof(RunningMission, has_ended) == 0x27d && sizeof(RunningMission) == 0x283);
#pragma pack(pop)

namespace running {
enum Selecting : int32_t { kOnly, kAdd, kTakeAway };
inline RunningMission* mission() { return static_cast<RunningMission*>(the_mission()); }
inline int32_t (*scaled_scroll)(int32_t) = nullptr; // these are ours, not in the original
inline bool (*own_key)(uint32_t key, bool down) = nullptr; // true: the game does not get the key
inline void (*after_step)(RunningMission*) = nullptr;
inline bool (*click_beside)(RunningMission*, uint32_t flags) = nullptr; // the left button on the ground
inline bool (*pace_key)(uint32_t key, uint32_t flags, bool down) = nullptr; // as own_key, for those of the pause and the speed
inline bool (*stands_still)(RunningMission*) = nullptr; // asked in place of a step. True: a pause, and what goes on in it is done
inline int32_t (*chosen_speed)(int32_t) = nullptr; // gets that of the settings
inline void (*mission_ends)() = nullptr;

RunningMission* construct(RunningMission*);
void on_populate(RunningMission*);
void on_free(RunningMission*);
void on_pause_audio(RunningMission*);
void do_select_frame(RunningMission*);
void on_scrolled(RunningMission*, int32_t x, int32_t y);
void look_at(RunningMission*, int32_t x, int32_t y);
bool click_ground(RunningMission*, int32_t x, int32_t y, uint32_t flags);
bool click_thing(RunningMission*, Thing*, uint32_t flags);
bool hover(RunningMission*, Thing*, bool on);
bool on_key(RunningMission*, uint32_t key, uint32_t flags, bool down);
bool select_rectangle(RunningMission*, int32_t left, int32_t top, int32_t width, int32_t height, uint32_t keys);
void set_money(RunningMission*, int32_t);
void set_points(RunningMission*, int32_t);
void set_lost_connection(RunningMission*, bool);
bool shows_shadows(RunningMission*);              // these are settings in the menu
bool shows_gore(RunningMission*);
double volume(RunningMission*);
int32_t scroll_speed(RunningMission*);
int32_t game_speed(RunningMission*);
void enter_panel(RunningMission*);                // the mouse
void leave_panel(RunningMission*);
void select_unit(RunningMission*, Thing*, int32_t how); // null: nobody
void give_order(RunningMission*, int32_t command, Thing* target, int32_t x, int32_t y, bool later, bool fast, int32_t direction); // x, y: when there is no target
void set_box(BoxSelector*, int32_t left, int32_t top, int32_t width, int32_t height);
bool see(BoxSelector*, SpaceObject*);
bool create_engine();                             // false: the program ends
bool destroy_engine();
} // namespace running
ViewPort* construct_view_port(ViewPort*);
void destruct_view_port(ViewPort*);
} // namespace hgn::play
