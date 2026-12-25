#pragma once
// What an object of the original is: a replacement for dynamic_cast that reads the type information of the original's tables.
#include "base/random.h"
#include "logic/model.h"

namespace hgn::logic {
enum class Class : uint8_t {
    Bank, Baricade, Biker, Building, Bulch, Car, Chick, ContainerInfo, ContainerThing, Cup, DopeHouse, Fence, HardCore, Hooligan, Leader, Police, Pub, Rat, Raver, RiotOfficer, SexShop,
    ShopOwner, Suit, SuitHangout, Traffic, Unit, UnitInfo, Warehouse, WeaponShop, PoliceContainer, Pushable, PushableThing, Supporter, Fire, PolicePlayer, Count
};
struct Fire; struct PolicePlayer; struct Bank; struct Baricade; struct Biker; struct Bulch; struct Chick; struct Hooligan; struct Rat; struct Raver; struct RiotOfficer; struct ShopOwner; struct Building; struct Car; struct Cup; struct DopeHouse; struct Fence; struct Police; struct Pub; struct SexShop; struct Suit;
struct SuitHangout; struct Traffic; struct Warehouse; struct WeaponShop; struct PoliceContainer; struct Pushable; struct PushableThing;

template <class T> inline constexpr Class kClass = Class::Count;
template <> inline constexpr Class kClass<Bank> = Class::Bank;
template <> inline constexpr Class kClass<Fire> = Class::Fire;
template <> inline constexpr Class kClass<PolicePlayer> = Class::PolicePlayer;
template <> inline constexpr Class kClass<Baricade> = Class::Baricade;
template <> inline constexpr Class kClass<Biker> = Class::Biker;
template <> inline constexpr Class kClass<Building> = Class::Building;
template <> inline constexpr Class kClass<Bulch> = Class::Bulch;
template <> inline constexpr Class kClass<Car> = Class::Car;
template <> inline constexpr Class kClass<Chick> = Class::Chick;
template <> inline constexpr Class kClass<ContainerInfo> = Class::ContainerInfo;
template <> inline constexpr Class kClass<ContainerThing> = Class::ContainerThing;
template <> inline constexpr Class kClass<Cup> = Class::Cup;
template <> inline constexpr Class kClass<DopeHouse> = Class::DopeHouse;
template <> inline constexpr Class kClass<Fence> = Class::Fence;
template <> inline constexpr Class kClass<HardCore> = Class::HardCore;
template <> inline constexpr Class kClass<Hooligan> = Class::Hooligan;
template <> inline constexpr Class kClass<Leader> = Class::Leader;
template <> inline constexpr Class kClass<Police> = Class::Police;
template <> inline constexpr Class kClass<Pub> = Class::Pub;
template <> inline constexpr Class kClass<Rat> = Class::Rat;
template <> inline constexpr Class kClass<Raver> = Class::Raver;
template <> inline constexpr Class kClass<RiotOfficer> = Class::RiotOfficer;
template <> inline constexpr Class kClass<SexShop> = Class::SexShop;
template <> inline constexpr Class kClass<ShopOwner> = Class::ShopOwner;
template <> inline constexpr Class kClass<Suit> = Class::Suit;
template <> inline constexpr Class kClass<SuitHangout> = Class::SuitHangout;
template <> inline constexpr Class kClass<Traffic> = Class::Traffic;
template <> inline constexpr Class kClass<Unit> = Class::Unit;
template <> inline constexpr Class kClass<UnitInfo> = Class::UnitInfo;
template <> inline constexpr Class kClass<Pushable> = Class::Pushable;
template <> inline constexpr Class kClass<PushableThing> = Class::PushableThing;
template <> inline constexpr Class kClass<Supporter> = Class::Supporter;
template <> inline constexpr Class kClass<PoliceContainer> = Class::PoliceContainer;
template <> inline constexpr Class kClass<Warehouse> = Class::Warehouse;
template <> inline constexpr Class kClass<WeaponShop> = Class::WeaponShop;

void* cast(void* object, Class wanted);           // object: any part of it, or nullptr
template <class T> T* as(void* object) {
    static_assert(kClass<T> != Class::Count);
    return static_cast<T*>(cast(object, kClass<T>));
}

// The original's tables, for objects that C++ code creates and original code goes on using.
enum class Table : uint8_t {
    BuildingInfo, ContainerInfo, GroundMap, LeaderInfo, Player, PlayerPolice, PriceList, PubInfo, ShackInfo, ThingInfo, UnitInfo, Weapon,
    Order, OrderBuy, OrderBuyAmmo, OrderBuyDopeLeader, OrderBuyDope, OrderBuyPleasure, OrderBuyPleasureUnit, OrderBuySuit, OrderBuyWhore, OrderDestination, OrderGiveBeer,
    OrderGroupSelection, OrderSelection, OrderTarget, OrderUpgrade, OrderUpgradeUnit,
    Plan, PlanAmbient, PlanArrest, PlanAssistance, PlanAttack, PlanAttackShoot, PlanBaricade, PlanBerserk, PlanBomb, PlanBored, PlanBringIn, PlanBurgle, PlanChant, PlanCharge,
    PlanCordon, PlanEnter, PlanFlee, PlanFlirt, PlanFuckOff, PlanGetDope, PlanGoto, PlanGotoThing, PlanGroup, PlanHijack, PlanHold, PlanInvestigateAlarm, PlanInvestigateUnit,
    PlanJailed, PlanJoinRave, PlanLeave, PlanLoot, PlanLootInside, PlanOut, PlanPanic, PlanPatrol, PlanPickUpBrick, PlanRave, PlanRunAway, PlanShop, PlanSpawn, PlanStandBy,
    PlanTearGas, PlanThrowBrick, PlanThrowInside, PlanThrowMolotov, PlanThrowMolotovPlace, PlanThrowTurret,
    MoveRest, MoveDiagonal, MoveWalk, MoveRun, MoveTurnRight, MoveTurnLeft, MoveEnter, MoveBurgle, MoveLeave, MoveWeapon, MoveKick, MoveFist, MovePickUp, MoveDrawGun, MoveThrow, MoveMolotov,
    MoveChant, MoveFlirt, MoveRave, MovePush, MoveBaricade, MoveBomb, MoveAmbient, MoveArrest, CarTurnRight, CarTurnLeft, CarReverseRight, CarReverseLeft,
    Thing, ContainerThing, Building, Bank, PublicBuilding, DopeHouse, SexShop, SuitHangout, WeaponShop, Warehouse, Pub, PoliceStation, PoliceStationJail, Brain, Unit,
    UnitBrain, Supporter, SupporterBrain, HardCore, HardCoreBrain, Rat, RatBrain, Raver, RaverBrain, Biker, BikerBrain, Bulch, BulchBrain, Chick, ChickBrain, Hooligan,
    HooliganBrain, Suit, SuitBrain, Leader, LeaderBrain, Police, PoliceBrain, RiotOfficer, RiotOfficerBrain, ShopOwner, ShopOwnerBrain, InnocentDriver,
    InnocentDriverBrain, DriverPart, BikerDriver, RiotOfficerDriver, InnocentDriverDriver, Vehicle, PoliceContainer, Car, CarThing, CarPushable, PoliceBus,
    PoliceBusThing, PoliceBusPushable, PoliceBusJail, Train, TrainThing, TrainPushable, BusDriver, BusDriverThing, TrainConductor, TrainConductorUnit,
    TrainConductorBrain, Pushable, PushableThing, PushableThingPart, Baricade, Fence, Cup, FlowerBed, Fire, TearGas, Lane, Traffic, Logic, Map, ThingSector, Vertex,
    SectorBorder, Sector, Sectors, SectorPath, KnowledgeMap, VehicleInfo,
    Count
};
addr table(Table);
addr compare_numbers();                           // what the original stores in its sorted arrays

// A block from the heap of the game, not cleared: like the original, a constructor sets only the members it knows.
template <class T> T* allocate(uint32_t bytes = sizeof(T)) { return guest::ptr<T>(base::allocate(bytes)); }
void initialize(Numbers&);                        // an empty sorted array
struct NumberList : Numbers {                     // a local one; it uses the same blocks of the heap as the original
    NumberList() { initialize(*this); set_count(0); }
    ~NumberList() { set_count(0); }
    NumberList(const NumberList&) = delete;
};
inline base::Random random() { return base::Random(base::kLogic); }
} // namespace hgn::logic
