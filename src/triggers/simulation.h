#pragma once
// What events ask of the simulation. The functions here call the original as long as src/logic does not have them.
#include "logic/parts.h"
#include "logic/plans.h"
#include "logic/world.h"
#include "triggers/objects.h"

namespace hgn::triggers {
using logic::ContainerThing;
using logic::Logic;
using logic::Param;
using logic::Plan;
using logic::Player;
using logic::Thing;
using logic::Unit;
using logic::UnitKind;

constexpr int32_t kNobody = 0, kHuman = 1, kOpponents = 2, kPolice = 3; // players
namespace status {                                                       // more bits of ThingInfo::status
constexpr uint32_t kHasLoot = 0x100, kDoneShopping = 0x200, kCounted = 0x200000, kWrecked = 0x20000000;
}
inline bool has(const Thing* t, uint32_t bits) { return t->info->status & bits; }
inline bool is_alive(const Thing* t) { return has(t, logic::status::kAlive); }
inline int32_t number_of(const Thing* t) { return t->info->number; }
inline int32_t kind_of_action(const Thing* t) { return reinterpret_cast<const int32_t*>(t->info->action.get())[5]; }

#pragma pack(push, 1)
struct Driver : logic::DriverPart {               // steered together with its vehicle
    int32_t number() { return port::virtual_call<int32_t>(this, 3); }
    void set_x(int32_t v) { port::virtual_call<void>(this, 4, v); }
    void set_y(int32_t v) { port::virtual_call<void>(this, 5, v); }
};
struct Car {                                      // HLTCar
    addr table;
    Ptr<Driver> driver;
    ContainerThing thing;
    int32_t number() { return port::virtual_call<int32_t>(this, 3); }
    void set_owner(int32_t player) { port::virtual_call<void>(&thing, 73, player); }
    void leave_road();
};
static_assert(offsetof(Car, thing) == 8);
#pragma pack(pop)

// ---- things by their number; null when there is none or it is something else ----
Unit* find_unit(const Logic*, int32_t number);
ContainerThing* find_container(const Logic*, int32_t number);
ContainerThing* find_building(const Logic*, int32_t number);
ContainerThing* find_pub(const Logic*, int32_t number);
Car* find_car(const Logic*, int32_t number);

int32_t people_in(const ContainerThing*);
Thing* person_in(ContainerThing*, int32_t i);     // null behind the last one
int32_t money_in(const ContainerThing* building);
void offer_in_pub(ContainerThing* pub, UnitKind); // one more man of this kind can be hired
int32_t offered_in_pub(ContainerThing* pub, UnitKind);

// ---- new things ----
Unit* add_unit(Logic*, int32_t kind, int32_t owner, Thing* into); // kind: UnitKind or the number of a picture
Unit* add_leader(Logic*, const char* name, int32_t owner, Thing* into);
Unit* add_unit_at(Logic*, int32_t x, int32_t y, int32_t kind, int32_t owner);
Car* add_car(Logic*, int32_t x, int32_t y, int32_t direction, int32_t picture, const char* name);
void make_thing(Logic*, const char* name, int32_t x, int32_t y, int32_t direction, int32_t owner);
int32_t picture_number(Logic*, const char* name); // a new name is added
logic::TrainConductor* add_conductor(Logic*);
void stop_traffic(Logic*, int32_t direction);

Plan* plan_from_text(const char* text);           // by the first letter: a, e, g, h, l, s, x; none for all others
void give_plans(Unit*, Plan* first);              // copies of a whole chain, instead of what the unit does

// ---- the map ----
void put_on_map(Logic*, Thing*);
void remove_from_map(Logic*, Thing*);
bool list_sector(Logic*, int32_t sector, Numbers& things);          // false and unchanged when there is no such sector
void list_sector_or_none(Logic*, int32_t sector, Numbers& things);  // empty when there is no such sector
int32_t sector_at(Logic*, int32_t x, int32_t y);
int32_t number_at(Logic*, int32_t x, int32_t y);                    // of the thing that covers the cell
void open_border(Logic*, int32_t border, bool passable);

void show_message(Logic*, int32_t number);        // of the pictures of the mission
void announce_result(Logic*, int32_t player, bool won, Numbers* params);
int32_t random_up_to(int32_t most);               // the generator that decides the game
} // namespace hgn::triggers
