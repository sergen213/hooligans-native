#include "logic/create.h"
#include "logic/info.h"
#include <algorithm>

namespace hgn::logic {
template <> Unit* construct_thing(Unit*);
template <> Brain* construct_thing(Brain*);
template <> Sectors* construct_thing(Sectors*);
namespace {
template <class T> T* finish(T* object, Table table_of_class) {
    object->table = table(table_of_class);
    return object;
}
template <class T> T* finish(T* unit, Table table_of_class, Table brain) {
    unit->brain.table = table(brain);
    return finish(unit, table_of_class);
}
void construct_object(GameObject* o) { base::construct_xiii_object(base::kLogic, o); }
Ptr<NodeList> make_list() { return {guest::to_guest(base::construct_xiii_list(base::kLogic, allocate<NodeList>()))}; }
} // namespace

// ---- things ---------------------------------------------------------------------------------------------
template <> Thing* construct_thing(Thing* t) {
    base::construct_xiii_node(base::kLogic, t);
    t->info = {};
    return finish(t, Table::Thing);
}
template <> ContainerThing* construct_thing(ContainerThing* t) {
    construct_thing<Thing>(t);
    initialize(t->waits);
    t->people = make_list();
    return finish(t, Table::ContainerThing);
}
template <> Warehouse* construct_thing(Warehouse* t) {
    construct_thing<ContainerThing>(t);
    return finish(t, Table::Warehouse);
}
template <> Building* construct_thing(Building* t) {
    construct_thing<ContainerThing>(t);
    initialize(t->wall_x);
    initialize(t->wall_y);
    t->attacker = 0;
    return finish(t, Table::Building);
}
template <> Bank* construct_thing(Bank* t) {
    construct_thing<Building>(t);
    return finish(t, Table::Bank);
}
template <> PublicBuilding* construct_thing(PublicBuilding* t) {
    construct_thing<Building>(t);
    return finish(t, Table::PublicBuilding);
}
template <> DopeHouse* construct_thing(DopeHouse* t) {
    construct_thing<Building>(t);
    t->reserved_8c = 0;
    return finish(t, Table::DopeHouse);
}
template <> SexShop* construct_thing(SexShop* t) {
    construct_thing<Building>(t);
    t->reserved_8c = 0;
    return finish(t, Table::SexShop);
}
template <> SuitHangout* construct_thing(SuitHangout* t) {
    construct_thing<Building>(t);
    t->suit = 0;
    return finish(t, Table::SuitHangout);
}
template <> WeaponShop* construct_thing(WeaponShop* t) {
    construct_thing<Building>(t);
    t->tech = 3;
    t->reserved_90 = 0;
    return finish(t, Table::WeaponShop);
}
template <> Pub* construct_thing(Pub* t) {
    construct_thing<Building>(t);
    t->rats = t->ravers = t->hooligans = t->bikers = t->skins = t->bulches = 0;
    return finish(t, Table::Pub);
}
template <> PoliceStation* construct_thing(PoliceStation* t) {
    construct_thing<Building>(t);
    t->jail.table = table(Table::PoliceStationJail);
    return finish(t, Table::PoliceStation);
}
template <> Baricade* construct_thing(Baricade* t) {
    construct_thing<Thing>(t);
    t->cleaned = false;
    t->border = 0;
    return finish(t, Table::Baricade);
}
template <> Fence* construct_thing(Fence* t) {
    construct_thing<Thing>(t);
    t->border = 0;
    return finish(t, Table::Fence);
}
template <> Cup* construct_thing(Cup* t) {
    construct_thing<Thing>(t);
    t->possession = 0;
    return finish(t, Table::Cup);
}
template <> FlowerBed* construct_thing(FlowerBed* t) {
    construct_thing<Thing>(t);
    return finish(t, Table::FlowerBed);
}
template <> Pushable* construct_thing(Pushable* p) {
    p->steps = 0;
    p->pusher = 0;
    return finish(p, Table::Pushable);
}
template <> PushableThing* construct_thing(PushableThing* t) {
    construct_thing<Thing>(t);
    construct_thing(&t->pushable);
    t->pushable.table = table(Table::PushableThingPart);
    return finish(t, Table::PushableThing);
}

// ---- vehicles -------------------------------------------------------------------------------------------
template <> DriverPart* construct_thing(DriverPart* d) {
    d->vehicle = {};
    return finish(d, Table::DriverPart);
}
template <> Vehicle* construct_thing(Vehicle* v) {
    v->driver = {};
    return finish(v, Table::Vehicle);
}
template <> PoliceContainer* construct_thing(PoliceContainer* c) { return finish(c, Table::PoliceContainer); }
namespace {
template <class T> T* finish_car(T* car, Table table_of_class, Table thing, Table pushable) {
    car->thing.table = table(thing);
    car->pushable.table = table(pushable);
    return finish(car, table_of_class);
}
} // namespace
template <> Car* construct_thing(Car* c) {
    construct_thing<Vehicle>(c);
    construct_thing(&c->thing);
    construct_thing(&c->pushable);
    return finish_car(c, Table::Car, Table::CarThing, Table::CarPushable);
}
template <> PoliceBus* construct_thing(PoliceBus* c) {
    construct_thing<Car>(c);
    c->jail.table = table(Table::PoliceBusJail);
    return finish_car(c, Table::PoliceBus, Table::PoliceBusThing, Table::PoliceBusPushable);
}
template <> Train* construct_thing(Train* c) {
    construct_thing<Car>(c);
    initialize(c->passengers);
    c->station = c->reserved_88 = 0;
    c->station_x = 87;
    return finish_car(c, Table::Train, Table::TrainThing, Table::TrainPushable);
}
template <> BusDriver* construct_thing(BusDriver* d) {
    construct_thing<DriverPart>(d);
    construct_thing(&d->thing);
    d->thing.table = table(Table::BusDriverThing);
    d->lock_time = d->mode = 0;
    return finish(d, Table::BusDriver);
}
template <> TrainConductor* construct_thing(TrainConductor* d) {
    construct_thing<DriverPart>(d);
    construct_thing(&d->unit);
    finish(&d->unit, Table::TrainConductorUnit, Table::TrainConductorBrain);
    d->station_x = 87;
    d->station_y = 0;
    d->station_time = 120;
    d->passed_station = false;
    d->lock_time = 0;
    return finish(d, Table::TrainConductor);
}
VehicleInfo* make_vehicle_info() {
    VehicleInfo* const v = allocate<VehicleInfo>();
    construct(static_cast<ContainerInfo*>(v));
    v->driver = 0;
    return finish(v, Table::VehicleInfo);
}

// ---- units ----------------------------------------------------------------------------------------------
template <> Brain* construct_thing(Brain* b) {
    constexpr uint32_t kNotices = 3;
    initialize(b->in_sight);
    initialize(b->unused);
    b->reserved_3d = 0;
    b->notices = {base::allocate(kNotices * sizeof(Notice))};
    b->wait = b->notice_count = 0;
    return finish(b, Table::Brain);
}
template <> Unit* construct_thing(Unit* u) {
    construct_thing<Thing>(u);
    construct_thing(&u->brain);
    construct(&u->plan);
    u->inside = {};
    u->goal_x = u->goal_y = 0;
    u->frustration = 0;
    std::ranges::fill(u->avoid, 0.f);
    std::ranges::fill(u->open, 0.f);
    u->move = {};
    return finish(u, Table::Unit, Table::UnitBrain);
}
template <> Supporter* construct_thing(Supporter* u) {
    construct_thing<Unit>(u);
    u->last_thrower = u->follow_leader = u->reserved_f5 = 0;
    return finish(u, Table::Supporter, Table::SupporterBrain);
}
template <> HardCore* construct_thing(HardCore* u) {
    construct_thing<Supporter>(u);
    u->already_there = false;
    return finish(u, Table::HardCore, Table::HardCoreBrain);
}
template <> Rat* construct_thing(Rat* u) {
    construct_thing<HardCore>(u);
    return finish(u, Table::Rat, Table::RatBrain);
}
template <> Leader* construct_thing(Leader* u) {
    construct_thing<HardCore>(u);
    return finish(u, Table::Leader, Table::LeaderBrain);
}
template <> Raver* construct_thing(Raver* u) {
    construct_thing<HardCore>(u);
    u->reserved_f9 = u->reserved_fd = 0;
    return finish(u, Table::Raver, Table::RaverBrain);
}
template <> Biker* construct_thing(Biker* u) {
    construct_thing<HardCore>(u);
    construct_thing(&u->driver_part);
    u->driver_part.table = table(Table::BikerDriver);
    return finish(u, Table::Biker, Table::BikerBrain);
}
template <> Bulch* construct_thing(Bulch* u) {
    construct_thing<HardCore>(u);
    u->reserved_f9 = u->reserved_fd = 10000;
    return finish(u, Table::Bulch, Table::BulchBrain);
}
template <> Chick* construct_thing(Chick* u) {
    construct_thing<HardCore>(u);
    u->clothes = u->reserved_fd = 0;
    u->reserved_101 = 8;
    return finish(u, Table::Chick, Table::ChickBrain);
}
template <> Hooligan* construct_thing(Hooligan* u) {
    construct_thing<HardCore>(u);
    u->reserved_f9 = false;
    return finish(u, Table::Hooligan, Table::HooliganBrain);
}
template <> Suit* construct_thing(Suit* u) {
    construct_thing<HardCore>(u);
    u->job = 0;
    u->hangout = u->employer = 0;
    return finish(u, Table::Suit, Table::SuitBrain);
}
template <> Police* construct_thing(Police* u) {
    construct_thing<Unit>(u);
    initialize(u->reserved_fd);
    u->crimes = u->worst_unit = 0;
    u->worst_value = u->threat = 0;
    return finish(u, Table::Police, Table::PoliceBrain);
}
template <> RiotOfficer* construct_thing(RiotOfficer* u) {
    construct_thing<Police>(u);
    construct_thing(&u->driver_part);
    u->driver_part.table = table(Table::RiotOfficerDriver);
    return finish(u, Table::RiotOfficer, Table::RiotOfficerBrain);
}
template <> ShopOwner* construct_thing(ShopOwner* u) {
    construct_thing<Unit>(u);
    initialize(u->attackers);
    u->shop = u->reserved_f1 = 0;
    return finish(u, Table::ShopOwner, Table::ShopOwnerBrain);
}
template <> InnocentDriver* construct_thing(InnocentDriver* u) {
    construct_thing<Unit>(u);
    construct_thing(&u->driver_part);
    u->driver_part.table = table(Table::InnocentDriverDriver);
    u->lock_time = 0;
    return finish(u, Table::InnocentDriver, Table::InnocentDriverBrain);
}

// ---- what spreads over the map --------------------------------------------------------------------------
template <> Fire* construct_thing(Fire* f) {
    construct_object(f);
    f->duration = 60;
    f->time = 0;
    f->ground = {};
    return finish(f, Table::Fire);
}
template <> TearGas* construct_thing(TearGas* g) {
    construct_object(g);
    g->duration = 125;
    g->time = 0;
    g->ground = {};
    return finish(g, Table::TearGas);
}
Lane* construct_lane(Lane* l, int32_t x, int32_t y, int32_t direction, int32_t end_x, int32_t end_y, int32_t length) {
    construct_object(l);
    initialize(l->cars);
    l->x = x;
    l->y = y;
    l->direction = direction;
    l->end_x = end_x;
    l->end_y = end_y;
    l->length = length;
    l->pause = 0;
    return finish(l, Table::Lane);
}

// ---- the map --------------------------------------------------------------------------------------------
template <> ThingSector* construct_thing(ThingSector* s) {
    construct_object(s);
    s->things = make_list();
    s->reserved_8 = s->reserved_c = s->reserved_10 = s->reserved_14 = 0;
    std::ranges::fill(s->reserved_18, 0u);
    std::ranges::fill(s->reserved_3d, 0u);
    s->reserved_3c = 0;
    return finish(s, Table::ThingSector);
}
template <> Map* construct_thing(Map* m) {
    construct_object(m);
    m->table = table(Table::Map);
    m->thing_sectors = 1;
    m->things = {base::allocate(sizeof(Ptr<ThingSector>))};
    *m->things = {};
    m->strategy = {};
    m->finder = {guest::to_guest(construct(kLogicWays, allocate<PathFinder>()))};
    return m;
}
template <> Vertex* construct_thing(Vertex* v) {
    construct_object(v);
    return finish(v, Table::Vertex);
}
template <> SectorBorder* construct_thing(SectorBorder* b) {
    construct_object(b);
    b->a = b->b = -1;
    b->left = b->right = {};
    b->open |= SectorBorder::kWalk | SectorBorder::kDrive | SectorBorder::kShoot | SectorBorder::kThrow; // the other bits keep what the memory held
    b->id = -1;
    return finish(b, Table::SectorBorder);
}
template <> Sector* construct_thing(Sector* s) {
    construct_object(s);
    initialize(s->things);
    s->borders = {};
    s->id = 0xff;
    return finish(s, Table::Sector);
}
template <> Sectors* construct_thing(Sectors* s) {
    construct_object(s);
    s->sectors = make_objects<Sector>(true);
    s->borders = make_objects<SectorBorder>(true);
    s->vertices = make_objects<Vertex>(true);
    for (const addr variable : {kLogicWays.sectors, kLogicWays.sectors + 4}) guest::ref<addr>(port::place(kLogicWays.name, variable)) = guest::to_guest(s);
    return finish(s, Table::Sectors);
}
template <> SectorPath* construct_thing(SectorPath* p) {
    construct_object(p);
    p->reserved_8 = p->reserved_c = 0;
    return finish(p, Table::SectorPath);
}
template <> KnowledgeMap* construct_thing(KnowledgeMap* m) {
    construct_object(m);
    m->cells = {};
    m->width = m->height = 0;
    m->sectors = {guest::to_guest(static_cast<GameObject*>(make<Sectors>()))};
    return finish(m, Table::KnowledgeMap);
}
} // namespace hgn::logic
