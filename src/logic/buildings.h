#pragma once
// Buildings: who may go in, what is sold there, and how they break.
#include "logic/parts.h"
#include "logic/player.h"

namespace hgn::logic {
enum class BuildingState : int32_t { Normal, Broken, Wrecked, Repair }; // number of the building's action
namespace building_kind {
inline constexpr int32_t kHome = 1, kShop = 2, kPub = 3, kDopeHouse = 4, kWeaponShop = 5, kSexShop = 6, kHangout = 7, kPublic = 9, kBaricade = 10, kPushable = 11, kBank = 12, kPoliceStation = 13,
    kBricks = 14, kWarehouse = 15;
}
BuildingState state_of(const Building*);

// ---- functions of the virtual tables --------------------------------------------------------------------
void make_info(Building*, int32_t move);
void make_info(Pub*, int32_t move);
void make_info(Warehouse*, int32_t move);
void after_loading(Pub*);
void set_picture(Building*, int32_t picture);     // and what follows from it: armour and money
void set_direction(Building*, uint8_t direction);
void remember_attacker(Building*, float unused, int32_t unit);
bool step(Building*);                             // it breaks down, or is repaired
bool hurt(Building*, float health);               // true: it is broken
bool kick_open(Building*, float strength);        // true: the door is open
int32_t take_money(Building*);                    // all of it
int32_t take_money(Pub*);                         // robbers also get what is sold there
int32_t take_money(DopeHouse*);
int32_t take_money(SexShop*);
int32_t take_money(WeaponShop*);
bool admits(Building*, Thing*);
bool admits(Pub*, Thing*);
bool admits(Bank*, Thing*);
bool admits_customers(Building*, Thing*);         // shops: everybody while nobody holds them
bool can_be_burgled(Building*, Thing*);
void take_in(Building*, Unit*);                   // it belongs to the player who comes first
void take_in(Pub*, Unit*);
void let_out(Building*, Unit*);
void die(Warehouse*);

// ---- other functions ------------------------------------------------------------------------------------
void cover_ground(Building*);                     // the four cells of its door
int32_t take_attacker(Building*);
void blow_up_safe(Building*, Unit* robber);
void hire(Pub*, int32_t kind, Player*);
void give_beer(Pub*, int32_t glasses, Player*);
void sell_dope(DopeHouse*, Leader*, int32_t doses, Player*);
void sell_dope(DopeHouse*, Unit*, Player*);
void sell_pleasure(SexShop*, Unit*, Player*);
void sell_whore(SexShop*, Player*, int32_t clothes);
void hire_suit(SuitHangout*, Player*);
void hand_out_dope(Warehouse*, Leader*, int32_t doses);
void hand_out_dope(Warehouse*, Unit*);
void hand_out_weapon(Warehouse*, Unit*);
void hand_out_ammo(Warehouse*, Unit*);
void sell_weapon(WeaponShop*, Unit*, Player*);    // the next better one
void sell_ammo(WeaponShop*, Unit*, Player*);
void set_tech(WeaponShop*, int32_t);

bool save_tech(WeaponShop*, base::XIIIStream*);
bool load_tech(WeaponShop*, base::XIIIStream*);
void dress(Chick*, int32_t clothes);
} // namespace hgn::logic
