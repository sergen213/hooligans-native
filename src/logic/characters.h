#pragma once
// What each kind of person does differently from a plain unit. Functions with a motivation are steps of plans: they return the
// number of the move that the unit begins, or kNoMove. expand_...: see units.h.
#include "logic/units.h"

namespace hgn::logic {
inline constexpr uint32_t kInLove = 1u << 20, kOnWatch = 1u << 16; // UnitInfo::status: a chick flirted with him; the shop owner stands outside
inline constexpr int32_t kNobody = 0, kPoliceOwner = 3;            // owners

// ---- supporters.cpp: supporters and the men of the players ----------------------------------------------
void answer_as_supporter(Brain*);
void get_bored_as_supporter(Brain*);
void find_door_as_supporter(Brain*);
bool expand_supporter_plan(Supporter*);
void feel_as_supporter(Supporter*);
void sober_up_as_supporter(Supporter*);
void scare_supporter(Supporter*, float fear, int32_t sign);
void scare_supporter_from(Supporter*, float fear, int32_t x, int32_t y); // and he remembers who is there
void make_supporter_info(Supporter*, int32_t move);
void look_for_fight(Supporter*);
void get_drunk(Supporter*);
void follow_leader(Supporter*);
void follow_chick(Supporter*);
void idle_as_supporter(Supporter*);                // joins friends
int32_t nearest_enemy(Unit*);                     // number of a unit or car, those who are awake first
int32_t nearest_bricks(Unit*);
void fence_sides(const Fence*, int32_t* ax, int32_t* ay, int32_t* bx, int32_t* by);
int32_t attack_as_supporter(Unit*, float motivation, int32_t number, bool fast);
int32_t pick_up_brick_from(Unit*, float motivation, int32_t bricks, bool fast);
int32_t chant_as_supporter(Supporter*, float motivation);
int32_t shop_as_supporter(Unit*, float motivation, int32_t number, bool fast);
int32_t go_berserk(Unit*);

void get_bored_as_hard_core(Brain*);
void find_door_as_hard_core(Brain*);
bool expand_hard_core_plan(HardCore*);
void set_leader(HardCore*, int32_t number);
void set_loyalty_and_armour(Unit*);               // more than any order needs
void make_hard_core_info(HardCore*, int32_t move);
void die_as_hard_core(HardCore*);
void sober_up_as_hard_core(HardCore*);
void idle_as_hard_core(HardCore*);
void take_dope(HardCore*, int32_t doses);
void enjoy_company(HardCore*);
void drink_as_hard_core(HardCore*, int32_t beer);
int32_t loot_building(HardCore*, float motivation, int32_t number);
int32_t fetch_dope(HardCore*, float motivation, int32_t leader, bool fast);
int32_t patrol_to(HardCore*, float motivation, int32_t x, int32_t y, bool fast);
int32_t throw_at_anybody(HardCore*, float motivation, int32_t bricks, bool fast);

// ---- drivers.cpp: bikers and riot squad on the wheel ----------------------------------------------------
int32_t walk_or_drive(Biker*, float motivation, int32_t x, int32_t y, bool fast, int32_t near_enough);
int32_t walk_or_drive(RiotOfficer*, float motivation, int32_t x, int32_t y, bool fast, int32_t near_enough);
int32_t drive_towards(Biker*, float motivation, int32_t x, int32_t y, bool fast, int32_t near_enough);
int32_t drive_towards(RiotOfficer*, float motivation, int32_t x, int32_t y, bool fast, int32_t near_enough);
void rate_drives_of(Biker*, float* rates, int32_t x, int32_t y);          // 7 values: none, ahead, right, left, back, back right, back left
void rate_drives_of(RiotOfficer*, float* rates, int32_t x, int32_t y);
int32_t look_ahead_of(Biker*, int32_t move);      // 0 = blocked, 1 = free, 2 = friends are in the way
int32_t look_ahead_of(RiotOfficer*, int32_t move);
int32_t sound_horn_of(Biker*, int32_t move);
int32_t sound_horn_of(RiotOfficer*, int32_t move);
bool runs_over(Biker*, int32_t number);         // does not stop for this unit
uint8_t begin_drive(Brain*, DriverPart*, int32_t move);
bool expand_enter_plan(Unit*);                    // drivers get out of their vehicle first
bool expand_biker_plan(Biker*);
void give_up_biker_plan(Biker*, Plan*);

// ---- specialists.cpp ------------------------------------------------------------------------------------
int32_t move_baricade(Bulch*, float motivation, int32_t number, int32_t direction, bool fast, bool down);
bool expand_bulch_plan(Bulch*);
int32_t flirt_with(Chick*, float motivation, int32_t number);
bool flirt_once(Chick*);                          // false: she had enough of them
double charm(const Chick*);
bool expand_chick_plan(Chick*);
void find_door_as_chick(Brain*);
int32_t throw_molotov_at(Hooligan*, float motivation, int32_t number, bool fast);
int32_t throw_molotov_to(Hooligan*, float motivation, int32_t x, int32_t y, bool fast);
Weapon* hooligan_weapon(const Hooligan*);
uint8_t begin_move_as_hooligan(Brain*, int32_t move);
bool expand_hooligan_plan(Hooligan*);
int32_t burgle_building(Unit*, float motivation, int32_t number, bool fast);
void answer_as_raver(Brain*);
void set_wait_as_raver(Brain*, uint8_t steps);
bool step_raver(Raver*);
bool expand_raver_plan(Raver*);
int32_t join_rave_at(Raver*, float motivation, int32_t number);
int32_t lay_bomb_at(Suit*, float motivation, int32_t x, int32_t y, bool fast);
int32_t open_safe(Suit*, float motivation, int32_t number);
Weapon* begin_bomb(Suit*);                        // nullptr when he has done his job
Weapon* begin_safe(Suit*);
void give_up_suit_plan(Suit*, Plan*);
void set_suit_plan(Suit*, Plan*);
int32_t flee_as_suit(Suit*, float motivation, int32_t number, bool fast);
bool expand_suit_plan(Suit*);
void make_leader_info(Leader*, int32_t move);
bool expand_leader_plan(Leader*);
int32_t shoot_as_leader(Leader*, float motivation, int32_t number, bool fast);
void after_loading_leader(Leader*);
void answer_as_shop_owner(Brain*);
void give_up_shop_owner_plan(ShopOwner*, Plan*);
int32_t shoot_as_shop_owner(ShopOwner*, float motivation, int32_t number, bool fast);
bool find_shop(ShopOwner*, KnowledgeMap*);
void daze_shop_owner(ShopOwner*, float strength);

// ---- police.cpp -----------------------------------------------------------------------------------------
void answer_as_police(Brain*);
void find_door_as_police(Brain*);
void judge_crowd(Brain*);                         // how dangerous the people in sight are
int32_t arrest_unit(Police*, float motivation, int32_t number, int32_t jail, bool fast);
int32_t lead_prisoner(Police*, float motivation, int32_t x, int32_t y, bool fast);
int32_t attack_as_police(Police*, float motivation, int32_t number, bool fast);
int32_t shoot_as_police(Police*, float motivation, int32_t number, bool fast);
void set_police_plan(Police*, Plan*);
void make_police_info(Police*, int32_t move);
void scare_police(Police*, float fear, int32_t sign);
void anger_police(Police*, float fear);
void idle_as_police(Police*);
int32_t hold_line(RiotOfficer*, float motivation, int32_t x, int32_t y, bool fast);
int32_t throw_gas(RiotOfficer*, float motivation, int32_t x, int32_t y, bool fast);
} // namespace hgn::logic
