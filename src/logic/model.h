#pragma once
// The objects of the simulation (Logix.dll) with the memory layout of the original, which still works on them.
//
// Names of members come from the property names in the original's record format where it has one. All of them are packed: the
// original was compiled with an alignment of one byte. The table at the start of each object is the original's virtual table.
#include "base/node.h"
#include "logic/numbers.h"

namespace hgn::logic {
using port::addr;
using port::Ptr;
using GameObject = base::XIIIObject;
using Node = base::XIIINode;
using NodeList = base::XIIIList;
struct Thing;
struct Leader;
struct ContainerThing;
struct Move;
struct Player;
struct Map;

#pragma pack(push, 1)
template <class T> struct Objects : GameObject {      // XIIIObjects: array of pointers. Place 0 is unused in the lists of players and things
    base::Array items;

    int32_t size() const { return items.count; }
    Ptr<T>* begin() const { return reinterpret_cast<Ptr<T>*>(items.data.get()); }
    T* operator[](int32_t i) const { return begin()[i].get(); }
    T* find(int32_t number) const { return number >= 1 && number < size() ? (*this)[number] : nullptr; }
};
static_assert(sizeof(Objects<Thing>) == 0x24 && offsetof(Objects<Thing>, items) == 8);

// ---- records of things ----------------------------------------------------------------------------------
enum class UnitKind : int32_t { None, Rat, Raver, Supporter, Suit, Police, RiotSquad, Biker, Skin, Bulch, Leader, Chick, Hooligan, Innocent1, Innocent2, Innocent3 };
inline constexpr int32_t kUnitKinds = 13;         // with prices and weapons: None to Hooligan

namespace status {                                // bits of ThingInfo::status
inline constexpr uint32_t kAlive = 1, kAnimated = 1u << 2, kExplosive = 1u << 3, kArrested = 1u << 10, kHasCup = 1u << 11, kNeverBored = 1u << 9, kAwake = 1u << 12, kInside = 1u << 13, kNewPlan = 1u << 17, kOutOfPlay = 1u << 21,
    kHasBrick = 1u << 18, kGunDrawn = 1u << 19, kSuitChick = 1u << 26;
}

struct GroundMap : GameObject {                       // cells that a thing covers besides its own, for each of the 8 directions
    Numbers cells[8];                             // pairs of numbers: x, y relative to the thing
    uint32_t reserved_e8;

    int32_t count(int32_t direction) const { return cells[direction].count / 2; }
    bool point(int32_t direction, int32_t i, int32_t& x, int32_t& y) const;
    void add(int32_t direction, int32_t x, int32_t y);
};
static_assert(sizeof(GroundMap) == 0xec);

struct ThingInfo : GameObject {
    uint32_t status;
    int32_t x, y, z;
    uint8_t direction;                            // 0 to 7
    float health, armour;                         // 1 = unhurt; armour is the share of a hit that does not get through
    int32_t number;                               // place in Logic::things
    int32_t owner;                                // player, 0 = nobody
    int32_t picture;                              // place in Logic::names; for a unit also its UnitKind
    int8_t step;                                  // of the current action
    Ptr<GroundMap> ground;
    Ptr<GameObject> action;                           // while loading: its number
    int32_t building_kind;

    bool is_unit() { return port::virtual_call<bool>(this, 27); }
    bool is_building() { return port::virtual_call<bool>(this, 31); }
    void add_wall(int32_t x, int32_t y, bool add);
};
static_assert(sizeof(ThingInfo) == 0x3a && offsetof(ThingInfo, number) == 0x21 && offsetof(ThingInfo, ground) == 0x2e);

enum class Situation : int32_t { None, LeftFoot, RightFoot, InVehicle = 5, InBuilding, InAmusement, Eight }; // where a unit is; walking changes the foot
struct UnitInfo : ThingInfo {
    float consciousness, fear, carefulness, anger, boredom, loyalty, beer, dope, stamina, flirt;
    int32_t weapon, ammo;                         // weapon: grade, 0 = bare hands
    int32_t leader;                               // number of the unit's leader
    Situation situation;
};
static_assert(sizeof(UnitInfo) == 0x72 && offsetof(UnitInfo, weapon) == 0x62 && offsetof(UnitInfo, leader) == 0x6a);

struct LeaderInfo : UnitInfo {
    float leadership;
    Ptr<char> name;
    int32_t group[16];                            // numbers of the men that follow
    uint8_t group_id, group_size, dope_doses;

    void rename(const char*);
};
static_assert(sizeof(LeaderInfo) == 0xbd && offsetof(LeaderInfo, group_id) == 0xba);

struct ContainerInfo : ThingInfo {                // something that people can enter
    Numbers contents;                             // numbers of things
    int32_t most;
    int32_t exit_x, exit_y;                       // relative to the thing

    int32_t content(int32_t i) const { return i >= 0 && i < contents.count ? contents[i] : 0; }
};
static_assert(sizeof(ContainerInfo) == 0x62 && offsetof(ContainerInfo, most) == 0x56);

struct BuildingInfo : ContainerInfo {
    int32_t money, suit_chick;
};
static_assert(sizeof(BuildingInfo) == 0x6a);

struct PubInfo : BuildingInfo {
    uint8_t rats, ravers, hooligans, bikers, skins, bulches; // hard-core men who wait here; 255 = without end
    int32_t supporter_beer;
    Ptr<char> name;

    uint8_t* waiting(UnitKind);                   // nullptr: this kind never waits in a pub
    void rename(const char*);
};
static_assert(sizeof(PubInfo) == 0x78 && offsetof(PubInfo, name) == 0x74);

struct ShackInfo : ContainerInfo {                // store of weapons and dope
    int32_t weapon_grade, weapon_count, guns, molotovs, ammo, dope;
};
static_assert(sizeof(ShackInfo) == 0x7a);

struct VehicleInfo : ContainerInfo {
    int32_t driver;
};
static_assert(sizeof(VehicleInfo) == 0x66);

// ---- things ---------------------------------------------------------------------------------------------
struct Thing : Node {                             // HLThing
    Ptr<ThingInfo> info;

    // Functions of the virtual table.
    int32_t layer() { return port::virtual_call<int32_t>(this, 62); }    // from 5: not on the ground map
    int32_t entrance_x() { return port::virtual_call<int32_t>(this, 60); } // the cell where others go to it
    int32_t entrance_y() { return port::virtual_call<int32_t>(this, 61); }
    int32_t owner() { return port::virtual_call<int32_t>(this, 72); }
    ContainerThing* container() { return port::virtual_call<ContainerThing*>(this, 63); } // what the thing is inside of
    void set_x(int32_t v) { port::virtual_call<void>(this, 65, v); }
    void set_y(int32_t v) { port::virtual_call<void>(this, 66, v); }
    void set_z(int32_t v) { port::virtual_call<void>(this, 67, v); }
    void set_direction(uint8_t v) { port::virtual_call<void>(this, 68, v); }
    void set_picture(int32_t v) { port::virtual_call<void>(this, 69, v); }
    void begin(Move* m) { port::virtual_call<void>(this, 70, m); }
    struct DriverPart* driver() { return port::virtual_call<struct DriverPart*>(this, 83); } // nullptr: cannot drive
    Move* move_at(int32_t n) { return port::virtual_call<Move*>(this, 84, n); }
    void die() { port::virtual_call<void>(this, 71); }
    bool is_police() { return port::virtual_call<bool>(this, 81); }
};
static_assert(sizeof(Thing) == 0x2c);

struct ContainerThing : Thing {                   // HLTContainerThing
    Ptr<NodeList> people;
    Numbers waits;                                // for each of them

    bool admits(Thing* t) { return port::virtual_call<bool>(this, 90, t); }
    void enter(Thing* t) { port::virtual_call<void>(this, 87, t); }
    void leave(Thing* t) { port::virtual_call<void>(this, 88, t); }
    bool is_building() { return port::virtual_call<bool>(this, 92); }
    bool is_store() { return port::virtual_call<bool>(this, 93); }
    bool is_amusing() { return port::virtual_call<bool>(this, 94); }     // pub, shop, bank
    bool is_vehicle() { return port::virtual_call<bool>(this, 95); }
    ContainerInfo& inside() const { return static_cast<ContainerInfo&>(*info); }
};

struct Notice { int32_t thing, what; float strength; }; // something a unit saw or heard
struct Brain {                                    // XIIIBrain
    addr table;
    uint8_t wait;                                 // steps until the unit thinks again
    Numbers in_sight;                             // numbers of things
    Numbers unused;
    float accumulator;
    Ptr<Notice> notices;
    uint8_t notice_count;

    int32_t seen(int32_t i) const { return i < in_sight.count ? in_sight[i] : 0; }
    const Notice* notice(int32_t i) const { return i < notice_count ? notices.get() + i : nullptr; }
    // Functions of the virtual table.
    void set_wait(uint8_t steps) { port::virtual_call<void>(this, 2, uint32_t(steps)); }
    void forget_move() { port::virtual_call<void>(this, 10); }
};
static_assert(sizeof(Brain) == 0x46);
struct Plan : GameObject {                            // PsychicPlanItem: what a unit wants to do. Plans have sub-plans, which come first
    Ptr<Plan> parent, next, child;
    int32_t action;                               // Action, kept as a number because records contain others as well
    int32_t target, detail;                       // number of a thing or x, y
    float motivation;
    bool fast, expandable;

    Plan& current();                              // the deepest first sub-plan
    Plan* copy() { return port::virtual_call<Plan*>(this, 28); }
};
static_assert(sizeof(Plan) == 0x26 && offsetof(Plan, action) == 0x14);

struct Unit : Thing {                             // HLUnit
    Brain brain;
    Ptr<Plan> move;                               // what the unit is doing, a copy of one of its plans
    bool already_there;
    Plan plan;                                    // the root of the unit's plans
    Ptr<ContainerThing> inside;
    float avoid[8], open[8];                      // for each direction; open: 1 = free, 0 = something is in the way
    float frustration;                            // grows while the unit has nothing to do or no way
    int32_t goal_x, goal_y;                       // where it is going, 0 = nowhere

    UnitInfo& unit() const { return static_cast<UnitInfo&>(*info); }
    bool is_combatant() { return port::virtual_call<bool>(this, 80); }   // may be selected and given orders
    void give_up(Plan* p) { port::virtual_call<void>(this, 98, p); }
    void become_prisoner() { port::virtual_call<void>(this, 100); }
    bool rethink() { return port::virtual_call<bool>(this, 131); }       // works out the current plan; false when that is impossible
    bool remember(Plan* p) { return port::virtual_call<bool>(this, 132, p); } // makes it the move when it is not less urgent than the present one
    double strength() { return port::virtual_call<double>(this, 64); }
    double timidity() { return port::virtual_call<double>(this, 92); }    // how fast it becomes afraid
    double thirst() { return port::virtual_call<double>(this, 93); }     // how fast it becomes drunk
    double endurance() { return port::virtual_call<double>(this, 95); }
    // Steps of plans; motivation: how urgent. The result is the number of the move that the unit begins, 32 = none.
    int32_t walk_towards(float motivation, int32_t x, int32_t y, bool fast, int32_t distance) { return port::virtual_call<int32_t>(this, 109, motivation, x, y, uint32_t(fast), distance); }
    int32_t walk_to_thing(float motivation, int32_t thing, bool fast) { return port::virtual_call<int32_t>(this, 110, motivation, thing, uint32_t(fast)); }
    int32_t walk_in(float motivation, int32_t thing, bool fast) { return port::virtual_call<int32_t>(this, 112, motivation, thing, uint32_t(fast)); }
    int32_t walk_out(float motivation, int32_t thing, bool fast) { return port::virtual_call<int32_t>(this, 114, motivation, thing, uint32_t(fast)); }
    int32_t dodge(float motivation, int32_t thing, bool fast) { return port::virtual_call<int32_t>(this, 133, motivation, thing, uint32_t(fast)); }
    int32_t walk_away(float motivation, int32_t thing, bool fast) { return port::virtual_call<int32_t>(this, 134, motivation, thing, uint32_t(fast)); }
    void set_leader(int32_t n) { port::virtual_call<void>(this, 96, n); }
    void set_plan(Plan* p) { port::virtual_call<void>(this, 99, p); }
};
static_assert(offsetof(Unit, brain) == 0x2c && offsetof(Unit, move) == 0x72 && offsetof(Unit, plan) == 0x77);
static_assert(offsetof(Unit, inside) == 0x9d && offsetof(Unit, frustration) == 0xe1 && sizeof(Unit) == 0xed);

struct Supporter : Unit {                         // HLUnitSupporter
    int32_t last_thrower, follow_leader, chick;   // numbers: who threw something near him, whom he follows
};
static_assert(offsetof(Supporter, last_thrower) == 0xed && offsetof(Supporter, follow_leader) == 0xf1);

struct HardCore : Supporter {};                   // HLUnitHardCore: a man of the player
static_assert(sizeof(HardCore) == 0xf9);

struct Leader : HardCore {                        // HLUnitLeader
    LeaderInfo& leader() const { return static_cast<LeaderInfo&>(*info); }
    bool adopt(Unit*);                            // false when the group is full or the unit cannot follow
    void forget(const Unit*);
    bool hand_out_dope(Unit* to);                 // one dose, only to units of the same player
    void add_dope(int32_t doses);
};

// ---- weapons and prices ---------------------------------------------------------------------------------
struct Weapon : GameObject {                          // HLWeapon
    static constexpr int32_t kGun = 3;            // projectile

    float health_damage, consciousness_damage, splash_range;
    int32_t execution_time, impact_time;          // steps
    int32_t attack_range, price;
    bool uses_ammo;
    int32_t splash_kind, projectile;
    Ptr<char> name;

    void rename(const char*);
};
static_assert(sizeof(Weapon) == 0x31 && offsetof(Weapon, name) == 0x2d);

struct WeaponTable {
    static constexpr int32_t kGrades = 4;         // 0 = bare hands
    Ptr<Weapon> kick[kUnitKinds];
    Ptr<Weapon> hit[kUnitKinds][kGrades];
    Ptr<Weapon> bomb, brick, firework, molotov, grenade, unused, gun, safecracker, tear_gas, explosion;

    Weapon* find(int32_t number) const;           // the numbers that records use
    uint32_t number_of(const Weapon*) const;
};
static_assert(sizeof(WeaponTable) == 300 && offsetof(WeaponTable, bomb) == 0x104);

struct PriceList {                                // HLConfig
    struct Unit { int32_t kind; float armour; int32_t reserved, price; };
    struct Building { int32_t kind, value; float factor; };
    addr table;
    Ptr<Unit> units;
    int32_t unit_count;
    Ptr<Building> buildings;
    int32_t building_count;
    int32_t beer;

    int32_t unit_price(int32_t kind) const;
    int32_t building_value(int32_t kind) const;
    double building_factor(int32_t kind) const;
};
static_assert(sizeof(PriceList) == 0x18);

// ---- players --------------------------------------------------------------------------------------------
enum class Param : int32_t {                      // values of a player, most of them shown on the statistics page
    Money = 1, Frags = 2, Deaths = 3, Suicides = 4, BuildingsWrecked = 5, BuildingsLost = 6, MoneySpent = 10, Score = 13, Outcome = 14,
    LeaderPlaces = 15, Leaders = 16, Men = 17, HardCore = 18, Rats = 19, Ravers = 20, Bikers = 21, Bulches = 22, Chicks = 23, Suits = 24,
    Hooligans = 25, ObjectsWrecked = 26, CarsWrecked = 27, Debt = 34, Count = 36
};
namespace outcome { inline constexpr int32_t kLost = 0, kWon = 1, kOpen = 2, kNeutral = 3; } // of Param::Outcome

struct Player : Node {                            // CPlayer
    uint32_t reserved_28;
    Ptr<Numbers> selection;                       // sorted numbers of units
    int32_t number;
    int32_t old_money;                            // records of early versions
    Ptr<Leader> leaders[11];                      // by place, 0 is unused
    Ptr<Numbers> params;

    int32_t param(int32_t which) const;
    void add(int32_t which, int32_t change);
    void set(int32_t which, int32_t value);
    int32_t param(Param p) const { return param(int32_t(p)); }
    void add(Param p, int32_t change) { add(int32_t(p), change); }
    void set(Param p, int32_t value) { set(int32_t(p), value); }
    void pay(int32_t change);                     // money; negative values are also counted as spent
    int32_t money() const;
    int32_t leader_places() const;
    int32_t leader_number(int32_t place) const;   // number of the leader's thing
    void count_unit(bool joins, Unit* unit) { port::virtual_call<void>(this, 58, uint32_t(joins), unit); }
    Unit* selected(int32_t i) const;
    void clear_selection();
    void select(int32_t unit);                    // adds the unit when the player may command it
    void select_only(int32_t unit);
    void deselect(int32_t unit);

private:
    int32_t* values(int32_t at_least);
    void changed(int32_t which);
};
static_assert(sizeof(Player) == 0x68 && offsetof(Player, selection) == 0x2c && offsetof(Player, params) == 0x64);

// ---- the simulation -------------------------------------------------------------------------------------
struct EventItem : GameObject { uint32_t time; Ptr<EventItem> next; }; // LogicPlanItem, see src/triggers
struct Logic : GameObject {                           // CLogic
    static constexpr uint32_t kSoon = 30;         // steps
    Ptr<Objects<Player>> players;
    Ptr<Objects<Thing>> things;
    Ptr<Objects<GameObject>> propagators;             // fire, tear gas, traffic
    Ptr<NodeList> listeners;
    bool running;
    uint32_t time;                                // steps since the start of the mission
    Ptr<EventItem> soon[kSoon];                   // events of the next 30 steps, by time % 30
    Ptr<EventItem> later;                         // the others, sorted by time
    int32_t thing_count;
    base::Array names;                            // of pictures: text, length, room
    bool with_goals;                              // false in network matches
    Numbers checkmarks;                       // state of the goals: 1 open, 2 reached
    Ptr<Thing> cup;
    Ptr<WeaponTable> weapons;
    Ptr<PriceList> prices;
    Ptr<Map> map;

    Player* player(int32_t number) const { return players->find(number); }
    Thing* thing(int32_t number) const { return things->find(number); }
};
static_assert(sizeof(Logic) == 0xe6 && offsetof(Logic, time) == 0x19 && offsetof(Logic, later) == 0x95 && offsetof(Logic, thing_count) == 0x99);
static_assert(offsetof(Logic, names) == 0x9d && offsetof(Logic, checkmarks) == 0xba && offsetof(Logic, cup) == 0xd6 && offsetof(Logic, map) == 0xe2);
#pragma pack(pop)

Logic* world();                                   // nullptr before the first mission
Logic* things_world();                            // the same, set at another moment: the one that things and players work in
void set_world(Logic*);
void use_world(Map*, Logic*);                     // for things_world() and things_map()
enum class MoveTable : uint8_t { Things, Units, Buildings, Cars };
Ptr<Objects<GameObject>>& move_table(MoveTable);      // the moves of all things of a kind, by number
Map* things_map();                                // its map
} // namespace hgn::logic
