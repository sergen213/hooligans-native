#pragma once
// The simulation as a whole: its things and players, and everybody who wants to know what happens.
#include "logic/player.h"

namespace hgn::logic {
struct MoveStep;
// Tells all listeners (HLEventListener: the display, the opponents, the tutorial). Numbers are numbers of players and things.
namespace notify {
void map(Logic*, GameObject* strategy);               // the map is another one
void created(Logic*, ThingInfo*, const char* name);
void action(Logic*, int32_t thing, const MoveStep*); // the thing begins a move
void entered(Logic*, int32_t thing, int32_t container);
void left(Logic*, int32_t thing, int32_t container);
void sign(Logic*, int32_t player, int32_t thing, int32_t what, int32_t detail); // something to show or to say
void selected(Logic*, int32_t player, int32_t unit, bool on);
void hit(Logic*, int32_t x, int32_t y, float strength, int32_t kind);
void impact(Logic*, int32_t x, int32_t y, float strength, int32_t kind);
void param(Logic*, int32_t player, int32_t which, int32_t value);
void shot(Logic*, int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, int32_t projectile);
void countdown(Logic*, int32_t player, int32_t steps, const char* text);
void data(Logic*, int32_t bytes, const void* content);
void result(Logic*, int32_t player, bool won, const Numbers* params); // of a mission or match
void opponent_objective(Logic*, int32_t first, int32_t second, int32_t third); // for the computer players
void opponent_task(Logic*, int32_t first, const char* text);
} // namespace notify

GameObject* strategy(const Logic*);                   // the cells of the map

// ---- things ---------------------------------------------------------------------------------------------
Thing* thing_at(const Logic*, int32_t x, int32_t y);          // what covers the cell
Thing* thing_with_origin(const Logic*, int32_t x, int32_t y); // the one with the highest number whose own cell this is
uint32_t free_number(const Logic*);               // 0 when there are more than 4095 things
void register_thing(Logic*, Thing*);              // its number is set already
void unregister_thing(Logic*, Thing*);
void destroy_thing(Logic*, ThingInfo*);           // and everything inside
bool move_thing(Logic*, ThingInfo*, int32_t x, int32_t y, int32_t z, uint8_t direction);
bool enter(Logic*, ThingInfo* unit, ThingInfo* container);
bool leave(Logic*, ThingInfo* unit, int32_t x, int32_t y, int32_t z, uint8_t direction); // z = 0: only when the cell is free
void take_from_map(Thing*);                       // it stays a thing without a place
const char* picture_name(const Logic*, int32_t picture);

// ---- players --------------------------------------------------------------------------------------------
Player* add_player(Logic*, int32_t number);
int32_t player_count(const Logic*);
void surrender(Logic*, int32_t player);           // his men run away (match_setup.cpp)
void celebrate(Logic*, int32_t player);           // all units of the player sing without end
void alert_around(Logic*, int32_t thing, uint32_t what, uint32_t how); // units within 10 cells notice the thing
void alert(Logic*, int32_t thing, int32_t unit, uint32_t what, uint32_t how);
void show_sign(Logic*, Thing*, int32_t what, int32_t detail);          // to the owner of the thing
void show_police_sign(Logic*, Thing*);

// ---- beginning and end ----------------------------------------------------------------------------------
void add_listener(Logic*, Node*);
NodeList* move_listeners(Logic*);                 // into a new list, for the simulation that follows
void connect_border(Logic*, int32_t thing, int32_t border); // a baricade or fence that opens and closes a border
void resize_map(Logic*, uint32_t width, uint32_t height);
void create_map(Logic*, int32_t width, int32_t height);
void replace_sectors(Logic*, GameObject* strategy);
void set_checkmark(Logic*, int32_t goal, bool reached);
void announce_countdown(Logic*);                  // the first event with a countdown
void announce_everything(Logic*, NodeList* listeners); // after loading
} // namespace hgn::logic
