#include "logic/spawn.h"
#include "logic/things.h"
#include "logic/buildings.h"
#include "logic/combat.h"
#include "logic/create.h"
#include "logic/info.h"
#include "logic/objects.h"
#include "logic/player.h"
#include "logic/vehicles.h"
#include <algorithm>
#include <span>
#include <string_view>

namespace hgn::logic {
// ---- spawning -------------------------------------------------------------------------------------------
namespace {
bool begins(const char* name, std::string_view text) { return name && begins_with(name, text); }
bool begins_exactly(const char* name, std::string_view text) { return name && std::string_view(name).starts_with(text); } // only people: "owner" is no owner
Unit* make_of_kind(UnitKind kind) {
    switch (kind) {
    case UnitKind::Rat: return make<Rat>();
    case UnitKind::Raver: return make<Raver>();
    case UnitKind::Supporter: return make<Supporter>();
    case UnitKind::Suit: return make<Suit>();
    case UnitKind::Police: return make<Police>();
    case UnitKind::RiotSquad: return make<RiotOfficer>();
    case UnitKind::Biker: return make<Biker>();
    case UnitKind::Skin: return make<Unit>();
    case UnitKind::Bulch: return make<Bulch>();
    case UnitKind::Leader: return make<Leader>();
    case UnitKind::Chick: return make<Chick>();
    case UnitKind::Hooligan: return make<Hooligan>();
    default: return nullptr;                      // bystanders
    }
}
void begin_life(Unit* u, int32_t owner) {
    port::virtual_call<void>(u, 76, 0);           // its record; it stands
    port::virtual_call<void>(u, 73, owner);
}
Unit* begin_leader(int32_t owner, const char* name) {
    Leader* const leader = make<Leader>();
    begin_life(leader, owner);
    if (name) leader->leader().rename(name);
    return leader;
}
void take_number(Thing* t, int32_t number) {
    t->info->number = number;
    base::XIIINode::Own::set_id(t, number);
}
// Without a free number the thing is deleted again.
bool number(Logic* l, Thing* t) {
    if (const int32_t n = int32_t(free_number(l))) {
        take_number(t, n);
        return true;
    }
    t->delete_this();
    return false;
}
void put(Thing* t, int32_t x, int32_t y, int32_t z) {
    t->set_x(x);
    t->set_y(y);
    t->set_z(z);
}
void put_at(Thing* u, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture) {
    put(u, x, y, z);
    u->set_direction(direction);
    u->set_picture(picture);
}
void put_inside(Unit* u, ContainerThing* c, int32_t picture) {
    u->set_x(c->entrance_x());
    u->set_y(c->entrance_y());
    u->set_z(c->info->z);
    u->set_direction(0);
    u->set_picture(picture);
}
// Bystanders that look like these belong to the class of innocents but have the durations and weapons of others.
void take_picture_of_kind(const Logic* l, Unit* u, int32_t picture) {
    const char* const name = picture_name(l, picture);
    if (begins_exactly(name, "Innocent15-S")) u->set_picture(int32_t(UnitKind::Suit));
    if (begins_exactly(name, "Innocent16-C")) u->set_picture(int32_t(UnitKind::Chick));
}
void add_to_list(Logic* l, Thing* u) {
    ++l->thing_count;
    const int32_t number = u->info->number;
    if (l->things->size() < number + 1) l->things->items.reserve(number + 1, 4);
    l->things->begin()[number] = {guest::to_guest(u)};
}
void join(Logic* l, Unit* u, int32_t owner) {
    if (owner == 0) return;
    Player* p = l->player(owner);
    if (!p) p = add_player(l, owner);
    port::virtual_call<void>(p, 58, 1, u);
}
Unit* arrive_inside(Logic* l, Unit* u, int32_t owner, ContainerThing* c, int32_t picture) {
    c->enter(u);
    add_to_list(l, u);
    join(l, u, owner);
    notify::created(l, u->info.get(), picture_name(l, picture));
    notify::entered(l, u->info->number, c->info->number);
    u->set_plan(make_plan(plans::kSpawn, 0, 0, 0.3f, false));
    return u;
}
constexpr int32_t kLeaderPicture = int32_t(UnitKind::Leader);
constexpr const char* kUnnamed = "john smith";
} // namespace

Unit* spawn_unit(Logic* l, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, int32_t owner, int32_t group) {
    Unit* u;
    if (picture == kLeaderPicture) u = begin_leader(owner, kUnnamed);
    else if ((u = make_of_kind(UnitKind(picture)))) begin_life(u, owner);
    else {
        const char* const name = picture_name(l, picture);
        u = begins_exactly(name, "Owner") ? make<ShopOwner>() : begins_exactly(name, "InnocentDriver") ? make<InnocentDriver>() : make<Unit>();
        begin_life(u, 0);
    }
    if (!number(l, u)) return nullptr;
    put_at(u, x, y, z, direction, picture);
    take_picture_of_kind(l, u, picture);
    add_to_list(l, u);
    if (!u->container()) add_thing(l->map.get(), u);
    join(l, u, owner);
    if (owner != 0 && group != 0 && picture != kLeaderPicture) follow(l->player(owner), u, group);
    notify::created(l, u->info.get(), picture_name(l, picture));
    return u;
}
Unit* spawn_unit_inside(Logic* l, int32_t picture, int32_t owner, ContainerThing* c) {
    Unit* u;
    if (owner != 0 && picture == kLeaderPicture) u = begin_leader(owner, kUnnamed);
    else if (owner != 0 && (u = make_of_kind(UnitKind(picture)))) begin_life(u, owner);
    else {
        u = owner != 0 && begins_exactly(picture_name(l, picture), "Owner") ? make<ShopOwner>() : make<Unit>();
        begin_life(u, 0);
    }
    take_picture_of_kind(l, u, picture);          // fault of the original: put_inside overwrites it
    if (!number(l, u)) return nullptr;
    put_inside(u, c, picture);
    return arrive_inside(l, u, owner, c, picture);
}
Unit* spawn_leader(Logic* l, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, int32_t owner, const char* name) {
    Leader* const u = make<Leader>();
    port::virtual_call<void>(u, 76, 0);
    if (!number(l, u)) return nullptr;
    u->set_leader(0);
    put_at(u, x, y, z, direction, picture);
    port::virtual_call<void>(u, 73, owner);
    u->leader().rename(name);
    add_to_list(l, u);
    if (!u->container()) add_thing(l->map.get(), u);
    join(l, u, owner);
    notify::created(l, u->info.get(), picture_name(l, kLeaderPicture));
    return u;
}
Unit* spawn_leader_inside(Logic* l, const char* name, int32_t owner, ContainerThing* c) {
    Leader* const u = static_cast<Leader*>(begin_leader(owner, nullptr));
    if (!number(l, u)) return nullptr;
    u->set_leader(0);
    put_inside(u, c, kLeaderPicture);
    u->leader().rename(name);
    return arrive_inside(l, u, owner, c, kLeaderPicture);
}

// ---- things ---------------------------------------------------------------------------------------------
int32_t picture_number(Logic* l, const char* name) {
    constexpr int32_t kBytes = sizeof(base::Text);
    const port::Temporary<base::Text> wanted;
    wanted->construct();
    wanted->assign(name);
    int32_t place = -1;
    if (!l->names.find(&*wanted, l->names.data.get(), l->names.count, kBytes, &place)) {
        if (l->names.resize(l->names.count + 1, kBytes)) reinterpret_cast<base::Text*>(l->names.data.get())[l->names.count - 1].assign(*wanted);
        place = l->names.count - 1;
    }
    wanted->clear();
    return place;
}
namespace {
constexpr int32_t kMakeInfo = 76, kSetOwner = 73;
template <class T> T* begin_thing(T* t) {
    port::virtual_call<void>(t, kMakeInfo, 0);
    return t;
}
Thing* arrive(Logic* l, Thing* t, const char* name) {
    register_thing(l, t);
    notify::created(l, t->info.get(), name);
    return t;
}
} // namespace
Thing* create_store(Logic* l, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, const char* name) {
    Warehouse* const w = begin_thing(make<Warehouse>());
    w->info->building_kind = building_kind::kWarehouse;
    if (!number(l, w)) return nullptr;
    put_at(w, x, y, z, direction, picture);
    return arrive(l, w, name);
}
namespace {
template <class T> Building* begin_building(int32_t kind) {
    Building* const b = begin_thing(make<T>());
    b->info->building_kind = kind;
    return b;
}
Building* begin_building(const char* name) {
    namespace kind = building_kind;
    if (begins(name, "Public")) return begin_building<PublicBuilding>(kind::kPublic);
    if (begins(name, "Pub")) return begin_building<Pub>(kind::kPub);
    if (begins(name, "Weapon")) return begin_building<WeaponShop>(kind::kWeaponShop);
    if (begins(name, "Dope")) return begin_building<DopeHouse>(kind::kDopeHouse);
    if (begins(name, "Girls")) return begin_building<SexShop>(kind::kSexShop);
    if (begins(name, "Home")) return begin_building<Building>(kind::kHome);
    if (begins(name, "Hotel")) return begin_building<SuitHangout>(kind::kHangout);
    if (begins(name, "Bank")) return begin_building<Bank>(kind::kBank);
    if (constexpr std::string_view kPolice = "PDept"; begins(name, kPolice) && !name[kPolice.size()]) return begin_building<PoliceStation>(kind::kPoliceStation); // fault of the original: with anything behind it this is a shop
    Building* const shop = begin_building<Building>(kind::kShop);
    static_cast<BuildingInfo&>(*shop->info).money = 500;
    return shop;
}
} // namespace
Thing* create_building(Logic* l, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, const char* name) {
    constexpr int32_t kRoom = 50;
    Building* const b = begin_building(name);
    if (!number(l, b)) return nullptr;
    put(b, x, y, z);
    b->set_picture(picture);
    b->set_direction(direction);
    cover_ground(b);
    b->inside().most = kRoom;
    return arrive(l, b, name);
}
namespace {
Thing* begin_object(const char* name, uint8_t direction) {
    if (begins(name, "Push")) {                   // the last digit of the name is the direction
        Baricade* const b = begin_thing(make<Baricade>());
        if (const char last = std::string_view(name).back(); last >= '0' && last <= '9') b->info->direction = uint8_t(last - '0');
        return b;
    }
    Thing* t;
    if (begins(name, "Move")) t = make<PushableThing>();
    else if (begins(name, "Obst763_flowerfield") || begins(name, "Obst776-flowerfield") || begins(name, "Obst777-flowerfield")) t = make<FlowerBed>();
    else if (begins(name, "Obst773") || begins(name, "Obst774") || begins(name, "Obst775")) t = make<Fence>();
    else t = make<Thing>();
    begin_thing(t);
    if (begins(name, "Scene")) t->info->status |= status::kAnimated;
    if (begins(name, "Brick")) t->info->building_kind = building_kind::kBricks;
    t->set_direction(direction);
    return t;
}
} // namespace
Thing* create_object(Logic* l, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, const char* name) {
    constexpr int32_t kCoverGround = 77;
    Thing* const t = begin_object(name, direction);
    if (!number(l, t)) return nullptr;
    put(t, x, y, z);
    t->set_picture(picture);
    port::virtual_call<void>(t, kCoverGround);
    return arrive(l, t, name);
}

// ---- cars -----------------------------------------------------------------------------------------------
namespace {
Thing* create_train(Logic* l, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, const char* name) {
    Train* const c = make<Train>();
    ContainerThing* const t = begin_thing(&c->thing);
    set_kind(c, CarKind::Train);
    port::virtual_call<void>(t, kSetOwner, 1);
    if (!number(l, t)) return nullptr;
    put_at(t, x, y, z, direction, picture);
    register_thing(l, t);
    TrainConductor* const d = make<TrainConductor>(); // gets the number of the train and takes its place in the list
    begin_thing(&d->unit);
    take_number(&d->unit, t->info->number);
    d->take(c);
    register_thing(l, &d->unit);
    notify::created(l, t->info.get(), name);
    notify::created(l, d->unit.info.get(), name);
    return t;
}
struct CarName { std::string_view begin; CarKind kind; int32_t most; };
constexpr CarName kCarNames[] = {{"Vehicle022-Manta", CarKind::Manta, 5}, {"Vehicle023-Tram", CarKind::Tram, 40}, {"Vehicle020-mebus", CarKind::PoliceBus, 13}, {"Vehicle025-golf", CarKind::GolfCart, 13}},
    kBusNames[] = {{"Vehicle021-spelersbus", CarKind::TeamBus, 40}, {"Vehicle026", CarKind::Truck, 40}, {"Vehicle038-bus2", CarKind::Bus, 40}};
const CarName* find_name(std::span<const CarName> names, const char* name) {
    const auto found = std::ranges::find_if(names, [&](const CarName& n) { return begins(name, n.begin); });
    return found == names.end() ? nullptr : &*found;
}
} // namespace
Thing* create_car(Logic* l, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, const char* name) {
    if (begins(name, "TransTrain")) return create_train(l, x, y, z, direction, picture, name);
    Car* const c = begins(name, "Vehicle020-mebus") ? make<PoliceBus>() : make<Car>();
    ContainerThing* const t = begin_thing(&c->thing);
    if (!number(l, t)) return nullptr;
    put_at(t, x, y, z, direction, picture);
    const CarName* const bus = find_name(kBusNames, name);
    static constexpr CarName kOther{"", CarKind::Ordinary, 1};
    const CarName* const other = bus ? bus : find_name(kCarNames, name);
    const CarName& kind = other ? *other : kOther;
    set_kind(c, kind.kind);
    t->inside().most = kind.most;
    if (!bus) return arrive(l, t, name);

    register_thing(l, t);
    BusDriver* const d = make<BusDriver>();
    begin_thing(&d->thing);
    if (!number(l, &d->thing)) return nullptr;
    if (direction == 1) set_mode(d, 6);
    else if (direction == 3) set_mode(d, 7);
    else if (direction == 5 && kind.kind == CarKind::Truck) set_mode(d, 8);
    d->take(c);
    d->set_x(x);
    d->set_y(y);
    d->set_z(z);
    register_thing(l, &d->thing);
    remove_thing(l->map.get(), &d->thing);        // he is only on the bus
    notify::created(l, t->info.get(), name);
    notify::created(l, d->thing.info.get(), name);
    return t;
}

// ---- things of any kind ---------------------------------------------------------------------------------
Thing* create_cup(Logic* l, int32_t x, int32_t y, const char* name) {
    Cup* const c = construct_cup(allocate<Cup>(), x, y);
    l->cup = {guest::to_guest(static_cast<Thing*>(c))};
    if (!number(l, c)) {
        l->cup = {};
        return nullptr;
    }
    register_thing(l, c);
    c->set_picture(picture_number(l, name));
    notify::created(l, c->info.get(), name);
    return c;
}
namespace {
struct KindName { std::string_view name; UnitKind kind; };
constexpr KindName kKindNames[] = {{"Rat", UnitKind::Rat}, {"Raver", UnitKind::Raver}, {"Supporter", UnitKind::Supporter}, {"Suit", UnitKind::Suit}, {"Police", UnitKind::Police}, {"Riot", UnitKind::RiotSquad},
    {"Biker", UnitKind::Biker}, {"Skin", UnitKind::Skin}, {"Bulch", UnitKind::Bulch}, {"Leader", UnitKind::Leader}, {"Chick", UnitKind::Chick}, {"Hooligan", UnitKind::Hooligan}};
} // namespace
ThingInfo* create(Logic* l, const char* name, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner) {
    const auto is = [&](std::string_view text) { return begins(name, text); };
    const auto info = [](Thing* t) { return t ? t->info.get() : nullptr; }; // the original crashes when the world is full
    if (is("Unit")) {
        const auto kind = std::ranges::find_if(kKindNames, [&](const KindName& k) { return begins(name + 4, k.name); });
        const int32_t picture = kind != std::end(kKindNames) ? int32_t(kind->kind) : picture_number(l, name);
        if (picture == kLeaderPicture) return info(spawn_leader(l, x, y, z, direction, picture, owner, "bla"));
        return info(spawn_unit(l, x, y, z, direction, picture, owner, 0));
    }
    if (is("Cup")) return info(create_cup(l, x, y, name));
    const bool is_public = is("Public");
    const int32_t picture = picture_number(l, name);
    if (is("Innocent") || is("Owner")) return info(spawn_unit(l, x, y, z, direction, picture, owner, picture)); // the picture is no number of a group, but nobody looks
    if (!is_public && is("Pub")) {
        Thing* const pub = create_building(l, x, y, z, direction, picture, name);
        port::virtual_call<void>(pub, 40, name + 3); // its name
        return info(pub);
    }
    for (const std::string_view house : {"Public", "Shop", "Home", "Weapon", "Dope", "Girls", "PDept", "Hotel", "Bank"})
        if (is(house)) return info(create_building(l, x, y, z, direction, picture, name));
    if (is("Shack")) return info(create_store(l, x, y, z, direction, picture, name));
    if (is("Trans") || is("Vehicle")) return info(create_car(l, x, y, z, direction, picture, name));
    return info(create_object(l, x, y, z, direction, picture, name));
}
// The record alone, for the interface: it shows what a thing would be like.
ThingInfo* new_record(int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner, const char* name) {
    constexpr float kArmour = 0.9f;
    const auto is = [&](std::string_view text) { return begins(name, text); };
    const auto at_place = [&](ThingInfo* i) {
        i->x = x;
        i->y = y;
        i->z = z;
        i->direction = direction;
        i->owner = owner;
        return i;
    };
    if (is("Unit")) return at_place(begins(name + 4, "Leader") ? make_leader_info() : make_unit_info());
    if (is("Pub")) {
        PubInfo* const p = construct(allocate<PubInfo>());
        at_place(p);
        p->armour = kArmour;
        p->owner = 0;
        return p;
    }
    for (const std::string_view house : {"Shop", "Home", "Weapon", "Dope", "Girls", "SuitHangout"})
        if (is(house)) {
            BuildingInfo* const b = construct(allocate<BuildingInfo>());
            b->armour = kArmour;
            return at_place(b);
        }
    if (is("Vehicle")) {
        VehicleInfo* const v = make_vehicle_info();
        v->most = 7;
        v->armour = 0.32f;
        return at_place(v);
    }
    if (is("Shack")) return at_place(make_shack_info());
    return at_place(make_thing_info());
}
} // namespace hgn::logic
