#pragma once
// The kinds of tasks. The functions are what each class puts into its virtual table.
#include "opponents/master_mind.h"

namespace hgn::opponents {
#pragma pack(push, 1)
struct PoliceTask : Task {                        // HBTaskPolice: the police learn from what they see while they do it
    static constexpr addr kTable = 0x5035f4;
    void construct() { construct_as(kTable); }
    void notice(KnownUnit*, Event, int32_t who);
};
struct WaitTask : Task {                          // HBTaskWait
    static constexpr addr kTable = 0x5025ec;
    void construct() { construct_as(kTable); }
    bool start();
    bool step();
};
struct TargetTask : Task {                        // for some things
    Ptr<Numbers> targets;

    void construct_with(addr table, const Numbers*);
    void construct_empty(addr table) { construct_as(table); targets = {}; }
    void end(addr table);                         // destructor
    void list_targets(Texts* names, Texts* values);
    int32_t set_and_stop(int32_t place, const char* text);
    int32_t set_and_start(int32_t place, const char* text);
    bool is_everything_destroyed() const;         // of the targets
    void drop_destroyed_targets();                // their commands
    void replace_targets(const char* text);       // and forgets the commands
};
struct SectorTask : Task {                        // in one sector
    int32_t sector;

    void construct_with(addr table, int32_t s) { construct_as(table); sector = s; }
    void list_sector(Texts* names, Texts* values);
    int32_t set_and_start(int32_t place, const char* text);
};

struct MoveTask : SectorTask {                    // HBTaskMove
    static constexpr addr kTable = 0x50237c;
    uint8_t unused[8];

    void construct() { construct_with(kTable, -1); }
    void construct_for(int32_t s) { construct_with(kTable, s); }
    bool start();
    bool step();
    bool is_done();
};
static_assert(sizeof(MoveTask) == 0x40);
struct GuardTask : Task {                         // HBTaskGuard
    static constexpr addr kTable = 0x50148c;
    int32_t place_x, place_y;

    void construct() { construct_at(-1, -1); }
    void construct_at(int32_t x, int32_t y);
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start();
    bool step();
};
static_assert(sizeof(GuardTask) == 0x3c);
struct GuardBorderTask : Task {                   // HBTaskGuardBorder
    static constexpr addr kTable = 0x501204;
    int32_t border, sector;
    uint8_t unused[8];

    void construct() { construct_for(0xff, -1); }
    void construct_for(int32_t border, int32_t sector);
    void list_properties(Texts* names, Texts* values);
    bool start();
    bool step();
    bool is_done();
};
static_assert(sizeof(GuardBorderTask) == 0x44);
struct PatrolTask : SectorTask {                  // HBTaskPatrol
    static constexpr addr kTable = 0x4ff54c;
    int32_t next;                                 // command for the next man who has nothing to do

    void construct() { construct_with(kTable, 0xff); }
    void construct_for(int32_t s) { construct_with(kTable, s); }
    bool start();
    bool step();
    bool is_done();
};
static_assert(sizeof(PatrolTask) == 0x3c);
struct LootTask : SectorTask {                    // HBTaskLoot
    static constexpr addr kTable = 0x501724;
    void construct() { construct_with(kTable, -1); }
    void construct_for(int32_t s) { construct_with(kTable, s); }
    bool start();
    bool step();
    bool is_done() const { return !commands->size(); }
};
static_assert(sizeof(LootTask) == 0x38);
struct CheckTask : Task {                         // HBTaskCheck
    static constexpr addr kTable = 0x500124;
    int32_t target;                               // the place where this unit was

    void construct() { construct_for(-1); }
    void construct_for(int32_t t) { construct_as(kTable); target = t; }
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start();
    bool step();
    bool is_done();
};
static_assert(sizeof(CheckTask) == 0x38);
struct TurretTask : Task {                        // HBTaskTurret
    static constexpr addr kTable = 0x50063c;
    int32_t pile;                                 // of bricks

    void construct() { construct_as(kTable); pile = -1; }
    void list_properties(Texts* names, Texts* values);
    bool start();
    bool step();
};
static_assert(sizeof(TurretTask) == 0x38);
struct ChantTask : Task {                         // HBTaskChant
    static constexpr addr kTable = 0x500a44;
    Ptr<Command> chant;

    void construct() { construct_as(kTable); chant = {}; }
    bool start();
    bool step();
};
static_assert(sizeof(ChantTask) == 0x38);
struct HideTask : Task {                          // HBTaskHide
    static constexpr addr kTable = 0x500c9c;
    Ptr<Numbers> sectors;

    void construct() { construct_as(kTable); sectors = {}; }
    void on_free();
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start();
    bool step();
private:
    void break_in(KnownUnit*);
    void go_on_breaking_in(ThingCommand*, const KnownUnit*);
};
static_assert(sizeof(HideTask) == 0x38);
struct EnterTask : TargetTask {                   // HBTaskEnter
    static constexpr addr kTable = 0x500e04;
    void construct() { construct_empty(kTable); }
    void construct_for(const Numbers* n) { construct_with(kTable, n); }
    void on_delete() { end(kTable); }
    bool start();
    bool step();
    bool is_done();
};
static_assert(sizeof(EnterTask) == 0x38);
struct GasTask : TargetTask {                     // HBTaskGas
    static constexpr addr kTable = 0x4ffebc;
    void construct() { construct_empty(kTable); }
    void construct_for(const Numbers* n) { construct_with(kTable, n); }
    bool start() { return Own::start(this) && targets; }
    bool step();
    bool is_done();
};
static_assert(sizeof(GasTask) == 0x38);
struct DestroyTask : TargetTask {                 // HBTaskDestroy
    static constexpr addr kTable = 0x501b14;
    void construct() { construct_empty(kTable); }
    void construct_for(const Numbers* n) { construct_with(kTable, n); }
    void on_delete() { end(kTable); }
    bool start();
    bool step();
};
static_assert(sizeof(DestroyTask) == 0x38);
struct AttackTask : TargetTask {                  // HBTaskAttack
    static constexpr addr kTable = 0x501da4;
    int32_t wait;                                 // steps until somebody may shoot again

    void construct() { construct_empty(kTable); wait = 0; }
    void construct_against(const Numbers* n) { construct_with(kTable, n); } // the original does not set `wait`
    void on_free() { Own::on_free(this); }        // a fault of the original: the targets are forgotten
    bool start();
    bool step();
    bool is_done();
    void notice(KnownUnit*, Event, int32_t who);
    double threat_of(KnownThing*) const;          // what it is worth to hit it; negative for the own side
private:
    void add_commands(KnownUnit*);
    void add_commands_against_vehicle(KnownVehicle*);
    double value_of(ThingCommand*, const KnownUnit* attacker) const;
    double value_of_molotov(KnownThing* target, const KnownUnit* thrower) const;
};
static_assert(sizeof(AttackTask) == 0x3c);
struct BrickTask : TargetTask {                   // HBTaskBrick
    static constexpr addr kTable = 0x5007ac;
    int32_t pile;

    void construct() { construct_empty(kTable); pile = 0; }
    void construct_for(const Numbers* n, int32_t p) { construct_with(kTable, n); pile = p; }
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start();
    bool step();
    bool is_done();
};
static_assert(sizeof(BrickTask) == 0x3c);
struct ArrestTask : TargetTask {                  // HBTaskArrest
    static constexpr addr kTable = 0x4ff2bc;
    int32_t prison_number;                        // 0: the one of the mission
    Ptr<KnownThing> prison;                       // a police van or building

    void construct() { construct_empty(kTable); prison_number = 0; prison = {}; }
    void construct_for(const Numbers* n, int32_t p) { construct_with(kTable, n); prison_number = p; } // the original does not set `prison`
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start();
    bool step();
    bool is_done();
private:
    bool has_prisoner(const KnownThing*) const;
    double value_of(ThingCommand*, KnownUnit*);
};
static_assert(sizeof(ArrestTask) == 0x40);
struct PushObstacleTask : Task {                  // HBTaskPushObstacle
    static constexpr addr kTable = 0x50106c;
    int32_t obstacle, to_x, to_y;
    int32_t direction;                            // -1: none yet
    Ptr<Command> push;

    void construct();
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start() { return Own::start(this); }
    bool step();
    bool is_done();
private:
    void forget_push();
};
static_assert(sizeof(PushObstacleTask) == 0x48);
struct BeerTask : Task {                          // HBTaskBeer
    static constexpr addr kTable = 0x5003b4;
    int32_t sector;
    float limit;                                  // of drunkenness
    int32_t steps;                                // since the last order; the original does not set it at first
    Ptr<ThingCommand> leave, enter;

    void construct() { construct_for(-1, 0.5f); }
    void construct_for(int32_t sector, float limit);
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start();
    bool step();
    bool stop();
    bool is_done();
private:
    void order_beer();
};
static_assert(sizeof(BeerTask) == 0x48);
struct BombTask : TargetTask {                    // HBTaskBomb
    static constexpr addr kTable = 0x5019ac;
    Ptr<ThingCommand> enter_shop;                 // where the bomber can be hired
    Ptr<Command> approach, flight;                // to the bomber, and away from the place
    int32_t bomber;                               // number; -1: ordered, 0: none
    int32_t flee_steps, wait;

    void construct();
    void on_delete() { end(kTable); }
    bool start();
    bool step();
    void notice(KnownUnit*, Event, int32_t who);
    void find_bomber();
private:
    void flee();
    void bring_bomber();
    void hire_bomber();
    bool take_into_crew(KnownUnit*);              // false: nobody does this task
};
static_assert(sizeof(BombTask) == 0x50);
struct DriveVehicle : Node {                      // HBDriveVehicle: how one vehicle brings some of the people to a sector
    static constexpr addr kTable = 0x502164;
    enum class State : int32_t { New, DriverEnters, PeopleEnter, DriveThere, PeopleLeave, DriveBack, Park, DriverLeaves, FollowOnFoot, Done };
    Ptr<KnownUnit> driver;
    Ptr<Numbers> passengers, waiting;             // waiting: for the next ride
    State state;
    int32_t reserved_38;
    int32_t from, to, parking;                    // sectors
    int32_t patience;                             // steps in which it may still do the present thing

    void construct(KnownVehicle*, int32_t driver_number, int32_t sector);
    int32_t nearest_by_road() const;              // sector beside `to`, or -1
    bool is_busy(KnownVehicle*) const;
    bool next_state();                            // false: finished
    Command* order(Task*);                        // for the present state
    bool is_full() const;
private:
    KnownVehicle* vehicle() const { return master_mind()->vehicle(id); }
    void find_passengers(KnownVehicle*);
    void fill_again();
};
static_assert(sizeof(DriveVehicle) == 0x4c);
struct DriveTask : Task {                         // HBTaskDrive
    static constexpr addr kTable = 0x50200c;
    int32_t sector;
    Ptr<Numbers> vehicles;
    uint8_t unused[12];
    Ptr<NodeList> rides;                          // of DriveVehicle

    void construct();
    void construct_for(int32_t sector, const Numbers* vehicles);
    void on_free();
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start();
    bool step();
    bool stop();
    bool is_done() const { return rides && !rides->count; }
    void notice(KnownUnit*, Event, int32_t who);
private:
    int32_t choose_driver(const KnownVehicle*, Numbers* free, int32_t& place) const;
    void share_out(Numbers* free, int32_t place);
};
static_assert(sizeof(DriveTask) == 0x4c);
#pragma pack(pop)

KnownBuilding* find_suit_shop();                  // where bombers can be hired
uint32_t what_blocks(KnownThing*, int32_t direction, const logic::GroundMap*, const KnowledgeMap*);
} // namespace hgn::opponents
