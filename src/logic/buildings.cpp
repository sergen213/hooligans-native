#include "logic/buildings.h"
#include "base/stream.h"
#include "logic/info.h"
#include "logic/record.h"
#include "logic/spawn.h"
#include "logic/things.h"
#include "logic/world.h"
#include <algorithm>
#include <utility>

namespace hgn::logic {
namespace {
constexpr float kBreaks = 0.4f, kArmour = 0.85f;
constexpr int32_t kPolice = 3;
constexpr uint32_t kDoorOpen = 1u << 29;          // ThingInfo::status

BuildingInfo& info_of(const Building* b) { return static_cast<BuildingInfo&>(*b->info); }
PubInfo& info_of(const Pub* p) { return static_cast<PubInfo&>(*p->info); }
bool has_room(const ContainerThing* c) { return c->inside().contents.count < c->inside().most; }
bool is_inside(Unit* u, const ContainerThing* c) { return u->container() == c; }
PriceList& prices() { return *world()->prices; }
void begin_and_announce(Thing* t, BuildingState s) { announce(t, begin(t, int32_t(s))); }
void set_owner(Thing* t, int32_t player) { port::virtual_call<void>(t, 73, player); }
void set_weapon(Unit* u, int32_t grade) { port::virtual_call<void>(u, 105, grade); }
void get_dope(HardCore* h, int32_t doses) { port::virtual_call<void>(h, 158, doses); }
void have_pleasure(HardCore* h) { port::virtual_call<void>(h, 159); }
void take_beer(Unit* u, int32_t glasses) { port::virtual_call<void>(u, 89, glasses); }

// The customer pays, and the building keeps a quarter.
bool buy(Building* b, Player* p, int32_t price) {
    if (price > money(p)) return false;
    p->pay(-price);
    info_of(b).money += price / 4;
    return true;
}
template <class T, class F> void for_each_occupant(ContainerThing* c, F f) {
    for (int32_t i = 0; i < c->people->count; ++i)
        if (T* const t = as<T>(occupant(c, i))) f(t);
}
void show_money(Unit* u) {
    if (const int32_t owner = u->owner()) notify::param(world(), owner, int32_t(Param::Money), world()->player(owner)->money());
}
int32_t take(int32_t& store, int32_t wanted) {
    const int32_t n = std::min(store, wanted);
    store -= n;
    return n;
}
} // namespace

BuildingState state_of(const Building* b) { return BuildingState(move_number(b->info->action.get())); }

// ---- beginning ------------------------------------------------------------------------------------------
void make_info(Building* b, int32_t move) {
    b->info = {guest::to_guest(construct(allocate<BuildingInfo>()))};
    begin(b, move);
    b->info->armour = kArmour;
}
void make_info(Pub* p, int32_t move) {
    p->info = {guest::to_guest(construct(allocate<PubInfo>()))};
    begin(p, move);
}
void make_info(Warehouse* w, int32_t move) {
    w->info = {guest::to_guest(make_shack_info())};
    begin(w, move);
    w->info->ground = {guest::to_guest(construct(allocate<GroundMap>()))};
}
namespace {
constexpr int32_t kPubs = 12;                     // value of a player
Player* owner_of(Building* b) {
    const int32_t owner = b->owner();
    return owner ? world()->player(owner) : nullptr;
}
} // namespace
void after_loading(Pub* p) {
    after_loading(static_cast<ContainerThing*>(p));
    if (Player* const player = owner_of(p)) player->add(kPubs, 1);
}
void set_picture(Building* b, int32_t picture) {
    b->info->picture = picture;
    b->info->armour = float(prices().building_factor(picture));
    info_of(b).money = prices().building_value(picture);
}
void set_direction(Building* b, uint8_t direction) {
    if (b->info->direction == direction) return;
    b->info->direction = direction;
    cover_ground(b);
}
void cover_ground(Building* b) {
    constexpr int32_t kWidth = 4;
    base::destroy_object(b->info->ground.get());
    GroundMap* const g = construct(allocate<GroundMap>());
    b->info->ground = {guest::to_guest(g)};
    switch (const int32_t direction = b->info->direction & 7) {
    case 0: for (int32_t i = 0; i < kWidth; ++i) g->add(0, i, 0); break;
    case 1: for (int32_t i = 0; i < kWidth; ++i) g->add(1, i, i); break;
    case 7: for (int32_t i = kWidth - 1; i >= 0; --i) g->add(direction, -i, i); break;
    default: break;
    }
}

// ---- damage ---------------------------------------------------------------------------------------------
void remember_attacker(Building* b, float, int32_t unit) { if (state_of(b) == BuildingState::Normal && unit) b->attacker = unit; }
int32_t take_attacker(Building* b) { return std::exchange(b->attacker, 0); }
bool step(Building* b) {
    constexpr float kHeal = -1e-4f, kBurn = -0.0005f, kRepair = -0.0007f; // subtracted
    constexpr float kHealed = 0.95f, kBurnt = 0.03f;
    float& health = b->info->health;
    switch (state_of(b)) {
    case BuildingState::Normal:
        if (!(health >= kBreaks)) {
            begin_and_announce(b, BuildingState::Broken);
            b->attacker = 0;
            show_police_sign(things_world(), b);
            for (int32_t i = b->people->count - 1; Thing* const t = occupant(b, i); --i)
                if (!as<ShopOwner>(t)) t->die();
        } else if (!(health >= 1)) health = float(double(health) - kHeal);
        break;
    case BuildingState::Broken:
        if (!(health >= 0)) {
            health = 0;
            begin_and_announce(b, BuildingState::Wrecked);
            set_owner(b, 0);
        } else if (health > kHealed) begin_and_announce(b, BuildingState::Normal);
        else health = float(double(health) - kHeal);
        break;
    case BuildingState::Wrecked:                  // the repair waits until everybody but the shop owner has left
        if (const int32_t n = b->inside().contents.count; n != 0 && !(n == 1 && as<ShopOwner>(occupant(b, 0)))) health = 0;
        else if (health > kBurnt) begin_and_announce(b, BuildingState::Repair);
        else health = float(double(health) - kBurn);
        break;
    case BuildingState::Repair:
        health = float(double(health) - kRepair);
        if (!(health >= 1)) break;
        health = 1;
        info_of(b).money = prices().building_value(b->info->picture);
        b->info->status &= ~kDoorOpen;
        begin_and_announce(b, BuildingState::Normal);
        break;
    }
    return true;
}
bool hurt(Building* b, float health) {
    ThingInfo& i = *b->info;
    if (!(i.health > kBreaks)) return false;
    i.health = float(i.health - (1. - i.armour) * health);
    return !(i.health >= kBreaks);
}
bool kick_open(Building* b, float strength) {
    ThingInfo& i = *b->info;
    if (!(i.health > 0)) return false;
    i.health = float(i.health - (1. - i.armour) * strength);
    if (i.health > 0) return false;
    i.status |= kDoorOpen;
    return true;
}
void blow_up_safe(Building* b, Unit* robber) {
    constexpr uint32_t kIsRobber = 1u << 8;
    port::virtual_call<int32_t>(b, 97);           // the money burns
    robber->info->status |= kIsRobber;
    begin_and_announce(b, BuildingState::Wrecked);
}
void die(Warehouse* w) {
    die(static_cast<Thing*>(w));
    ShackInfo& s = w->store();
    s.ammo = s.dope = s.guns = s.molotovs = s.weapon_count = s.weapon_grade = 0;
}

// ---- money ----------------------------------------------------------------------------------------------
int32_t take_money(Building* b) { return std::exchange(info_of(b).money, 0); }
int32_t take_money(Pub* p) {
    constexpr int32_t kGlasses = 25;
    if (Player* const player = owner_of(p)) player->add(kPubs, -1);
    for_each_occupant<Supporter>(p, [](Supporter* s) { take_beer(s, kGlasses); });
    return take_money(static_cast<Building*>(p));
}
int32_t take_money(DopeHouse* h) {
    constexpr int32_t kForLeader = 20, kForMan = 2;
    for_each_occupant<HardCore>(h, [](HardCore* man) {
        if (Leader* const l = as<Leader>(man)) l->add_dope(kForLeader);
        else get_dope(man, kForMan);
    });
    return take_money(static_cast<Building*>(h));
}
int32_t take_money(SexShop* s) {
    for_each_occupant<HardCore>(s, have_pleasure);
    return take_money(static_cast<Building*>(s));
}
int32_t take_money(WeaponShop* s) {
    constexpr int32_t kAmmo = 3;
    for_each_occupant<HardCore>(s, [&](HardCore* man) {
        const UnitKind kind = UnitKind(man->info->picture);
        if (kind == UnitKind::Chick || kind == UnitKind::Suit) return;
        set_weapon(man, s->tech);
        if (kind == UnitKind::Hooligan || kind == UnitKind::Leader) man->unit().ammo += kAmmo;
    });
    return take_money(static_cast<Building*>(s));
}

// ---- doors ----------------------------------------------------------------------------------------------
bool admits(Building* b, Thing* t) {
    const BuildingState state = state_of(b);
    if (state == BuildingState::Repair) return false;
    if (b->info->building_kind == building_kind::kPublic) return has_room(b);
    const int32_t player = t->owner();
    if (player == 0) return has_room(b);
    if (state == BuildingState::Normal) {
        if (b->owner() != player && !t->is_police()) { // only where the player's men are already
            const Thing* const first = world()->thing(b->inside().content(0));
            if (!first || const_cast<Thing*>(first)->owner() != player) return false;
        }
    } else if (const int32_t owner = b->owner(); owner != 0 && owner != player) return false;
    return has_room(b);
}
bool admits(Bank* b, Thing* t) {
    if (!has_room(b)) return false;
    const int32_t player = t->owner();
    return player == 0 || player == kPolice || as<Suit>(t) || admits(static_cast<Building*>(b), t);
}
bool admits(Pub* p, Thing* t) {
    const BuildingState state = state_of(p);
    if (state == BuildingState::Normal && p->owner() == 0) return has_room(p);
    if (state != BuildingState::Broken && state != BuildingState::Wrecked) return admits(static_cast<Building*>(p), t);
    for (int32_t i = 0; Thing* const other = occupant(p, i); ++i)
        if (const int32_t player = other->owner(); player != 0 && player != t->owner()) return false;
    return has_room(p);
}
bool admits_customers(Building* b, Thing* t) {
    if (state_of(b) == BuildingState::Normal && b->owner() == 0) return has_room(b);
    return admits(b, t);
}
bool can_be_burgled(Building* b, Thing*) { return b->info->building_kind == building_kind::kHome && has_room(b); }
void take_in(Building* b, Unit* u) {
    if (b->owner() == 0) set_owner(b, u->owner());
    take_in(static_cast<ContainerThing*>(b), u);
}
void take_in(Pub* p, Unit* u) {
    if (const int32_t player = u->owner(); p->owner() != player && state_of(p) == BuildingState::Normal && p->owner() == 0) {
        set_owner(p, player);
        if (Player* const who = world()->player(player)) who->add(kPubs, 1);
    }
    take_in(static_cast<ContainerThing*>(p), u);
}
void let_out(Building* b, Unit* u) {
    let_out(static_cast<ContainerThing*>(b), u);
    const int32_t owner = b->owner();
    if (owner == 0 || owner != u->owner()) return;
    set_owner(b, 0);
    for (int32_t i = 0; Thing* const other = occupant(b, i); ++i)
        if (other->owner() == owner) {
            set_owner(b, owner);
            return;
        }
}

// ---- shops ----------------------------------------------------------------------------------------------
void hire(Pub* p, int32_t kind, Player* player) {
    if (p->owner() != player->number || state_of(p) != BuildingState::Normal) return;
    const int32_t price = prices().unit_price(kind);
    if (price > money(player) || !take_waiting(&info_of(p), kind)) return;
    buy(p, player, price);
    spawn_unit_inside(world(), kind, p->owner(), p);
}
void give_beer(Pub* p, int32_t glasses, Player* player) {
    constexpr int32_t kSupporter = int32_t(UnitKind::Supporter);
    if (p->owner() != player->number || state_of(p) != BuildingState::Normal) return;
    if (money(player) < glasses) {
        if (money(player) < 1) return;
        glasses = money(player);
    }
    player->pay(-glasses);
    PubInfo& i = info_of(p);
    i.money += glasses / 4;
    if (i.owner != 0) {                           // enough beer attracts supporters
        i.supporter_beer += glasses;
        while (prices().unit_price(kSupporter) <= i.supporter_beer) {
            i.supporter_beer -= prices().unit_price(kSupporter);
            spawn_unit_inside(world(), kSupporter, i.owner, p);
        }
    }
    for (int32_t k = 0; Thing* const t = occupant(p, k); ++k)
        if (Unit* const u = as<Unit>(t)) take_beer(u, glasses / p->people->count);
}
void sell_dope(DopeHouse* h, Leader* l, int32_t doses, Player* p) {
    constexpr int32_t kPrice = 100;
    if (is_inside(l, h) && buy(h, p, doses * kPrice)) l->add_dope(doses);
}
void sell_dope(DopeHouse* h, Unit* u, Player* p) {
    constexpr int32_t kPrice = 100;
    HardCore* const man = is_inside(u, h) ? as<HardCore>(u) : nullptr;
    if (man && buy(h, p, kPrice)) get_dope(man, 1);
}
void sell_pleasure(SexShop* s, Unit* u, Player* p) {
    constexpr int32_t kPrice = 25;
    HardCore* const man = is_inside(u, s) ? as<HardCore>(u) : nullptr;
    if (man && buy(s, p, kPrice)) have_pleasure(man);
}
void dress(Chick* c, int32_t clothes) {
    c->clothes = clothes;
    set_weapon(c, clothes);
    c->reserved_101 = clothes == 0 ? 2 : clothes == 1 ? 4 : 8;
}
void sell_whore(SexShop* s, Player* p, int32_t clothes) {
    const int32_t price = clothes == 0 ? 200 : clothes == 1 ? 500 : 1000;
    BuildingInfo& i = info_of(s);
    if (price > money(p) || !has_room(s) || i.suit_chick <= 0) return;
    Chick* const c = as<Chick>(spawn_unit_inside(world(), int32_t(UnitKind::Chick), p->number, s));
    if (c) dress(c, clothes);                     // the original crashes when the world is full
    --i.suit_chick;
    if (c) buy(s, p, price);
}
void Suit::begin_job() {
    job = 0;
    unit().ammo = 1;
    unit().health = unit().consciousness = 1;
}
void hire_suit(SuitHangout* h, Player* p) {
    constexpr int32_t kPrice = 5000;
    if (money(p) < kPrice) return;
    BuildingInfo& i = info_of(h);
    Suit* suit = nullptr;
    for (int32_t k = 0; !suit; ++k) {
        Thing* const t = occupant(h, k);
        if (!t) break;
        suit = as<Suit>(t);
    }
    if (suit) {                                   // one who has done his job works for the next player
        set_owner(suit, p->number);
        suit->employer = p->number;
        suit->begin_job();
        suit->set_plan(make_plan(plans::kLeave, i.number, 0, 0.8f, false));
    } else {
        if (!has_room(h) || i.suit_chick <= 0) return;
        suit = as<Suit>(spawn_unit_inside(world(), int32_t(UnitKind::Suit), p->number, h));
        --i.suit_chick;
        if (!suit) return;
    }
    buy(h, p, kPrice);
    suit->hangout = i.number;
}

// ---- the store ------------------------------------------------------------------------------------------
void hand_out_dope(Warehouse* w, Leader* l, int32_t doses) {
    if (is_inside(l, w)) l->add_dope(take(w->store().dope, doses));
    show_money(l);
}
void hand_out_dope(Warehouse* w, Unit* u) {
    if (HardCore* const man = is_inside(u, w) ? as<HardCore>(u) : nullptr; man && w->store().dope > 0) {
        --w->store().dope;
        get_dope(man, 1);
    }
    show_money(u);
}
void hand_out_weapon(Warehouse* w, Unit* u) {
    constexpr int32_t kAmmo = 3;
    ShackInfo& s = w->store();
    if (!is_inside(u, w) || u->unit().weapon > s.weapon_grade) return;
    switch (UnitKind(u->info->picture)) {
    case UnitKind::Rat: case UnitKind::Raver: case UnitKind::Biker: case UnitKind::Bulch:
        if (s.weapon_count <= 0) return;
        --s.weapon_count;
        break;
    case UnitKind::Leader:
        if (s.guns <= 0) return;
        --s.guns;
        u->unit().ammo = kAmmo;
        break;
    case UnitKind::Hooligan:
        if (s.molotovs <= 0) return;
        u->unit().ammo = take(s.molotovs, kAmmo);
        break;
    default: return;
    }
    set_weapon(u, s.weapon_grade);
    show_money(u);
}
void hand_out_ammo(Warehouse* w, Unit* u) {
    constexpr int32_t kShots = 6, kMolotovs = 3;
    if (!is_inside(u, w)) return;
    ShackInfo& s = w->store();
    const UnitKind kind = UnitKind(u->info->picture);
    if (kind == UnitKind::Leader) u->unit().ammo += take(s.ammo, kShots - u->unit().ammo);
    if (kind == UnitKind::Hooligan && s.weapon_grade <= u->unit().weapon && take(s.molotovs, kMolotovs - u->unit().ammo) > 0) {
        set_weapon(u, s.weapon_grade);
        u->unit().ammo = kMolotovs;               // even when there were fewer
    }
    show_money(u);
}

// ---- weapons --------------------------------------------------------------------------------------------
void set_tech(WeaponShop* s, int32_t tech) { s->tech = std::clamp(tech, 0, WeaponTable::kGrades - 1); }
void sell_weapon(WeaponShop* s, Unit* u, Player* p) {
    constexpr int32_t kAmmo = 3;
    if (!is_inside(u, s)) return;
    const int32_t picture = u->info->picture, grade = u->unit().weapon + 1;
    if (UnitKind(picture) == UnitKind::Chick || grade > s->tech) return;
    const Weapon* const w = world()->weapons->hit[picture % kUnitKinds][grade].get();
    if (w->uses_ammo && u->unit().ammo < kAmmo) u->unit().ammo = kAmmo; // fault of the original: also for those who cannot pay
    if (buy(s, p, w->price)) set_weapon(u, grade);
}
void sell_ammo(WeaponShop* s, Unit* u, Player* p) {
    constexpr int32_t kShots = 6, kShotPrice = 15, kMolotovs = 3;
    if (!is_inside(u, s)) return;
    const bool is_leader = as<Leader>(u);
    if (!is_leader && !as<Hooligan>(u)) return;
    UnitInfo& i = u->unit();
    const int32_t missing = (is_leader ? kShots : kMolotovs) - i.ammo;
    if (i.weapon == 0 || missing <= 0) return;
    const int32_t price = is_leader ? kShotPrice : world()->weapons->hit[int32_t(UnitKind::Hooligan)][i.weapon]->price / kMolotovs;
    if (buy(s, p, price * missing)) i.ammo = is_leader ? kShots : kMolotovs;
}

// ---- file -----------------------------------------------------------------------------------------------
namespace {
constexpr std::string_view kTech = "tech:";
int32_t& present_tech() {                         // of the shop that was loaded last
    static const addr variable = port::place("logix", 0x100b9e6c);
    return guest::ref<int32_t>(variable);
}
} // namespace
bool save_tech(WeaponShop* s, base::XIIIStream* stream) {
    write_label(stream, kTech);
    stream->write_integer(uint32_t(s->tech));
    return true;
}
bool load_tech(WeaponShop* s, base::XIIIStream* stream) { // older files have no such value
    if (!read_label(stream, kTech)) return true;
    stream->read_integer(&s->tech);
    present_tech() = s->tech;
    return true;
}
} // namespace hgn::logic
