#include "logic/orders.h"
#include "logic/player.h"
#include "logic/world.h"

namespace hgn::logic {
namespace {
// ---- content of the packages ----------------------------------------------------------------------------
#pragma pack(push, 1)
struct PlainContent { int32_t player; bool later, fast; };
struct SelectionContent { int32_t player, unit; bool later, select; };
struct GroupSelectionContent { int32_t player; uint8_t leader; bool later, select; };
struct PlaceContent { int32_t player, x, y; bool later, fast; };
struct TargetContent { int32_t player, target; bool later, fast; };
struct HouseContent { int32_t player, house; };
struct TradeContent { int32_t player, first, second; };
struct LeaderDopeContent { int32_t player, house, doses, leader; };
#pragma pack(pop)

template <class T> OrderPackage* pack(OrderKind kind, const T& content) {
    OrderPackage* const p = allocate<OrderPackage>();
    p->kind = {};
    p->data = {};
    p->size = 0;
    // The original fills a block first, copies it into the package and never gives it back. Kept as long as blocks are compared.
    T* const block = allocate<T>();
    *block = content;
    p->create(kind, block, sizeof(T));
    return p;
}
template <class T> const T* content_of(const OrderPackage* p) { return p->size == int32_t(sizeof(T)) ? reinterpret_cast<const T*>(p->data.get()) : nullptr; }
} // namespace

void OrderPackage::create(OrderKind k, const void* content, int32_t bytes) {
    base::release(&data);
    size = 0;
    kind = k;
    if (bytes <= 0) return;
    data = {base::allocate(uint32_t(bytes))};
    std::memcpy(data.get(), content, size_t(bytes));
    size = bytes;
}
void OrderPackage::clear() {
    base::release(&data);
    size = 0;
    kind = {};
}
OrderPackage* pack_order(OrderKind k, int32_t player, bool later, bool fast) { return pack(k, PlainContent{player, later, fast}); }
OrderPackage* pack_place_order(OrderKind k, int32_t player, int32_t x, int32_t y, bool later, bool fast) { return pack(k, PlaceContent{player, x, y, later, fast}); }
OrderPackage* pack_target_order(OrderKind k, int32_t player, int32_t target, bool later, bool fast) { return pack(k, TargetContent{player, target, later, fast}); }
OrderPackage* pack_selection(int32_t player, int32_t unit, bool later, bool select) { return pack(OrderKind::Select, SelectionContent{player, unit, later, select}); }
OrderPackage* pack_group_selection(int32_t player, uint8_t leader, bool later, bool select) { return pack(OrderKind::SelectGroup, GroupSelectionContent{player, leader, later, select}); }
OrderPackage* pack_house_order(OrderKind k, int32_t player, int32_t house) { return pack(k, HouseContent{player, house}); }
OrderPackage* pack_trade_order(OrderKind k, int32_t player, int32_t first, int32_t second) { return pack(k, TradeContent{player, first, second}); }
OrderPackage* pack_leader_dope_order(int32_t player, int32_t house, int32_t leader, int32_t doses) { return pack(OrderKind::BuyDopeLeader, LeaderDopeContent{player, house, doses, leader}); }

OrderPackage* copy_package(const OrderPackage* from) {
    OrderPackage* const p = allocate<OrderPackage>();
    p->data = {};
    p->create(from->kind, from->data.get(), from->size);
    return p;
}
void delete_package(OrderPackage* p) {
    if (!p) return;
    if (p->data) guest::free(p->data.value);
    guest::free(guest::to_guest(p));
}

// ---- unpacking ------------------------------------------------------------------------------------------
bool unpack(Order* o, const OrderPackage* p) {
    const auto* const c = content_of<PlainContent>(p);
    if (!c) return false;
    o->player = c->player; o->later = c->later; o->fast = c->fast;
    return true;
}
bool unpack_selection(SelectionOrder* o, const OrderPackage* p) {
    const auto* const c = content_of<SelectionContent>(p);
    if (!c) return false;
    o->player = c->player; o->unit = c->unit; o->later = c->later; o->select = c->select;
    return true;
}
bool unpack_group_selection(GroupSelectionOrder* o, const OrderPackage* p) {
    const auto* const c = content_of<GroupSelectionContent>(p);
    if (!c) return false;
    o->player = c->player; o->leader = c->leader; o->later = c->later; o->select = c->select;
    return true;
}
bool unpack_place(PlaceOrder* o, const OrderPackage* p) {
    const auto* const c = content_of<PlaceContent>(p);
    if (!c) return false;
    o->player = c->player; o->x = c->x; o->y = c->y; o->later = c->later; o->fast = c->fast;
    return true;
}
bool unpack_target(TargetOrder* o, const OrderPackage* p) {
    const auto* const c = content_of<TargetContent>(p);
    if (!c) return false;
    o->player = c->player; o->target = c->target; o->later = c->later; o->fast = c->fast;
    return true;
}
bool unpack_house(HouseOrder* o, const OrderPackage* p) {
    const auto* const c = content_of<HouseContent>(p);
    if (!c) return false;
    o->player = c->player; o->house = c->house;
    return true;
}
bool unpack_trade(TradeOrder* o, const OrderPackage* p) {
    const auto* const c = content_of<TradeContent>(p);
    if (!c) return false;
    o->player = c->player; o->house = c->first; o->unit = c->second;
    return true;
}
bool unpack_pub(PubOrder* o, const OrderPackage* p) {
    const auto* const c = content_of<TradeContent>(p);
    if (!c) return false;
    o->player = c->player; o->pub = c->first; o->what = c->second;
    return true;
}
bool unpack_leader_dope(LeaderDopeOrder* o, const OrderPackage* p) {
    const auto* const c = content_of<LeaderDopeContent>(p);
    if (!c) return false;
    o->player = c->player; o->house = c->house; o->leader = c->leader; o->doses = c->doses;
    return true;
}

// ---- plans ----------------------------------------------------------------------------------------------
namespace {
Plan* plan(const Order* o, const PlanKind& kind, int32_t target, int32_t detail) {
    Plan* const p = make_plan(kind);
    p->action = o->kind;
    p->target = target;
    p->detail = detail;
    p->fast = o->fast;
    return p;
}
} // namespace
Plan* plan_of(const Order* o) {
    const PlanKind& kind = [&]() -> const PlanKind& {
        switch (OrderKind(o->kind)) {
        case OrderKind::Chant: return plans::kChant;
        case OrderKind::Berserk: return plans::kBerserk;
        case OrderKind::Rave: return plans::kRave;
        case OrderKind::StandBy: return plans::kStandBy;
        default: return plans::kNone;
        }
    }();
    return plan(o, kind, 0, 0);
}
Plan* plan_of_place(const PlaceOrder* o) {
    const PlanKind& kind = [&]() -> const PlanKind& {
        switch (OrderKind(o->kind)) {
        case OrderKind::Goto: return plans::kGoto;
        case OrderKind::Baricade: return plans::kBaricade;
        case OrderKind::Bomb: return plans::kBomb;
        case OrderKind::Patrol: return plans::kPatrol;
        case OrderKind::Cordon: return plans::kCordon;
        case OrderKind::Charge: return plans::kCharge;
        case OrderKind::TearGas: return plans::kTearGas;
        case OrderKind::Arrest: return plans::kArrested;
        case OrderKind::ThrowMolotovPlace: return plans::kThrowMolotovPlace;
        default: return plans::kNone;
        }
    }();
    return plan(o, kind, o->x, o->y);
}
Plan* plan_of_target(const TargetOrder* o) {
    const PlanKind& kind = [&]() -> const PlanKind& {
        switch (OrderKind(o->kind)) {
        case OrderKind::GotoThing: return plans::kGotoThing;
        case OrderKind::Attack: return plans::kAttack;
        case OrderKind::AttackShoot: return plans::kAttackShoot;
        case OrderKind::ThrowBrick: return plans::kThrowBrick;
        case OrderKind::ThrowMolotov: return plans::kThrowMolotov;
        case OrderKind::Enter: return plans::kEnter;
        case OrderKind::Loot: return plans::kLoot;
        case OrderKind::Leave: return plans::kLeave;
        case OrderKind::GetDope: return plans::kGetDope;
        case OrderKind::Burgle: return plans::kBurgle;
        case OrderKind::Flirt: return plans::kFlirt;
        case OrderKind::Hijack: return plans::kEnter;     // the original enters the car; plans::kHijack comes from elsewhere
        case OrderKind::InvestigateAlarm: return plans::kInvestigateAlarm;
        case OrderKind::InvestigateUnit: return plans::kInvestigateUnit;
        case OrderKind::Assistance: return plans::kAssistance;
        case OrderKind::ThrowTurret: return plans::kThrowTurret;
        default: return plans::kNone;
        }
    }();
    return plan(o, kind, o->target, 0);
}

// ---- carrying out ---------------------------------------------------------------------------------------
namespace {
template <class T> T* thing_as(int32_t number) { return as<T>(world()->thing(number)); }
template <class F> void for_each_selected(Player* p, F f) {
    int32_t i = 0;
    while (Unit* const u = p->selected(i)) {
        f(u);
        ++i;
    }
}
// Functions of the buildings, not rewritten yet.
constexpr port::Original<bool(Pub*, int32_t, Player*)> pub_hire{"logix", 0x100065c0}, pub_give_beer{"logix", 0x100066a0};
constexpr port::Original<void(SexShop*, Player*, int32_t)> shop_whore{"logix", 0x10006d60};
constexpr port::Original<void(SexShop*, Unit*, Player*)> shop_pleasure{"logix", 0x10006e20};
constexpr port::Original<void(SuitHangout*, Player*)> hangout_hire{"logix", 0x100071c0};
constexpr port::Original<void(DopeHouse*, Unit*, Player*)> dope_for_unit{"logix", 0x100055b0};
constexpr port::Original<void(DopeHouse*, Leader*, int32_t, Player*)> dope_for_leader{"logix", 0x10005540};
constexpr port::Original<void(Warehouse*, Unit*)> store_dope_for_unit{"logix", 0x10005970}, store_ammo{"logix", 0x10005b20}, store_upgrade{"logix", 0x10005a00};
constexpr port::Original<void(Warehouse*, Leader*, int32_t)> store_dope_for_leader{"logix", 0x100058f0};
constexpr port::Original<void(WeaponShop*, Unit*, Player*)> shop_ammo{"logix", 0x10007850}, shop_upgrade{"logix", 0x10007770};
} // namespace

void command_units(Order* o, Player* p) {
    if (OrderKind(o->kind) == OrderKind::Surrender) give_up(p);
    else if (o->later) command_later(p, o);
    else command(p, o);
}
void change_selection(SelectionOrder* o, Player* p) {
    if (!o->select) p->deselect(o->unit);
    else if (o->later) p->select(o->unit);
    else p->select_only(o->unit);
}
void change_group_selection(GroupSelectionOrder* o, Player* p) { // the police player has functions of his own
    port::virtual_call<void>(p, !o->select ? 61 : o->later ? 59 : 60, int32_t(o->leader));
}
void command_units_at_target(TargetOrder* o, Player* p) {
    if (OrderKind(o->kind) != OrderKind::AddToGroup) {
        command_units(o, p);
        return;
    }
    if (Leader* const l = thing_as<Leader>(o->target)) for_each_selected(p, [&](Unit* u) { follow(p, u, l->leader().group_id); });
}
void hire(PubOrder* o, Player* p) { if (Pub* const pub = thing_as<Pub>(o->pub)) pub_hire(pub, o->what, p); }
void give_beer(PubOrder* o, Player* p) { if (Pub* const pub = thing_as<Pub>(o->pub)) pub_give_beer(pub, o->what, p); }
void buy_whore(TradeOrder* o, Player* p) { if (SexShop* const s = thing_as<SexShop>(o->house)) shop_whore(s, p, o->unit); }
void buy_suit(HouseOrder* o, Player* p) { if (SuitHangout* const h = thing_as<SuitHangout>(o->house)) hangout_hire(h, p); }
void buy_pleasure(HouseOrder* o, Player* p) {
    if (SexShop* const s = thing_as<SexShop>(o->house)) for_each_selected(p, [&](Unit* u) { shop_pleasure(s, u, p); });
}
void buy_pleasure_unit(TradeOrder* o, Player* p) {
    SexShop* const s = thing_as<SexShop>(o->house);
    if (Unit* const u = s ? thing_as<Unit>(o->unit) : nullptr) shop_pleasure(s, u, p);
}
void buy_dope(HouseOrder* o, Player* p) {
    if (DopeHouse* const h = thing_as<DopeHouse>(o->house)) for_each_selected(p, [&](Unit* u) { dope_for_unit(h, u, p); });
    else if (Warehouse* const w = thing_as<Warehouse>(o->house)) for_each_selected(p, [&](Unit* u) { store_dope_for_unit(w, u); });
}
void buy_dope_leader(LeaderDopeOrder* o, Player* p) {
    DopeHouse* const h = thing_as<DopeHouse>(o->house);
    Warehouse* const w = h ? nullptr : thing_as<Warehouse>(o->house);
    Leader* const l = h || w ? thing_as<Leader>(o->leader) : nullptr;
    if (!l) return;
    if (h) dope_for_leader(h, l, o->doses, p);
    else store_dope_for_leader(w, l, o->doses);
}
void buy_ammo(TradeOrder* o, Player* p) {
    WeaponShop* const s = thing_as<WeaponShop>(o->house);
    Warehouse* const w = s ? nullptr : thing_as<Warehouse>(o->house);
    Unit* const u = s || w ? thing_as<Unit>(o->unit) : nullptr;
    if (!u) return;
    if (s) shop_ammo(s, u, p);
    else store_ammo(w, u);
}
void upgrade(HouseOrder* o, Player* p) {
    if (WeaponShop* const s = thing_as<WeaponShop>(o->house)) for_each_selected(p, [&](Unit* u) { shop_upgrade(s, u, p); });
    else if (Warehouse* const w = thing_as<Warehouse>(o->house)) for_each_selected(p, [&](Unit* u) { store_upgrade(w, u); });
}
void upgrade_unit(TradeOrder* o, Player* p) {
    WeaponShop* const s = thing_as<WeaponShop>(o->house);
    Warehouse* const w = s ? nullptr : thing_as<Warehouse>(o->house);
    Unit* const u = s || w ? thing_as<Unit>(o->unit) : nullptr;
    if (!u) return;
    if (s) shop_upgrade(s, u, p);
    else store_upgrade(w, u);
}

namespace {
template <class T> Order* make_order(Table t, OrderKind kind) {
    T* const o = allocate<T>();
    o->table = table(t);
    o->kind = int32_t(kind);
    o->player = 0;
    o->later = o->fast = false;
    return o;
}
// nullptr: an unknown kind. The original has no class for InvestigateUnit, so that order does nothing.
Order* make_order(OrderKind k) {
    switch (k) {
    case OrderKind::Cancel: case OrderKind::Chant: case OrderKind::Berserk: case OrderKind::Rave: case OrderKind::StandBy: case OrderKind::Surrender: return make_order<Order>(Table::Order, k);
    case OrderKind::Select: return make_order<SelectionOrder>(Table::OrderSelection, k);
    case OrderKind::SelectGroup: return make_order<GroupSelectionOrder>(Table::OrderGroupSelection, k);
    case OrderKind::Goto: case OrderKind::Baricade: case OrderKind::Bomb: case OrderKind::Patrol: case OrderKind::Cordon: case OrderKind::Charge: case OrderKind::TearGas: case OrderKind::Arrest:
    case OrderKind::ThrowMolotovPlace: return make_order<PlaceOrder>(Table::OrderDestination, k);
    case OrderKind::GotoThing: case OrderKind::Attack: case OrderKind::AttackShoot: case OrderKind::ThrowBrick: case OrderKind::ThrowMolotov: case OrderKind::Enter: case OrderKind::Loot:
    case OrderKind::Leave: case OrderKind::GetDope: case OrderKind::Burgle: case OrderKind::Flirt: case OrderKind::Hijack: case OrderKind::AddToGroup: case OrderKind::InvestigateAlarm:
    case OrderKind::Assistance: case OrderKind::ThrowTurret: return make_order<TargetOrder>(Table::OrderTarget, k);
    case OrderKind::Buy: return make_order<PubOrder>(Table::OrderBuy, k);
    case OrderKind::GiveBeer: return make_order<PubOrder>(Table::OrderGiveBeer, k);
    case OrderKind::BuyWhore: return make_order<TradeOrder>(Table::OrderBuyWhore, k);
    case OrderKind::BuySuit: return make_order<HouseOrder>(Table::OrderBuySuit, k);
    case OrderKind::BuyDope: return make_order<HouseOrder>(Table::OrderBuyDope, k);
    case OrderKind::BuyDopeLeader: return make_order<LeaderDopeOrder>(Table::OrderBuyDopeLeader, k);
    case OrderKind::BuyPleasure: return make_order<HouseOrder>(Table::OrderBuyPleasure, k);
    case OrderKind::BuyPleasureUnit: return make_order<TradeOrder>(Table::OrderBuyPleasureUnit, k);
    case OrderKind::Upgrade: return make_order<HouseOrder>(Table::OrderUpgrade, k);
    case OrderKind::UpgradeUnit: return make_order<TradeOrder>(Table::OrderUpgradeUnit, k);
    case OrderKind::BuyAmmo: return make_order<TradeOrder>(Table::OrderBuyAmmo, k);
    default: return nullptr;
    }
}
} // namespace
bool carry_out(Logic* l, Order* o) {
    Player* const p = l->player(o->player);
    if (p) o->carry_out(p);
    return p != nullptr;
}
bool accept_order(const OrderPackage* p) {
    if (p->kind == OrderKind::Data) {
        notify::data(world(), p->size, p->data.get());
        return true;
    }
    Order* const o = make_order(p->kind);
    if (!o) return true;
    if (!o->unpack(p)) return false;              // the original forgets the order here
    const bool done = carry_out(world(), o);
    guest::free(guest::to_guest(o));
    return done;
}
} // namespace hgn::logic
