#pragma once
// Units: their brain and parts that are not virtual.
#include "base/text.h"
#include "logic/map.h"
#include "logic/plans.h"

namespace hgn::logic {
inline bool is_riot_squad(Police* p) { return p->is_riot_squad(); }
#pragma pack(push, 1)
struct Move : GameObject {                        // MoveInfo: a kind of movement, shared by all things
    base::Text name;                              // for messages of the developers
    int32_t number;
    int8_t cells;                                 // to go: 0 or 1
    int8_t turn;                                  // eighths of a circle
    uint8_t durations[kUnitKinds];                // steps
    float effort;                                 // share of the stamina; negative: a rest

    int32_t duration(int32_t picture, int32_t direction) { return port::virtual_call<int32_t>(this, 27, picture, direction); } // steps, the lowest byte counts
    bool is_possible(Unit* u, Logic* l) { return port::virtual_call<bool>(this, 30, u, l); }
    int32_t step_x(int32_t direction) { return port::virtual_call<int32_t>(this, 28, direction); }
    int32_t step_y(int32_t direction) { return port::virtual_call<int32_t>(this, 29, direction); }
};
static_assert(offsetof(Move, number) == 0x14 && offsetof(Move, turn) == 0x19 && offsetof(Move, effort) == 0x27);
struct MoveStep { int32_t x, y, direction; Ptr<Move> move; };    // where a move leads to
static_assert(sizeof(MoveStep) == 16);
#pragma pack(pop)
inline int32_t move_number(const GameObject* move) { return static_cast<const Move*>(move)->number; }

// Some records of the original have numbers that nobody set. Its comparisons take "not a number" for less than and equal to everything.
inline bool below(double a, double b) { return !(a >= b); }
inline bool same_number(double a, double b) { return !(a < b || a > b); }

MoveStep* fill_step(MoveStep&, const Thing*, Move*);

// Plans (planning.cpp). expand_...: the smaller plans that the current one needs; false when there is no way.
bool plan_way(Unit*, int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, Plan*, int32_t range); // range 0: to the place itself
bool expand_plan(Unit*);
bool expand_police_plan(Police*);
bool expand_riot_plan(RiotOfficer*);
void take_plan(Unit*, Plan*);                     // instead of what the unit is doing

// ---- movement.cpp ---------------------------------------------------------------------------------------
void nearest_cell(Thing*, int32_t from_x, int32_t from_y, int32_t* x, int32_t* y); // of all cells that the thing covers
int32_t distance_to_thing(int32_t number, int32_t x, int32_t y);
int32_t direction_to_thing(int32_t number, int32_t x, int32_t y, uint8_t direction);
void look_around(Unit*);                          // sets Unit::open
double balance_around(Unit*, int32_t dx, int32_t dy); // strength of friends minus enemies around a neighbouring cell
void rate_directions(const Unit*, float* rates, int32_t to_x, int32_t to_y); // 1 = best
int32_t walk_towards(Unit*, float motivation, int32_t x, int32_t y, bool fast, int32_t near_enough);
int32_t walk_to_thing(Unit*, float motivation, int32_t number, bool fast);
int32_t flee_from(Unit*, float motivation, int32_t number, bool fast);
int32_t walk_in(Unit*, float motivation, int32_t number, bool fast);
int32_t throw_brick_at(Unit*, float motivation, int32_t number, int32_t bricks, bool fast); // bricks: thing where the unit gets one, 0 = none
int32_t walk_out(Unit*, float motivation, int32_t number, bool fast);
int32_t step_aside(Unit*, float motivation, int32_t for_x, int32_t for_y); // makes room for somebody
int32_t walk_away(Unit*, float motivation, int32_t number, bool fast);
int32_t dodge(Unit*, float motivation, int32_t number, bool fast); // to where the most friends and fewest enemies are
int32_t walk_off_the_map(Unit*, int32_t x, int32_t y);
int32_t follow_officer(Unit*, float motivation, int32_t officer, bool fast);
int32_t walk_to_jail(Unit*, float motivation, int32_t jail, bool fast);
int32_t hesitate(Unit*);
int32_t rob(Unit*, int32_t building);

// ---- unit_state.cpp -------------------------------------------------------------------------------------
enum class UnitClass : uint8_t { Plain, Supporter, Hooligan, Rat, Raver, Biker, Bulch, Chick, Suit, Leader, Police, RiotOfficer };
struct Character { float temper, timidity, thirst, craving, endurance; }; // factors for anger, fear, beer, dope and stamina
const Character& character(UnitClass);
Weapon* weapon_in_hand(const Unit*);
Weapon* fist(const Unit*);
Weapon* kick(const Unit*);
double strength(const Unit*);
int32_t attitude(Unit*, int32_t thing);           // 1 friend, -1 enemy, 0 neither
bool step(Unit*);                                 // false: dead
bool hurt(Unit*, float health);                   // true: dead
void daze(Unit*, float consciousness);
void drink(Unit*, int32_t beer);
void breathe_gas(Unit*);
void scare(Unit*, float fear, int32_t sign);      // sign: what the unit says, 0 = nothing
void calm(Unit*);
void sober_up(Unit*);                             // and calms down, gets its breath back; too much dope kills
void feel(Unit*);                                 // how strong friends and enemies around are
void die(Unit*);
void die_for_player(Unit*);                       // and counts as suicide
void become_prisoner(Unit*);
void set_inside(Unit*, ContainerThing*);
void make_info(Unit*, int32_t move);
void release(Unit*);
void after_loading_mission(Unit*);
bool use_ammo(Unit*);                             // false when there is none

// ---- brain.cpp ------------------------------------------------------------------------------------------
Unit* unit_of(Brain*);
void end(Brain*);
uint8_t think(Brain*);                            // each step; the result is how long to wait
void think_at_once(Brain*);
void decide(Brain*);
void answer_notices(Brain*);
void get_bored(Brain*);
void find_other_door(Brain*);                     // when the building is full
int32_t follow_plan(Brain*);
void forget_move(Brain*);
uint8_t begin_move(Brain*, int32_t move);         // returns its duration
void react(Unit*);                                // to enemies and vehicles in sight
void idle(Unit*);
bool remember(Unit*, Plan*);
void give_up_plan(Unit*, Plan*);
void go_first(Unit*, Plan*);                      // before everything else
void cancel_plans(Unit*);

// A unit sees or hears something. what: kind of the event, how: more about it.
void notice(Unit*, int32_t thing, uint32_t what, float strength);
} // namespace hgn::logic
