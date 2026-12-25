#include "logic/objects.h"
#include "base/debug.h"
#include "base/stream.h"
#include "logic/classes.h"
#include "logic/combat.h"
#include "logic/create.h"
#include "logic/events.h"
#include "logic/info.h"
#include "logic/map.h"
#include "logic/record.h"
#include "logic/spawn.h"
#include "logic/things.h"
#include "logic/ways.h"
#include "logic/world.h"

namespace hgn::logic {
namespace {
constexpr int32_t kPolice = 3;
struct Cell { int8_t direction, x, y; };
template <size_t N> void cover(Thing* t, const Cell (&cells)[N]) {
    GroundMap* const g = construct(allocate<GroundMap>());
    t->info->ground = {guest::to_guest(g)};
    for (const Cell& c : cells) g->add(c.direction, c.x, c.y);
}
bool is_down(const Unit* u) {                     // dead or unconscious on the ground
    const int32_t move = move_number(u->info->action.get());
    return move == 18 || move == 15;
}
template <class F> void for_each_cell(const GroundMap* g, int32_t x, int32_t y, F f) {
    int32_t dx, dy;
    for (int32_t i = 0; g->point(0, i, dx, dy); ++i) f(x + dx, y + dy);
}
} // namespace

// ---- the cup --------------------------------------------------------------------------------------------
Cup* construct_cup(Cup* c, int32_t x, int32_t y) {
    construct_thing(c);
    c->info = {guest::to_guest(make_thing_info())};
    c->info->x = x;
    c->info->y = y;
    c->info->armour = 1;
    begin(c, 0);
    return c;
}
namespace {
void hold(Cup* c, Unit* u) {
    constexpr int32_t kTime = 12, kPoint = 1;
    if (!is_down(u)) {
        if (++c->possession < kTime) return;
        c->possession = 0;
        if (Player* const p = things_world()->player(u->owner())) p->add(Param::Score, kPoint);
        return;
    }
    u->info->status &= ~status::kHasCup;
    ThingInfo& i = *c->info;
    i.owner = 0;
    c->possession = 0;
    i.x = u->info->x;
    i.y = u->info->y;
    i.status |= status::kAlive;
    add_thing(things_map(), c);
    announce(c, c->move_at(0));
}
bool take_cup(Cup* c, Unit* u) {
    if (!u) return false;
    const int32_t player = u->owner();
    if (player == 0 || player == kPolice || is_down(u) || u->info->status & status::kArrested) return false;
    ThingInfo& i = *c->info;
    i.owner = u->info->number;
    u->info->status |= status::kHasCup;
    remove_thing(things_map(), c);
    i.x = i.y = -1;
    i.status &= ~status::kAlive;
    announce(c, c->move_at(0));
    return true;
}
} // namespace
void give_cup(Cup* c, int32_t number) {
    Unit* const u = as<Unit>(things_world()->thing(number));
    if (!u || u->owner() == 0 || u->owner() == kPolice) return;
    u->info->status |= status::kHasCup;
    if (Unit* const before = as<Unit>(things_world()->thing(c->info->owner))) before->info->status &= ~status::kHasCup;
    c->possession = 0;
    c->info->owner = number;
}
bool step(Cup* c) {                               // owner of its record: number of the unit that holds it
    static constexpr Cell kAround[] = {{0, -1, -1}, {0, 0, -1}, {0, 1, -1}, {0, -1, 0}, {0, 1, 0}, {0, -1, 1}, {0, 0, 1}, {0, 1, 1}};
    const ThingInfo& i = *c->info;
    if (i.owner != 0) {
        if (Unit* const u = as<Unit>(things_world()->thing(i.owner))) hold(c, u);
        return true;
    }
    for (const Cell& n : kAround)
        if (take_cup(c, as<Unit>(thing_at(things_world(), i.x + n.x, i.y + n.y)))) break;
    return true;
}

// ---- flowers --------------------------------------------------------------------------------------------
void cover_ground(FlowerBed* f) {
    base::destroy_object(f->info->ground.get());
    GroundMap* const g = construct(allocate<GroundMap>());
    f->info->ground = {guest::to_guest(g)};
    const char* const picture = picture_name(things_world(), f->info->picture);
    const auto is = [&](std::string_view name) { return picture && begins_with(picture, name); };
    if (is("Obst763_flowerfield")) {
        for (const Cell& c : {Cell{0, 2, 1}, {0, 1, 2}, {0, 2, 2}, {0, 3, 2}, {0, 2, 3}}) g->add(0, c.x, c.y);
    } else if (is("Obst776-flowerfield")) {
        g->add(0, 0, -1);
        g->add(0, 0, -2);
    } else if (is("Obst777-flowerfield")) {
        g->add(0, 0, -1);
    }
}
bool trample(FlowerBed* f, float) {
    f->info->health = 0;
    f->die();
    return true;
}
bool step(FlowerBed* f) {
    const ThingInfo& i = *f->info;
    if (!(i.status & status::kAlive)) return true;
    int32_t dx, dy;
    for (int32_t k = 1; i.ground->point(0, k, dx, dy); ++k)
        if (things_map()->strategy->thing(i.x + dx, i.y + dy)) return trample(f, 0);
    return true;
}

// ---- baricades and fences -------------------------------------------------------------------------------
void make_info(Baricade* b, int32_t move) {
    b->info = {guest::to_guest(make_thing_info())};
    begin(b, move);
    static constexpr Cell kCells[] = {{0, 1, 0}, {7, 0, -1}, {7, -1, 0}, {7, -1, 1}, {1, 0, -1}, {1, 1, 0}, {1, 1, 1}};
    cover(b, kCells);
    b->info->building_kind = 10;
}
bool step(Baricade* b) {
    enum { kFallForward = 10, kFallBack = 12 };
    Move* const m = static_cast<Move*>(b->info->action.get());
    for (const int32_t fall : {kFallForward, kFallBack}) {
        if (m->number != fall || b->info->step < uint8_t(m->duration(0, 0))) continue;
        b->set_z(-1);
        begin(b, fall + 1);
        announce(b, static_cast<Move*>(b->info->action.get()));
    }
    return step(static_cast<Thing*>(b));
}
namespace {
void open_border(int32_t border, bool open) { static_cast<Sectors*>(things_map()->strategy->sectors.get())->border(border)->set_open(SectorBorder::kWalk, open); }
} // namespace
void connect(Baricade* b, int32_t border) {
    b->border = border;
    open_border(border, b->cleaned);
}
void connect(Fence* f, int32_t border) {
    f->border = border;
    open_border(border, !(f->info->status & status::kAlive));
}
void open_or_close(Baricade* b, Unit* u) {
    if (b->border) open_border(b->border, !b->cleaned);
    if (b->cleaned) {
        b->set_z(0);
        add_thing(things_map(), b);
    } else remove_thing(things_map(), b);
    things_map()->finder->forget();
    b->cleaned = !b->cleaned;
    const bool forward = (u->info->direction & 7) == (b->info->direction & 7);
    begin(b, !b->cleaned ? 0 : forward ? 10 : 12);
    announce(b, static_cast<Move*>(b->info->action.get()));
}
bool save_border(Baricade* b, base::XIIIStream* s) {
    write_label(s, "border:");
    s->write_integer(uint32_t(b->border));
    return true;
}
bool load_border(Baricade* b, base::XIIIStream* s) {
    if (read_label(s, "border:")) s->read_integer(&b->border);
    return true;
}
void die(Fence* f) {
    if (f->border) open_border(f->border, true);
    f->info->health = 0;
    f->info->status &= ~status::kAlive;
    Move* const broken = static_cast<Move*>((*move_table(MoveTable::Things))[1]);
    if (f->move_at(1) == broken) {
        f->begin(broken);
        announce(f, broken);
    }
    unregister_thing(things_world(), f);
}

// ---- things that are pushed -----------------------------------------------------------------------------
namespace {
constexpr int32_t kFirstPush = 2;                 // the moves for the 8 directions begin here
bool push(Pushable* p, int32_t direction, int32_t picture, int32_t pusher) {
    Thing* const t = p->thing();
    Move* const m = t->move_at(kFirstPush + direction);
    p->steps = uint8_t(m->duration(picture, direction));
    p->pusher = pusher;
    const int32_t own = t->info->direction & 7;
    const int32_t x = t->info->x + m->step_x(own), y = t->info->y + m->step_y(own);
    if (!can_move(world(), t, x, y, uint8_t(own))) return false;
    t->begin(m);
    MoveStep* const s = fill_step(*allocate<MoveStep>(), p->thing(), m);
    notify::action(world(), p->thing()->info->number, s);
    guest::free(guest::to_guest(s));
    t->set_x(x);
    t->set_y(y);
    return true;
}
} // namespace
bool push(Pushable* p, Unit* u) { return p->steps == 0 && push(p, u->info->direction & 7, u->info->picture, u->info->number); }
bool push(Pushable* p, Car* tram) { return p->steps == 0 && tram->kind() == CarKind::Tram && push(p, tram->thing.info->direction & 7, 0, tram->number()); }
bool step(Pushable* p) {
    Thing* const t = p->thing();
    if (p->steps == 0 || --p->steps != 0) return true;
    p->pusher = 0;
    begin(t, t->info->status & status::kAlive ? 0 : 1);
    return true;
}
bool save(Pushable* p, base::XIIIStream* s) {
    if (!s->write_integer(uint32_t(p->steps))) return false;
    write_label(s, "push:");
    s->write_integer(uint32_t(p->pusher));
    return true;
}
bool load(Pushable* p, base::XIIIStream* s) {
    if (!s->read_integer(&p->steps)) return false;
    if (read_label(s, "push:")) s->read_integer(&p->pusher);
    return true;
}
void make_info(PushableThing* t, int32_t move) {
    t->info = {guest::to_guest(make_thing_info())};
    begin(t, move);
    static constexpr Cell kCells[] = {
        {0, 0, 0}, {0, -1, -1}, {0, -1, 0}, {0, 0, -1},
        {1, 1, 0}, {1, 0, -1}, {1, 0, 0}, {1, -1, 0}, {1, 0, 1}, {1, -1, 1}, {1, -2, 1}, {1, -1, 2},
        {2, 0, 0}, {2, -1, -1}, {2, -1, 0}, {2, 0, -1},
        {3, -1, 0}, {3, 0, -1}, {3, 0, 0}, {3, 1, 0}, {3, 0, 1}, {3, 1, 1}, {3, 2, 1}, {3, 1, 2},
        {4, 0, 0}, {4, -1, -1}, {4, -1, 0}, {4, 0, -1},
        {5, 1, 0}, {5, 0, -1}, {5, 0, 0}, {5, -1, 0}, {5, 0, 1}, {5, -1, 1}, {5, -2, 1}, {5, -1, 2},
        {6, 0, 0}, {6, -1, -1}, {6, -1, 0}, {6, 0, -1},
        {7, -1, 0}, {7, 0, -1}, {7, 0, 0}, {7, 1, 0}, {7, 0, 1}, {7, 1, 1}, {7, 2, 1}, {7, 1, 2}};
    cover(t, kCells);
    t->info->building_kind = 11;
}
bool step(PushableThing* t) { return step(static_cast<Thing*>(t)) && step(&t->pushable); }

// ---- fire and gas ---------------------------------------------------------------------------------------
namespace {
constexpr uint32_t kFireBit = 1 << 18, kGasBit = 1 << 19; // of a cell
void set_bit(KnowledgeMap* m, int32_t x, int32_t y, uint32_t bit, bool on, const char* message) {
    if (!m->contains(x, y)) {
        base::debug("HLKnowledgeMap::{}({},{},{}) -> invalid position\n", message, x, y, int32_t(on));
        return;
    }
    uint32_t& cell = m->cells.get()[y * m->width + x];
    cell = on ? cell | bit : cell & ~bit;
}
} // namespace
void set_gas(KnowledgeMap* m, int32_t x, int32_t y, bool on) { set_bit(m, x, y, kGasBit, on, "SetGas"); }
void set_fire(KnowledgeMap* m, int32_t x, int32_t y, bool on) { set_bit(m, x, y, kFireBit, on, "SetFire"); }
namespace {
void cover_circle(Ptr<GroundMap>& ground, int32_t radius) {
    base::destroy_object(ground.get());
    ground = {guest::to_guest(construct(allocate<GroundMap>()))};
    for (int32_t x = -radius; x <= radius; ++x)
        for (int32_t y = -radius; y <= radius; ++y)
            if (x * x + y * y < radius * radius) ground->add(0, x, y);
}
} // namespace
void set_radius(Fire* f, int32_t cells) { cover_circle(f->ground, cells); }
void set_radius(TearGas* g, int32_t cells) { cover_circle(g->ground, cells); }
void mark_gas(TearGas* g, Map* m, bool on) { for_each_cell(g->ground.get(), g->x, g->y, [&](int32_t x, int32_t y) { set_gas(m->strategy.get(), x, y, on); }); }
void mark_fire(Fire* f, Map* m, bool on) { for_each_cell(f->ground.get(), f->x, f->y, [&](int32_t x, int32_t y) { set_fire(m->strategy.get(), x, y, on); }); }
bool step(Fire* f, Logic*) { return ++f->time <= f->duration; } // the original looks up who stands there and does nothing with them
void place(TearGas* g, int32_t x, int32_t y) {
    g->x = x;
    g->y = y;
}
bool step(TearGas* g, Logic* l) {
    if (++g->time > g->duration) {
        mark_gas(g, l->map.get(), false);
        return false;
    }
    for_each_cell(g->ground.get(), g->x, g->y, [&](int32_t x, int32_t y) {
        Unit* const u = as<Unit>(thing_at(l, x, y));
        if (u && u->owner() != kPolice) port::virtual_call<void>(u, 130);
    });
    return true;
}

// ---- traffic --------------------------------------------------------------------------------------------
namespace {
constexpr int32_t kBetweenCars = 14;              // steps
void add(Traffic* t, Lane* l) {
    if (!t->lanes) t->lanes = make_objects<Lane>(true);
    base::Array& all = t->lanes->items;
    if (all.resize(all.count + 1, 4)) t->lanes->begin()[all.count - 1] = {guest::to_guest(l)};
}
} // namespace
template <> Traffic* construct_thing(Traffic* t) {
    base::construct_xiii_object(base::kLogic, t);
    initialize(t->waiting);
    t->table = table(Table::Traffic);
    t->lanes = make_objects<Lane>(true);
    // The road at the edge of the maps, to the left and to the right.
    for (const int32_t row : {0, 1, 2}) {
        static constexpr int32_t kEnd[] = {-1, 3, 7}, kLength[] = {56, 59, 63};
        add(t, construct_lane(allocate<Lane>(), 146 + row * 4, -3, 5, kEnd[row], 145, kLength[row]));
    }
    for (const auto& [x, end_y, length] : {std::array{16, 12, 202}, {20, 16, 198}, {24, 24, 194}}) add_lane(t, x, 146, 1, 150, end_y, length);
    return t;
}
void add_lane(Traffic* t, int32_t x, int32_t y, int32_t direction, int32_t end_x, int32_t end_y, int32_t length) {
    if (!t->lanes) t->lanes = make_objects<Lane>(true);
    add(t, construct_lane(allocate<Lane>(), x, y, direction, end_x, end_y, length));
}
void stop_traffic(Traffic* t, int32_t direction) {
    for (int32_t i = 0; i < t->lanes->size(); ++i)
        if (Lane* const l = (*t->lanes)[i]; l->direction == direction) l->pause = -1;
}
bool step(Traffic* t, Logic* world) {
    for (int32_t i = 0; i < t->lanes->size(); ++i) {
        Lane* const l = (*t->lanes)[i];
        if (l->pause < 0) continue;
        ++l->pause;
        if (l->cars.count > 0) {
            const int32_t first = l->cars[0], x = world->thing(first)->info->x;
            if (l->direction == 1 ? x > l->end_x : x < l->end_x) {
                t->waiting.append(first);
                l->cars.erase(0);
            }
        }
        if (l->pause > kBetweenCars && random().up_to(kBetweenCars) == 0) send_car(t, l, world);
    }
    return true;
}
namespace {
Car* new_car(Logic* world) {
    static constexpr const char* kNames[] = {"Vehicle030-Biker1", "Vehicle031-Biker2", "Vehicle032-BMWblue", "Vehicle033-BabyBenz", "Vehicle034-Jeep", "Vehicle035-Boxer", "Vehicle036-2CV", "Vehicle037-Trabant"};
    const base::GuestText name(kNames[random().up_to(int32_t(std::size(kNames)) - 1)]); // the listeners get it
    Car* const c = as<Car>(create_car(world, -1, -1, -1, 0, picture_number(world, name), name));
    c->thing.info->armour = 1;                    // the original crashes when the world is full
    return c;
}
} // namespace
void send_car(Traffic* t, Lane* l, Logic* world) {
    constexpr int32_t kReserve = 5, kBehindTheHill = -3, kRise = 38;
    l->pause = 0;
    Car* c = nullptr;
    if (t->waiting.count > kReserve) {
        const int32_t i = random().up_to(t->waiting.count - 1);
        c = as<Car>(world->thing(t->waiting[i]));
        t->waiting.erase(i);
    }
    if (!c) c = new_car(world);
    Unit* driver = c->driver ? as<Unit>(world->thing(c->driver->number())) : nullptr;
    if (!driver) {
        driver = as<Unit>(spawn_unit(world, -1, -1, -1, 0, picture_number(world, "InnocentDriver"), 0, 0));
        enter(world, driver->info.get(), c->thing.info.get());
    }
    l->cars.append(c->number());
    move_thing(world, c->thing.info.get(), l->x, l->y, 0, uint8_t(l->direction));
    event::set_height(world, c->number(), kBehindTheHill, uint32_t(l->length / 2));
    event::set_height(world, c->number(), 0, uint32_t((l->length + kRise) / 2));
    driver->set_plan(make_plan(plans::kGoto, l->end_x, l->end_y, 1, false));
}
bool save_lanes(Traffic* t, base::XIIIStream* s) {
    const int32_t count = t->lanes ? t->lanes->size() : 0;
    s->write_integer(uint32_t(count));
    for (int32_t i = 0; i < count; ++i) {
        const Lane& l = *(*t->lanes)[i];
        for (const int32_t v : {l.x, l.y, l.direction, l.end_x, l.end_y, l.length, l.pause, l.cars.count}) s->write_integer(uint32_t(v));
        for (int32_t k = 0; k < l.cars.count; ++k) s->write_integer(uint32_t(l.cars[k]));
    }
    return true;
}
bool load_lanes(Traffic* t, base::XIIIStream* s) {
    const port::Temporary<int32_t> count, cars;
    s->read_integer(&*count);
    if (*count == 0) {
        t->lanes = {};
        return true;
    }
    t->lanes = make_objects<Lane>(true);
    t->lanes->items.reserve(*count, 4);
    for (int32_t i = 0; i < *count; ++i) {
        Lane* const l = construct_lane(allocate<Lane>(), 0, 0, 0, 0, 0, 0);
        t->lanes->begin()[i] = {guest::to_guest(l)};
        for (int32_t* const v : {&l->x, &l->y, &l->direction, &l->end_x, &l->end_y, &l->length, &l->pause, &*cars}) s->read_integer(v);
        l->cars.set_count(*cars);
        for (int32_t k = 0; k < *cars; ++k) s->read_integer(&l->cars[k]);
    }
    return true;
}
bool save_waiting(Traffic* t, base::XIIIStream* s) {
    s->write_integer(uint32_t(t->waiting.count));
    for (int32_t i = 0; i < t->waiting.count; ++i) s->write_integer(uint32_t(t->waiting[i]));
    return true;
}
bool load_waiting(Traffic* t, base::XIIIStream* s) {
    const port::Temporary<int32_t> count;
    s->read_integer(&*count);
    t->waiting.set_count(*count);
    for (int32_t i = 0; i < *count; ++i) s->read_integer(&t->waiting[i]);
    return true;
}
} // namespace hgn::logic
