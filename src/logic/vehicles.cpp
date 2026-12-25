#include "logic/vehicles.h"
#include "base/debug.h"
#include "base/stream.h"
#include "logic/create.h"
#include "logic/info.h"
#include "logic/map.h"
#include "logic/moves.h"
#include "logic/objects.h"
#include "logic/spawn.h"
#include "logic/things.h"
#include "logic/world.h"
#include <string_view>

namespace hgn::logic {
namespace {
constexpr int32_t kPolice = 3, kDrive = 15, kTurnLeft = 17, kMoves = 21;
constexpr int32_t kNowhere = -10;                 // y of trains that are not on the map
int32_t& driver_number(Car* c) { return static_cast<VehicleInfo&>(*c->thing.info).driver; }
bool has_room(const ContainerThing* c) { return c->inside().contents.count < c->inside().most; }
bool is_wrecked(const ContainerThing* c) { return move_number(c->info->action.get()) == 1; }
int32_t steps_of(Move* m, int32_t picture, int32_t direction) { return uint8_t(m->duration(picture, direction)); }

// Moves the car and everybody inside.
void go(Car* c, const MoveStep& s, bool turns) {
    c->thing.set_x(s.x);
    c->thing.set_y(s.y);
    if (turns) c->thing.set_direction(uint8_t(s.direction));
}
void carry_people(Car* c, const MoveStep& s) {
    const int32_t dx = c->thing.inside().exit_x, dy = c->thing.inside().exit_y;
    for (int32_t i = 0; Thing* const t = occupant(&c->thing, i); ++i) {
        t->set_x(s.x + dx);
        t->set_y(s.y + dy);
        t->set_direction(uint8_t(s.direction));
    }
    if (!c->driver) return;
    c->driver->set_x(s.x + dx);
    c->driver->set_y(s.y + dy);
    port::virtual_call<void>(c->driver.get(), 7, uint32_t(uint8_t(s.direction)));
}
MoveStep* new_step(const Thing* t, Move* m) { return fill_step(*allocate<MoveStep>(), t, m); }
} // namespace

void take(DriverPart* d, Vehicle* v) {
    if (d->vehicle) d->vehicle->set_driver(nullptr);
    d->vehicle = {guest::to_guest(v)};
    if (v) v->set_driver(d);
}
void set_driver(Car* c, DriverPart* d) {
    c->driver = {guest::to_guest(d)};
    driver_number(c) = d ? d->number() : 0;
}

// ---- size -----------------------------------------------------------------------------------------------
namespace {
struct Cell { int8_t x, y; };
struct Column { int8_t x, bottom, top; };
constexpr Cell kCar[8][7] = {
    {{0, -1}, {0, -2}, {0, -3}, {1, 0}, {1, -1}, {1, -2}, {1, -3}},
    {{1, 1}, {1, 0}, {1, -1}, {2, -2}, {2, -1}, {2, 0}, {3, -1}},
    {{0, 1}, {1, 0}, {1, 1}, {2, 0}, {2, 1}, {3, 0}, {3, 1}},
    {{-1, 1}, {0, 1}, {0, 2}, {1, 1}, {1, 2}, {1, 3}, {2, 2}},
    {{-1, 0}, {-1, 1}, {-1, 2}, {-1, 3}, {0, 1}, {0, 2}, {0, 3}},
    {{-3, 1}, {-2, 0}, {-2, 1}, {-2, 2}, {-1, -1}, {-1, 0}, {-1, 1}},
    {{-3, -1}, {-3, 0}, {-2, -1}, {-2, 0}, {-1, -1}, {-1, 0}, {0, -1}},
    {{-2, -2}, {-1, -3}, {-1, -2}, {-1, -1}, {0, -2}, {0, -1}, {1, -1}},
};
constexpr Column kBus[] = {{1, 1, 1}, {0, 2, 0}, {-1, 3, -1}, {-2, 4, 0}, {-3, 5, 1}, {-4, 6, 2}, {-5, 7, 3}, {-6, 6, 4}, {-7, 5, 5}};
constexpr Column kTruck[] = {{1, -1, -1}, {0, 0, -2}, {-1, 1, -1}, {-2, 2, 0}, {-3, 3, 1}, {-4, 2, 2}};
void add_columns(GroundMap* g, int32_t direction, std::span<const Column> columns, int32_t side) {
    for (const Column& c : columns)
        for (int32_t y = c.bottom; y >= c.top; --y) g->add(direction, c.x * side, y);
}
} // namespace
void cover_ground(Car* c, CarKind kind) {
    if (kind == CarKind::PoliceBus) c->thing.info->armour = 0.6f;
    if (kind == CarKind::Train || kind == CarKind::Tram) return;
    GroundMap* const g = construct(allocate<GroundMap>());
    c->thing.info->ground = {guest::to_guest(g)};
    if (kind == CarKind::Truck) {
        add_columns(g, 5, kTruck, 1);
    } else if (kind == CarKind::TeamBus || kind == CarKind::Bus) { // only the directions in which the game has them drive
        add_columns(g, 5, kBus, 1);
        add_columns(g, 3, kBus, -1);
        add_columns(g, 1, kBus, 1);
        for (const int32_t direction : {0, 4, 2, 6, 7}) g->add(direction, 1, 1);
    } else {
        for (int32_t direction = 0; direction < 8; ++direction)
            for (const Cell& cell : kCar[direction]) g->add(direction, cell.x, cell.y);
    }
}
namespace {
void set_kind_bits(ThingInfo& i, CarKind kind) { i.status = (i.status & 0xf0ffffff) | uint32_t(kind) << 24; }
} // namespace
void set_kind(Car* c, CarKind kind) {
    set_kind_bits(*c->thing.info, kind);
    cover_ground(c, kind);
    if (kind == CarKind::Truck) set_kind_bits(*c->thing.info, CarKind::TeamBus);
}

// ---- driving --------------------------------------------------------------------------------------------
int32_t drive(Car* c, int32_t move) {
    ContainerThing& t = c->thing;
    if (!(t.info->status & status::kAlive) || move >= kMoves) return 1;
    if (move == 0 && move_number(t.info->action.get()) == 0) return 2;
    Move* m = t.move_at(move);
    if (!m->is_possible(reinterpret_cast<Unit*>(&t), things_world())) m = t.move_at(0);
    MoveStep* const s = new_step(&t, m);
    t.begin(m);
    notify::action(things_world(), c->number(), s);
    go(c, *s, true);
    if (move != 0) carry_people(c, *s);
    guest::free(guest::to_guest(s));
    return steps_of(m, t.info->picture, t.info->direction & 7);
}
int32_t drive(Train* c, int32_t move) {
    // The original makes this move when the first train needs it and changes it for each call.
    static const addr variable = port::place("logix", 0x100c1af0), made = port::place("logix", 0x100c1af4);
    Ptr<Move>& shared = guest::ref<Ptr<Move>>(variable);
    if (!(guest::ref<uint8_t>(made) & 1)) {
        guest::ref<uint8_t>(made) |= 1;
        shared = {guest::to_guest(construct(allocate<Move>(), moves::kRest))};
    }
    Move* const m = shared.get();
    m->number = move;
    if (move != 0 && move != kDrive) return 1;
    m->cells = move != 0;
    m->name.clear();
    m->name.append(move ? "roll" : "stop");
    std::memset(m->durations, move ? 6 : 1, sizeof m->durations);
    MoveStep* const s = new_step(&c->thing, m);
    c->thing.begin(m);
    notify::action(things_world(), c->number(), s);
    go(c, *s, false);
    if (move != 0) carry_people(c, *s);
    guest::free(guest::to_guest(s));
    return steps_of(m, 0, c->thing.info->direction & 7);
}
void begin_car_move(ContainerThing* t, Move* m) {
    constexpr int32_t kOrdinary = 0, kGolfCart = 1; // the durations of moves are for kinds of units; cars use the first two
    ThingInfo& i = *t->info;
    i.step = 0;
    i.action = {guest::to_guest(m)};
    if (steps_of(m, car_of(t)->kind() == CarKind::GolfCart ? kGolfCart : kOrdinary, i.direction & 7) == 1) i.step = -1;
}
namespace {
void drive_on(Car* c) { if (c->driver) port::virtual_call<void>(c->driver.get(), 0); }
} // namespace
bool step(ContainerThing* t) {
    Car* const c = car_of(t);
    const ThingInfo& i = *t->info;
    if (i.status & status::kAlive) drive_on(c);
    else if (Move* const m = static_cast<Move*>(i.action.get()); m->number >= kDrive && i.step >= steps_of(m, 0, i.direction & 7)) {
        Move* const wreck = begin(t, 1);
        const port::Temporary<MoveStep> s;
        fill_step(*s, t, wreck);
        notify::action(things_world(), c->number(), &*s);
    }
    return step(&c->pushable) && step(static_cast<Thing*>(t));
}
bool step_train(ContainerThing* t) {
    if (t->info->y > kNowhere) {
        Train* const c = static_cast<Train*>(car_of(t));
        drive_on(c);
        if (t->info->x == c->station_x && c->passengers.count) {
            const int32_t owner = t->owner();
            ContainerThing* const station = as<ContainerThing>(things_world()->thing(c->station));
            if (!station) {
                base::debug("HLTTrain::Propagate station not found\n");
                return step(static_cast<Thing*>(t));
            }
            for (int32_t i = c->passengers.count - 1; i >= 0; --i) {
                const int32_t kind = c->passengers[i];
                if (UnitKind(kind) == UnitKind::Leader) spawn_leader_inside(things_world(), "John Smith", owner, station);
                else spawn_unit_inside(things_world(), kind, owner, station);
                c->passengers.erase(i);
            }
        }
    }
    return step(static_cast<Thing*>(t));
}

void depart(Train* c) {                           // back to where it comes from
    constexpr int32_t kStartX = 33, kStartY = 127, kStationX = 87;
    c->thing.set_x(kStartX);
    c->thing.set_y(kStartY);
    TrainConductor* const d = static_cast<TrainConductor*>(c->driver.get());
    d->passed_station = false;
    d->station_x = kStationX;
    d->set_x(kStartX);
    d->set_y(kStartY);
    c->reserved_88 = 0;
    port::virtual_call<int32_t>(static_cast<Car*>(c), 2, 0);
}

// ---- records --------------------------------------------------------------------------------------------
void make_vehicle_record(ContainerThing* t, int32_t move) {
    t->info = {guest::to_guest(make_vehicle_info())};
    begin(t, move);
}
namespace {
// What the display calls the cars. The first one that fits counts.
struct CarName { std::string_view begin; CarKind kind; };
constexpr CarName kNames[] = {{"Vehicle020-mebus", CarKind::PoliceBus}, {"Vehicle021-speler", CarKind::TeamBus}, {"Vehicle038-bus2", CarKind::Bus}, {"Vehicle022-", CarKind::Manta},
    {"Vehicle023-", CarKind::Tram}, {"TransTrain", CarKind::Train}, {"Vehicle025-golf", CarKind::GolfCart}};
} // namespace
void after_loading_car(ContainerThing* t) {
    const std::string_view name = picture_name(things_world(), t->info->picture);
    CarKind kind = CarKind::Ordinary;
    for (const CarName& n : kNames)
        if (begins_with(name, n.begin)) {
            kind = n.kind;
            break;
        }
    set_kind_bits(*t->info, kind);
    after_loading(t);
    Car* const c = car_of(t);
    if (const int32_t number = driver_number(c))
        if (DriverPart* const d = things_world()->thing(number)->driver()) d->take(c);
}
bool load_car(ContainerThing* t, base::XIIIStream* s) {
    ContainerInfo& i = t->inside();
    switch (car_of(t)->kind()) {
    case CarKind::Manta: i.most = 7; break;
    case CarKind::PoliceBus: i.armour = 0.6f; i.most = 13; break;
    case CarKind::Train: case CarKind::Tram: i.most = 150; break;
    case CarKind::GolfCart: i.most = 5; break;
    case CarKind::TeamBus: i.exit_x = 0; i.exit_y = 2; break;
    default: break;
    }
    return load(&car_of(t)->pushable, s);
}
bool load_police_bus(ContainerThing* t, base::XIIIStream* s) {
    load_car(t, s);
    t->inside().most = 13;
    return true;
}
bool load_train(ContainerThing* t, base::XIIIStream* s) {
    t->info->direction = 1;
    t->set_x(140);
    t->set_y(kNowhere);
    t->set_z(2);
    return load_car(t, s);
}

// ---- doors ----------------------------------------------------------------------------------------------
bool may_leave_car(ContainerThing* t, Unit* u) {
    const Car* const c = car_of(t);
    return is_wrecked(t) || !c->driver || !(t->info->status & kDriving) || as<Unit>(c->driver.get()) == u || u->info->status & status::kArrested;
}
bool car_admits(ContainerThing* t, Thing* who) {
    if (is_wrecked(t)) return false;
    if (t->owner() == 0) return who->driver();
    return who->owner() == t->owner() && has_room(t);
}
bool police_bus_admits(ContainerThing* t, Thing* who) { return (who->owner() == kPolice || who->info->status & status::kArrested) && has_room(t); }
void enter_car(ContainerThing* t, Unit* u) {
    if (Car* const c = car_of(t); !c->driver && u->driver()) {
        DriverPart* const d = u->driver();
        c->driver = {guest::to_guest(d)};
        d->take(c);
        t->info->owner = u->owner();
    }
    take_in(t, u);
}
void enter_police_bus(ContainerThing* t, Unit* u) {
    if (u->owner() == kPolice) enter_car(t, u);
    else take_in(t, u);
}
void leave_car(ContainerThing* t, Unit* u) {
    let_out(t, u);
    Car* const c = car_of(t);
    if (DriverPart* const d = c->driver.get(); d && u->driver() == d) {
        d->take(nullptr);
        c->set_driver(nullptr);
        t->info->status &= ~kDriving;
        for (int32_t i = 0; const int32_t number = occupant_number(t, i); ++i)
            if (DriverPart* const next = things_world()->thing(number)->driver()) {
                c->driver = {guest::to_guest(next)};
                next->take(c);
                break;
            }
    }
    if (t->people->count == 0) t->info->owner = 0;
}
bool push_car(Pushable* p, Unit* u) {
    const auto* const c = reinterpret_cast<Car*>(reinterpret_cast<uint8_t*>(p) - offsetof(Car, pushable));
    return c->thing.people->count == 0 && push(p, u);
}

// ---- buses ----------------------------------------------------------------------------------------------
namespace {
enum BusMode : int32_t { kArrive, kTurn1, kDown, kTurn2, kUp, kStopped, kPath6, kPath7, kTruckPath }; // BusDriver::mode: a part of the way over the map
} // namespace
void step(BusDriver* d) {
    if (d->lock_time > 0) --d->lock_time;
    Vehicle* const v = d->vehicle.get();
    const auto drive = [&](int32_t move) { return port::virtual_call<int32_t>(v, 2, move); };
    if (d->mode == kStopped) {
        drive(0);
        return;
    }
    if (d->lock_time > 0) return;
    const ThingInfo& i = *d->thing.info;
    const auto turn = [&](BusMode next) {
        d->lock_time = drive(kTurnLeft);
        d->mode = next;
    };
    const auto stop_when = [&](bool there) {
        if (!there) return false;
        static_cast<Car*>(v)->thing.info->status &= ~kDriving;
        d->mode = kStopped;
        return true;
    };
    switch (d->mode) {
    case kArrive: if (i.x < -16) turn(kTurn1); break;
    case kTurn1: turn(kDown); break;
    case kDown: if (i.y > 121) turn(kTurn2); break;
    case kTurn2: turn(kUp); break;
    case kUp: if (stop_when(i.y < 42)) return; break;
    case kPath6: if (stop_when(i.y < 19)) return; break;
    case kPath7: if (stop_when(i.x > 140)) return; break;
    case kTruckPath: if (stop_when(i.y > 10)) return; break;
    default: break;
    }
    d->lock_time = drive(way_is_free(d, kDrive) ? kDrive : 0);
}
void take(BusDriver* d, Vehicle* v) {
    take(static_cast<DriverPart*>(d), v);
    port::virtual_call<int32_t>(v, 2, 0);
}
bool way_is_free(BusDriver* d, int32_t move) {
    const ContainerThing* const bus = as<ContainerThing>(d->vehicle.get());
    if (!bus) return false;
    Move* const m = static_cast<Car*>(d->vehicle.get())->thing.move_at(move);
    const int32_t direction = d->thing.info->direction & 7, turned = (m->turn + 8 + direction) % 8;
    const int32_t x = bus->info->x + m->step_x(direction), y = bus->info->y + m->step_y(direction);
    const KnowledgeMap& cells = *things_map()->strategy;
    const GroundMap& ground = *things_world()->thing(d->vehicle->number())->info->ground;
    int32_t dx, dy;
    for (int32_t i = 0; ground.point(turned, i, dx, dy); ++i) {
        if (cells.cell(x + dx, y + dy) & KnowledgeMap::kBlocked) return false; // outside of the map nothing is in the way
        const int32_t other = cells.thing(x + dx, y + dy);
        if (other && other != d->vehicle->number() && d->mode != kTruckPath) return false;
    }
    return true;
}
void after_loading_driver(Thing* t) {
    after_loading(t);
    remove_thing(things_map(), t);
}

void step(InnocentDriver* u) {
    if (u->lock_time == 0) u->lock_time = port::virtual_call<int32_t>(u->driver_part.vehicle.get(), 2, kDrive);
    --u->lock_time;
}
void set_mode(BusDriver* d, int32_t mode) { d->mode = mode % 9; }

// ---- trains ---------------------------------------------------------------------------------------------
void step(TrainConductor* d) {
    constexpr int32_t kWait = 10;
    if (d->lock_time > 0) {
        --d->lock_time;
        return;
    }
    const ThingInfo& i = *d->unit.info;
    if (i.y <= kNowhere) {
        d->lock_time = kWait;
        return;
    }
    Vehicle* const v = d->vehicle.get();
    if (i.x == d->station_x) {
        Car* const c = as<Car>(v);
        if (!d->passed_station) {
            if (c) c->thing.info->status &= ~kDriving;
            port::virtual_call<int32_t>(v, 2, 0);
            d->passed_station = true;
            d->lock_time = d->station_time;
            return;
        }
        if (c) c->thing.info->status |= kDriving;
    }
    d->lock_time = port::virtual_call<int32_t>(v, 2, kDrive) - 1;
}
} // namespace hgn::logic
