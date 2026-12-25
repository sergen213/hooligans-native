#pragma once
// Commands: one order for some of the people who carry out a task.
#include "logic/orders.h"
#include "opponents/knowledge.h"

namespace hgn::opponents {
struct Bot;
struct Task;
using logic::OrderKind;
using logic::OrderPackage;

#pragma pack(push, 1)
struct Command : Object {                         // HBCommandGroup
    static constexpr addr kTable = 0x50292c;
    Ptr<Bot> bot;
    Ptr<OrderPackage> order;
    Ptr<OrderPackage> order_inside;               // for people who are inside of something: after they have left it
    Ptr<Objects<KnownUnit>> units;
    Ptr<Task> task;
    bool leave_first;

    int32_t x() { return port::virtual_call<int32_t>(this, 27); }
    int32_t y() { return port::virtual_call<int32_t>(this, 28); }

    void construct(addr table, Bot*, Task*);
    void on_free();
    void issue();                                 // gives the order to all units
    void add(KnownUnit*, bool give_order);        // takes the unit away from its other command
    void remove(KnownUnit*);
    void release_all();
    KnownUnit* unit(int32_t i) const { return (*units)[i]; }
    int32_t size() const { return units->size(); }
    int32_t nowhere() const { return -1; }        // x and y of commands without a place
private:
    void select(int32_t unit, bool in_addition);
    void leave_container(KnownUnit*);
};
static_assert(sizeof(Command) == 0x1d);

struct PlaceCommand : Command {
    int32_t place_x, place_y;
    int32_t own_x() const { return place_x; }
    int32_t own_y() const { return place_y; }
};
struct SectorCommand : PlaceCommand { Ptr<KnownSector> sector; };
struct BorderCommand : PlaceCommand { Ptr<SectorBorder> border; };
struct ApproachCommand : PlaceCommand { Ptr<KnownThing> thing; };   // the place stays (0, 0)
struct FleeCommand : PlaceCommand { int32_t to_x, to_y; };          // here as well
struct ThingCommand : Command {
    static constexpr std::string_view kType = ".?AVHBCommandThingGroup@@";
    Ptr<KnownThing> thing;
    int32_t own_x() const { return thing->x(); }
    int32_t own_y() const { return thing->y(); }
};
struct ArrestCommand : ThingCommand { Ptr<KnownThing> prison; };
struct PushCommand : ThingCommand { int32_t direction; };
static_assert(sizeof(SectorCommand) == 0x29 && sizeof(FleeCommand) == 0x2d && sizeof(ArrestCommand) == 0x25);
#pragma pack(pop)

// ---- the kinds of commands ------------------------------------------------------------------------------
SectorCommand* construct_go_to_sector(SectorCommand*, Bot*, Task*, KnownSector*);
PlaceCommand* construct_drive_to_sector(PlaceCommand*, Bot*, Task*, const KnownSector*);
PlaceCommand* construct_go_to(PlaceCommand*, Bot*, Task*, int32_t x, int32_t y);
Command* construct_stop(Command*, Bot*, Task*);
PlaceCommand* construct_run(PlaceCommand*, Bot*, Task*, int32_t x, int32_t y);
PlaceCommand* construct_patrol(PlaceCommand*, Bot*, Task*, int32_t x, int32_t y);
BorderCommand* construct_go_to_border(BorderCommand*, Bot*, Task*, SectorBorder*);
ApproachCommand* construct_approach(ApproachCommand*, Bot*, Task*, KnownThing*);
PlaceCommand* construct_cordon(PlaceCommand*, Bot*, Task*, int32_t x, int32_t y);
FleeCommand* construct_flee(FleeCommand*, Bot*, Task*, int32_t x, int32_t y);
ThingCommand* construct_attack(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_attack_vehicle(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_throw_brick(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_shoot(ThingCommand*, Bot*, Task*, KnownThing*);
ArrestCommand* construct_arrest(ArrestCommand*, Bot*, Task*, KnownThing*, KnownThing* prison);
ThingCommand* construct_destroy(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_bomb(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_throw_molotov(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_loot(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_enter(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_leave(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_burgle(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_enter_vehicle(ThingCommand*, Bot*, Task*, KnownThing*);
ThingCommand* construct_leave_vehicle(ThingCommand*, Bot*, Task*, KnownThing*);
PushCommand* construct_push(PushCommand*, Bot*, Task*, KnownThing*, int32_t direction);
ThingCommand* construct_throw_from_pile(ThingCommand*, Bot*, Task*, KnownThing*);
Command* construct_chant(Command*, Bot*, Task*);
Command* construct_gas(Command*, Bot*, Task*, int32_t x, int32_t y);

// Makes a command for a task and adds it: command<construct_run>(this, x, y)
template <auto Construct> struct CommandOf;
template <class T, class... A, T* (*Construct)(T*, Bot*, Task*, A...)> struct CommandOf<Construct> {
    static T* make(Bot* bot, Task* task, A... args) { return Construct(allocate<T>(), bot, task, args...); }
};
template <class T> T* as_command(Command* c, std::string_view type) { return static_cast<T*>(guest::ptr<Command>(base::part_of_class(c, type))); }
inline ThingCommand* as_thing_command(Command* c) { return as_command<ThingCommand>(c, ThingCommand::kType); }
namespace command_type {
constexpr std::string_view kAttack = ".?AVHBCommandAttackUnitGroup@@", kShoot = ".?AVHBCommandShootThingGroup@@", kFlee = ".?AVHBCommandFleeGroup@@", kBrick = ".?AVHBCommandBrickUnitGroup@@",
    kBurgle = ".?AVHBCommandBurgleGroup@@", kEnter = ".?AVHBCommandEnterBuildingGroup@@", kLoot = ".?AVHBCommandLootBuildingGroup@@", kBomb = ".?AVHBCommandBombObjectGroup@@",
    kMolotov = ".?AVHBCommandGrenadeThingGroup@@", kAttackVehicle = ".?AVHBCommandAttackVehicleGroup@@", kCordon = ".?AVHBCommandCordonGroup@@";
}
} // namespace hgn::opponents
