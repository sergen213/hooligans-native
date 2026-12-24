#pragma once
// Orders of the players. The interface packs them (`pack_...`), a network match exchanges the packages, and accept_order() carries
// them out in the simulation.
#include "logic/plans.h"

namespace hgn::logic {
enum class OrderKind : int16_t {
    Data = 0, Cancel = 1, Select = 3, SelectGroup = 4, Goto = 5, GotoThing = 7, Attack = 8, AttackShoot = 9, ThrowBrick = 10, ThrowMolotov = 11, Enter = 14, Loot = 15, Leave = 17, Chant = 18,
    Baricade = 19, GetDope = 20, Burgle = 21, Bomb = 22, Berserk = 23, Flirt = 24, Hijack = 25, Rave = 26, Patrol = 27, AddToGroup = 28, Buy = 36, GiveBeer = 37, BuyWhore = 38, BuySuit = 39,
    BuyDope = 40, BuyDopeLeader = 41, BuyPleasure = 42, BuyPleasureUnit = 43, Upgrade = 44, UpgradeUnit = 45, BuyAmmo = 46, InvestigateAlarm = 48, InvestigateUnit = 49, Cordon = 50, StandBy = 51,
    Charge = 52, Assistance = 53, TearGas = 54, Arrest = 55, Surrender = 57, ThrowMolotovPlace = 59, ThrowTurret = 60
};
#pragma pack(push, 1)
struct OrderPackage {                             // COrderPackage
    OrderKind kind;
    Ptr<uint8_t> data;
    int32_t size;

    void create(OrderKind, const void* content, int32_t bytes);
    void clear();
};
static_assert(sizeof(OrderPackage) == 10);

struct Order {                                    // COrder: the unpacked package. Classes add members behind these
    addr table;
    int32_t kind;
    int32_t player;
    bool later, fast;                             // later: after what the unit is doing; for a selection: in addition

    bool unpack(const OrderPackage* p) { return port::virtual_call<bool>(this, 0, p); }
    Plan* make_plan() { return port::virtual_call<Plan*>(this, 1); }
    void carry_out(Player* p) { port::virtual_call<void>(this, 2, p); }
};
struct SelectionOrder : Order { bool select; int32_t unit; };
struct GroupSelectionOrder : Order { bool select; uint8_t leader; };
struct PlaceOrder : Order { int32_t x, y; };      // COrderDestination
struct TargetOrder : Order { int32_t target; };
struct HouseOrder : Order { int32_t house; };     // for all selected units
struct TradeOrder : Order { int32_t house, unit; };
struct PubOrder : Order { int32_t what, pub; };   // what: kind of the man to hire, or glasses of beer
struct LeaderDopeOrder : Order { int32_t house, leader, doses; };
static_assert(sizeof(Order) == 0xe && sizeof(SelectionOrder) == 0x13 && sizeof(GroupSelectionOrder) == 0x10 && sizeof(PlaceOrder) == 0x16);
static_assert(sizeof(TargetOrder) == 0x12 && sizeof(TradeOrder) == 0x16 && sizeof(LeaderDopeOrder) == 0x1a);
#pragma pack(pop)

// ---- packing. The later parameters come back in the members of the same name above
OrderPackage* pack_order(OrderKind, int32_t player, bool later, bool fast);
OrderPackage* pack_place_order(OrderKind, int32_t player, int32_t x, int32_t y, bool later, bool fast);
OrderPackage* pack_target_order(OrderKind, int32_t player, int32_t target, bool later, bool fast);
OrderPackage* pack_selection(int32_t player, int32_t unit, bool later, bool select);
OrderPackage* pack_group_selection(int32_t player, uint8_t leader, bool later, bool select);
OrderPackage* pack_house_order(OrderKind, int32_t player, int32_t house);
OrderPackage* pack_trade_order(OrderKind, int32_t player, int32_t first, int32_t second);
OrderPackage* pack_leader_dope_order(int32_t player, int32_t house, int32_t leader, int32_t doses);
OrderPackage* copy_package(const OrderPackage*);
void delete_package(OrderPackage*);

bool accept_order(const OrderPackage*);
bool carry_out(Logic*, Order*);                   // false when there is no such player

// ---- functions of the virtual tables: unpack, make_plan, carry_out
bool unpack(Order*, const OrderPackage*);
bool unpack_selection(SelectionOrder*, const OrderPackage*);
bool unpack_group_selection(GroupSelectionOrder*, const OrderPackage*);
bool unpack_place(PlaceOrder*, const OrderPackage*);
bool unpack_target(TargetOrder*, const OrderPackage*);
bool unpack_house(HouseOrder*, const OrderPackage*);
bool unpack_trade(TradeOrder*, const OrderPackage*);
bool unpack_pub(PubOrder*, const OrderPackage*);
bool unpack_leader_dope(LeaderDopeOrder*, const OrderPackage*);
Plan* plan_of(const Order*);
Plan* plan_of_place(const PlaceOrder*);
Plan* plan_of_target(const TargetOrder*);
void command_units(Order*, Player*);
void change_selection(SelectionOrder*, Player*);
void change_group_selection(GroupSelectionOrder*, Player*);
void command_units_at_target(TargetOrder*, Player*);
void hire(PubOrder*, Player*);
void give_beer(PubOrder*, Player*);
void buy_whore(TradeOrder*, Player*);
void buy_suit(HouseOrder*, Player*);
void buy_pleasure(HouseOrder*, Player*);
void buy_pleasure_unit(TradeOrder*, Player*);
void buy_dope(HouseOrder*, Player*);
void buy_dope_leader(LeaderDopeOrder*, Player*);
void buy_ammo(TradeOrder*, Player*);
void upgrade(HouseOrder*, Player*);
void upgrade_unit(TradeOrder*, Player*);
} // namespace hgn::logic
