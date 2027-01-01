#pragma once
// Special things, the map and what spreads over it. Only the members that are known; `model.h` has the main objects.
#include "base/list.h"
#include "logic/model.h"

namespace hgn::logic {
#pragma pack(push, 1)
struct Vertex : GameObject { int32_t x, y; };         // HLVertex
struct Sector;
struct Sectors;
struct SectorBorder : GameObject {                    // HLSectorBorder: a line between two vertices
    static constexpr uint8_t kWalk = 1, kDrive = 2, kShoot = 4, kThrow = 8;
    int32_t a, b;
    Ptr<Sector> left, right;
    uint8_t open;                                 // for whom, the bits above
    int32_t id;                                   // -1 until somebody asks for it

    bool is_open(uint8_t who) const;              // never at the edge of the map
    void set_open(uint8_t who, bool on);
    bool touches(int32_t sector) const;
    void middle(int32_t* x, int32_t* y, const Sectors*) const;
};
struct Sector : GameObject {                          // HLSector
    Ptr<base::List> borders;                      // data nodes; the data is the border, while loading only its number
    uint8_t id;
    bool walkable;
    Numbers things;

    SectorBorder* border(int32_t i) const;
    void connect(int32_t number, SectorBorder*);  // replaces the number
    void add_thing(int32_t number);
    void remove_thing(int32_t number);
};
static_assert(sizeof(SectorBorder) == 0x1d && sizeof(Sector) == 0x2a);
struct SectorPath : GameObject { uint32_t reserved_8, reserved_c; };                  // HLSectorPath, never used
struct ThingSector : GameObject {                 // CMapSector: a list of things, sorted by x and y
    uint32_t reserved_8, reserved_c, reserved_10, reserved_14;
    uint32_t reserved_18[8];
    Ptr<NodeList> things;
    uint8_t reserved_3c;
    uint32_t reserved_3d[8];
};
static_assert(sizeof(ThingSector) == 0x5d && offsetof(ThingSector, things) == 0x38);
struct KnowledgeMap : GameObject {                // HLKnowledgeMap: the cells of the map
    static constexpr uint32_t kThing = 0xffff, kBlocked = 1 << 16, kEntrance = 1 << 20, kCovered = 1 << 21, kBricks = 1 << 22;
    Ptr<uint32_t> cells;                          // by rows: number of the thing, then the bits above; the highest byte is the sector
    int32_t width, height;
    Ptr<GameObject> sectors;

    bool contains(int32_t x, int32_t y) const { return x >= 0 && x < width && y >= 0 && y < height; }
    uint32_t cell(int32_t x, int32_t y) const { return contains(x, y) ? *at(x, y) : 0; }
    int32_t thing(int32_t x, int32_t y) const { return int32_t(cell(x, y) & kThing); }
    uint8_t sector(int32_t x, int32_t y) const { return contains(x, y) ? uint8_t(*at(x, y) >> 24) : 0xff; }
    bool is_blocked(int32_t x, int32_t y) const { return !contains(x, y) || *at(x, y) & kBlocked; }
    bool is_entrance(int32_t x, int32_t y) const { return cell(x, y) & kEntrance; }
    bool is_covered(int32_t x, int32_t y) const { return cell(x, y) & kCovered; }
    void set_cell(int32_t x, int32_t y, uint32_t value);
    void set_thing(int32_t x, int32_t y, int32_t number);
    void set_sector(int32_t x, int32_t y, uint8_t sector);
    void set_covered(int32_t x, int32_t y, bool on); // off: also no thing and no entrance
    void set_entrance(int32_t x, int32_t y, bool on); // on: also covered
    bool create(int32_t w, int32_t h);
    bool resize(uint32_t w, uint32_t h);          // keeps the cells

private:
    uint32_t* at(int32_t x, int32_t y) const { return cells.get() + y * width + x; }
};
static_assert(sizeof(KnowledgeMap) == 0x18 && offsetof(KnowledgeMap, sectors) == 0x14);
struct PathFinder;
struct Map : GameObject {                             // CMap
    Ptr<Ptr<ThingSector>> things;                 // the original uses only the first one
    int32_t thing_sectors;
    Ptr<KnowledgeMap> strategy;                   // what is where
    Ptr<PathFinder> finder;                       // of ways
};
static_assert(sizeof(Map) == 0x18 && offsetof(Map, strategy) == 0x10);

struct Lane : GameObject {                        // HLHighwayLane: where cars drive over the map
    int32_t x, y, direction, end_x, end_y, length;
    int32_t pause;                                // steps since the last car, -1 = closed
    Numbers cars;
};
struct Traffic : GameObject { Numbers waiting; Ptr<Objects<Lane>> lanes; };                     // HLHighwayTraffic; waiting: cars that are not on the map
static_assert(sizeof(Lane) == 0x40 && sizeof(Traffic) == 0x28);
struct Fire : GameObject { Ptr<GroundMap> ground; int32_t duration, time, x, y; };              // HLPropagatorFire
struct TearGas : GameObject { Ptr<GroundMap> ground; int32_t duration, time, x, y; };         // HLPropagatorTearGas
static_assert(sizeof(Fire) == 0x1c && sizeof(TearGas) == 0x1c);

struct Baricade : Thing { bool cleaned; int32_t border; };                                // HLTBaricade
struct Fence : Thing { int32_t border; };                                                 // HLTLvl11Fence
struct Cup : Thing { int32_t possession; };                                               // HLTCup: steps
static_assert(offsetof(Baricade, border) == 0x2d && offsetof(Fence, border) == 0x2c);

struct Building : ContainerThing { Numbers wall_x, wall_y; int32_t attacker; };           // HLTBuilding
struct Pub : Building { int32_t rats, ravers, hooligans, bikers, skins, bulches; };       // HLTPub: men who are inside
struct SuitHangout : Building { int32_t suit; };                                          // HLTSuitHangout
struct Bank : Building {};                                                                // HLTBank and so on
struct PublicBuilding : Building {};
struct DopeHouse : Building { int32_t reserved_88, reserved_8c; };
struct SexShop : Building { int32_t reserved_88, reserved_8c; };
struct WeaponShop : Building { int32_t tech, reserved_8c, reserved_90; };                 // tech: best grade that it sells
struct Warehouse : ContainerThing { ShackInfo& store() const { return static_cast<ShackInfo&>(*info); } }; // HLTLoods
struct FlowerBed : Thing {};                                                              // HLTBloemBollen
static_assert(sizeof(DopeHouse) == 0x90 && sizeof(WeaponShop) == 0x94 && sizeof(Warehouse) == 0x4c);
static_assert(sizeof(Building) == 0x88 && offsetof(Pub, bulches) == 0x9c);

struct Police : Unit { float threat; int32_t worst_unit; float worst_value; int32_t crimes; Numbers reserved_fd; // Police

    bool is_riot_squad() { return port::virtual_call<bool>(this, 155); }
};
struct Rat : HardCore {};                                                                 // HLUnitRat and so on
struct Raver : HardCore { int32_t rave_steps, raver; };                                   // since he heard of the rave of another raver
struct Bulch : HardCore { int32_t baricade_x, baricade_y; };                              // where he stands to push it, 10000 = not known yet
struct Chick : HardCore { int32_t clothes, flirts, most_flirts; };
struct Hooligan : HardCore { bool thrown; };
struct Suit : HardCore {                          // HLUnitSuit
    int32_t hangout;                              // number of the building
    uint8_t job;                                  // 0 = none yet, 1 bomb laid, 2 safe opened
    int32_t employer;                             // player

    void begin_job();                             // healthy, with one bomb
};
struct ShopOwner : Unit { int32_t shop, watch_time; Numbers attackers; };                // HLUnitShopOwner
static_assert(offsetof(Police, crimes) == 0xf9 && sizeof(Police) == 0x119 && sizeof(ShopOwner) == 0x111 && offsetof(Suit, job) == 0xfd && offsetof(Suit, employer) == 0xfe);

struct CountedPlan : Plan { int32_t steps; };     // plans that end after a time, or take part of the way at once
struct PlanBaricade : Plan { bool down; };
static_assert(sizeof(CountedPlan) == 0x2a && sizeof(PlanBaricade) == 0x27);

struct Vehicle;
struct DriverPart {                               // HLTDriver
    addr table;
    Ptr<Vehicle> vehicle;

    void take(Vehicle* v) { port::virtual_call<void>(this, 1, v); }      // and leaves the one before
    int32_t number() { return port::virtual_call<int32_t>(this, 3); }    // of the thing
    void set_x(int32_t v) { port::virtual_call<void>(this, 4, v); }
    void set_y(int32_t v) { port::virtual_call<void>(this, 5, v); }
    void set_z(int32_t v) { port::virtual_call<void>(this, 6, v); }
    void set_direction(uint8_t v) { port::virtual_call<void>(this, 7, uint32_t(v)); }

    bool is_driving() const;                      // and not only somebody who can drive
};
struct Vehicle {
    addr table;
    Ptr<DriverPart> driver;

    void set_driver(DriverPart* d) { port::virtual_call<void>(this, 0, d); }
    int32_t number() { return port::virtual_call<int32_t>(this, 3); }    // of the thing
};                                                // HLTDrivable
struct Pushable {                                 // HLTPushable, a part of cars and objects
    addr table;
    int32_t steps;                                // of the push that goes on
    int32_t pusher;                               // number of the unit that pushes it

    Thing* thing() { return port::virtual_call<Thing*>(this, 0); }
};
struct PushableThing : Thing { Pushable pushable; };                                      // HLTPushableThing
static_assert(offsetof(PushableThing, pushable) == 0x2c && sizeof(PushableThing) == 0x38);
struct Biker : HardCore { DriverPart driver_part; };
struct InnocentDriver : Unit { DriverPart driver_part; int32_t lock_time; };              // HLUnitInnocentDriver
static_assert(offsetof(Biker, driver_part) == 0xf9 && offsetof(InnocentDriver, lock_time) == 0xf5);
struct PoliceContainer { addr table; };           // HLPoliceContainer: where prisoners are brought
struct PoliceStation : Building { PoliceContainer jail; };                                // HLTPoliceDept
enum class CarKind : uint8_t { Ordinary, Manta, PoliceBus, Train, Tram, TeamBus, GolfCart, Bus, Truck };
struct Car : Vehicle {                            // HLTCar, also trains and buses
    ContainerThing thing;
    Pushable pushable;

    CarKind kind() const { return CarKind(thing.info->status >> 24 & 15); }
};
static_assert(offsetof(Car, thing) == 8 && offsetof(Car, thing.info) == 0x30 && sizeof(Car) == 0x60);
struct PoliceBus : Car { PoliceContainer jail; };                                         // HLTMEBus
struct Train : Car { Numbers passengers; int32_t station_x, reserved_80, station, reserved_88; }; // HLTTrain; passengers: kinds of units, station: number of the building
static_assert(sizeof(PoliceBus) == 0x64 && sizeof(Train) == 0x8c);
inline bool DriverPart::is_driving() const { return vehicle && vehicle->driver.get() == this; }
struct RiotOfficer : Police { DriverPart driver_part; };                                  // MEUnit
static_assert(offsetof(RiotOfficer, driver_part) == 0x119 && sizeof(RiotOfficer) == 0x121);
// The drivers of buses and trains have that part in front of the thing.
struct BusDriver : DriverPart { Thing thing; int32_t lock_time, mode; };                  // HLTBusDriver
struct TrainConductor : DriverPart { Unit unit; int32_t station_x, station_y, station_time; bool passed_station, finished; int32_t lock_time; }; // HLTTrainConducter
static_assert(offsetof(BusDriver, mode) == 0x38 && offsetof(TrainConductor, lock_time) == 0x103);
#pragma pack(pop)
} // namespace hgn::logic
