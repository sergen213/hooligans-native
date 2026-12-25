// Units that can drive: bikers and the riot squad (HLUnitBiker, MEUnit). A driver steers the vehicle that he is inside of.
#include "logic/characters.h"
#include "logic/vehicles.h"
#include "logic/world.h"
#include <algorithm>
#include <bit>

namespace hgn::logic {
namespace {
constexpr int32_t kLeave = 10, kFirstDrive = 14;  // move of a car: ahead, and behind it the turns and the way back
constexpr int32_t kDrives = 7;                    // 0 = none, then in the order of those moves
enum class Way : uint8_t { Blocked, Free, Friends }; // Friends: units of the same owner, who are asked to go

int32_t number_of(const Thing* t) { return t->info->number; }
bool has(const Thing* t, uint32_t bits) { return t->info->status & bits; }

DriverPart& part(Biker* u) { return u->driver_part; }
DriverPart& part(RiotOfficer* u) { return u->driver_part; }
Action doing(Unit* u) { return Action(u->plan.current().action); }

// How well each drive leads to a place, by the direction where it lies: ahead, turn right, turn left, back, back right, back left.
struct Rates { float rate[kDrives - 1]; };
constexpr float kNever = 0;
Rates table_of(const Biker*, int32_t turn, bool) {
    constexpr float kRarely = 0.05f;
    constexpr Rates kTable[8] = {{1, 0.3f, 0.3f, 0, kRarely, kRarely}, {0.3f, 1, kRarely, kRarely, kRarely, kRarely}, {0.1f, 1, kRarely, kRarely, 0.3f, kRarely},
        {kRarely, 0.1f, kRarely, 0.3f, 1, kRarely}, {0, kRarely, kRarely, 0.7f, 1, 1}, {kRarely, kRarely, 0.1f, 0.3f, kRarely, 1}, {0.1f, kRarely, 1, kRarely, kRarely, 0.3f}, {0.3f, kRarely, 1, kRarely, kRarely, kRarely}};
    return kTable[turn];
}
Rates table_of(const RiotOfficer*, int32_t turn, bool near) {
    constexpr Rates kTable[8] = {{1, 0.3f, 0.3f, 0, kNever, kNever}, {0.3f, 1}, {0.3f, 1}, {0, 0.1f, 0, 0.3f, 1, 0.1f}, {0, 0, 0, 0.7f, 1, 1}, {0, 0, 0.1f, 0.3f, 0.1f, 1}, {0.3f, 0, 1}, {0.3f, 0, 1}};
    if (near && turn == 2) return {0.1f, 1, 0, 0, 0.3f, 0};
    if (near && turn == 6) return {0.1f, 0, 1, 0, 0, 0.3f};
    return kTable[turn];
}
template <class T> void rate_drives(T* u, float (&rates)[kDrives], int32_t x, int32_t y) {
    std::ranges::fill(rates, 0.f);
    const Car* const car = as<Car>(part(u).vehicle.get());
    if (!car) return;
    const ThingInfo& own = *u->info;
    const CarKind kind = car->kind();
    constexpr bool kIsBiker = std::is_same_v<T, Biker>;
    if (kind == CarKind::Manta || kind == CarKind::GolfCart || (!kIsBiker && kind == CarKind::PoliceBus)) {
        const Rates r = table_of(u, (direction_to(own.x, own.y, own.direction & 7, x, y) + 8) % 8, distance(own.x, own.y, x, y) < 4);
        std::ranges::copy(r.rate, rates + 1);
    } else if (kIsBiker && kind == CarKind::Tram) {
        if (std::abs(direction_to(own.x, own.y, own.direction & 7, x, y)) < 2) rates[1] = 1;
    }
}

// The place of the vehicle after a move.
struct Landing {
    Landing(Unit* u, int32_t number) {
        Move* const m = static_cast<Move*>(u->inside->move_at(number));
        const int32_t present = u->info->direction & 7;
        direction = (m->turn + present + 8) % 8;
        x = u->info->x + m->step_x(present);
        y = u->info->y + m->step_y(present);
        ground = u->inside->info->ground.get();
    }
    int32_t x, y, direction;
    const GroundMap* ground;
};
bool would_hit(const RiotOfficer* u, int32_t number, Unit*) {
    const Plan& p = const_cast<RiotOfficer*>(u)->plan.current();
    return Action(p.action) == Action::Attack && p.target == number;
}
bool would_hit(Biker* u, int32_t number, Unit*) { return runs_over(u, number); }
template <class T> Way look_ahead(T* u, int32_t move) {
    if constexpr (std::is_same_v<T, RiotOfficer>)
        if (u->inside && u->inside->info->z != 0) return Way::Free;
    const Landing to(u, move);
    const KnowledgeMap& cells = *things_map()->strategy;
    Way result = Way::Free;
    int32_t dx, dy;
    for (int32_t i = 0; to.ground->point(to.direction, i, dx, dy); ++i) {
        const int32_t x = to.x + dx, y = to.y + dy;
        if (cells.is_blocked(x, y) && !cells.is_blocked(u->info->x + dx, u->info->y + dy)) return Way::Blocked;
        const int32_t number = cells.thing(x, y);
        if (number == 0 || number == number_of(u->inside.get())) continue;
        Unit* const other = as<Unit>(things_world()->thing(number));
        if (!other) return Way::Blocked;
        if (would_hit(u, number, other)) continue;
        if (other->owner() != u->owner()) return Way::Blocked;
        result = Way::Friends;
    }
    return result;
}
// Asks everybody who is in the way to go.
template <class T> void sound_horn(T* u, int32_t move) {
    const Landing to(u, move);
    constexpr uint32_t kPleaseMove = 3;
    int32_t dx, dy;
    for (int32_t i = 0; to.ground->point(to.direction, i, dx, dy); ++i)
        if (const int32_t number = things_map()->strategy->thing(to.x + dx, to.y + dy)) alert(things_world(), part(u).number(), number, kPleaseMove, std::bit_cast<uint32_t>(0.8f));
}
template <class T> int32_t drive(T* u, int32_t x, int32_t y, int32_t near_enough) {
    const int32_t away = distance(x, y, u->info->x, u->info->y);
    if (away <= 1 || away <= near_enough) return kNoMove;
    float rates[kDrives];
    rate_drives(u, rates, x, y);
    NumberList best;                              // all of the same rate
    best.append(0);
    bool friends_in_way = false;
    for (int32_t i = 1; i < kDrives; ++i) {
        const Way way = look_ahead(u, kFirstDrive + i);
        if (rates[i] > rates[best[0]]) {
            if (way == Way::Blocked) continue;
            friends_in_way = way == Way::Friends;
            best.clear();
            best.append(i);
        } else if (same_number(rates[i], rates[best[0]])) {
            if (friends_in_way) {                 // fault of the original: takes blocked ones as well
                if (way == Way::Free) {
                    best.clear();
                    friends_in_way = false;
                }
                best.append(i);
            } else if (way == Way::Free) best.append(i);
        }
    }
    if (friends_in_way) {
        for (int32_t i = 0; i < best.count; ++i) sound_horn(u, best[i] + kFirstDrive);
        return 0;
    }
    if (best[0] == 0) return 0;
    int32_t& chosen = best[random().up_to(best.count - 1)];
    chosen += kFirstDrive;
    return chosen;
}
template <class T> int32_t walk_or(T* u, float motivation, int32_t x, int32_t y, bool fast, int32_t near_enough, uint32_t drive_slot) {
    if (u->unit().situation != Situation::InVehicle) return walk_towards(u, motivation, x, y, fast, 0);
    if (u->driver()->is_driving() && !has(u->inside.get(), status::kAlive)) return u->walk_out(motivation, number_of(u->inside.get()), fast);
    return port::virtual_call<int32_t>(u, drive_slot, motivation, x, y, uint32_t(fast), near_enough);
}
} // namespace

bool runs_over(Biker* u, int32_t number) {
    const Plan& p = u->plan.current();
    const bool attacks = Action(p.action) == Action::Attack;
    if (attacks && p.target == number) return true;
    Unit* const other = as<Unit>(things_world()->thing(number));
    if (!other) return false;
    if (attacks)
        if (Unit* const target = as<Unit>(things_world()->thing(p.target)); target && target->owner() == other->owner()) return true;
    const int32_t owner = other->owner();
    if (owner == u->owner()) return false;
    const float anger = u->unit().anger;
    return owner == kNobody ? anger > 0.2f : owner == kPoliceOwner ? anger > 0.5f : true;
}
void rate_drives_of(Biker* u, float* rates, int32_t x, int32_t y) { rate_drives(u, *reinterpret_cast<float (*)[kDrives]>(rates), x, y); }
void rate_drives_of(RiotOfficer* u, float* rates, int32_t x, int32_t y) { rate_drives(u, *reinterpret_cast<float (*)[kDrives]>(rates), x, y); }
int32_t look_ahead_of(Biker* u, int32_t move) { return int32_t(look_ahead(u, move)); }
int32_t look_ahead_of(RiotOfficer* u, int32_t move) { return int32_t(look_ahead(u, move)); }
int32_t sound_horn_of(Biker* u, int32_t move) { return sound_horn(u, move), 1; }
int32_t sound_horn_of(RiotOfficer* u, int32_t move) { return sound_horn(u, move), 1; }

int32_t drive_towards(Biker* u, float, int32_t x, int32_t y, bool, int32_t near_enough) { return drive(u, x, y, near_enough); }
int32_t drive_towards(RiotOfficer* u, float, int32_t x, int32_t y, bool, int32_t near_enough) { return drive(u, x, y, near_enough); }
int32_t walk_or_drive(Biker* u, float motivation, int32_t x, int32_t y, bool fast, int32_t near_enough) { return walk_or(u, motivation, x, y, fast, near_enough, 164); }
int32_t walk_or_drive(RiotOfficer* u, float motivation, int32_t x, int32_t y, bool fast, int32_t near_enough) { return walk_or(u, motivation, x, y, fast, near_enough, 168); }

uint8_t begin_drive(Brain* b, DriverPart* d, int32_t move) {
    if (!d->vehicle) return begin_move(b, move);
    const auto drive_vehicle = [d](int32_t m) { return port::virtual_call<uint8_t>(d->vehicle.get(), 2, m); };
    if (move == kLeave) {                         // stops first
        drive_vehicle(0);
        return begin_move(b, move);
    }
    Unit* const u = unit_of(b);
    u->begin(u->move_at(0));
    return drive_vehicle(move);
}
bool expand_enter_plan(Unit* u) {
    Plan& p = u->plan.current();
    Thing* const t = things_world()->thing(p.target);
    if (!t || !u->inside) return false;
    const int32_t from_x = u->info->x, from_y = u->info->y, x = t->entrance_x(), y = t->entrance_y();
    const bool found = plan_way(u, from_x, from_y, x, y, &p, 0);
    add_sub_plan(&p, make_plan(plans::kLeave, number_of(u->inside.get()), 0, p.motivation, p.fast));
    add_sub_plan(&p, make_plan(plans::kGotoThing, p.target, 0, p.motivation, p.fast));
    if (found) p.expandable = false;
    return found;
}
bool expand_biker_plan(Biker* u) {
    Plan& p = u->plan.current();
    const bool driving = u->driver_part.is_driving();
    if (doing(u) == Action::Enter && driving) expand_enter_plan(u);
    else if (doing(u) == Action::Hijack) {
        if (Thing* const t = things_world()->thing(p.target)) {
            if (driving) expand_enter_plan(u);
            else {
                const int32_t x = t->entrance_x(), y = t->entrance_y();
                if (!plan_way(u, u->info->x, u->info->y, x, y, &p, 0)) return false;
                p.expandable = false;
                return true;
            }
        }
    }
    if (driving && Action(p.action) == Action::Goto)
        if (Car* const car = as<Car>(u->driver_part.vehicle.get())) car->thing.info->status |= kDriving;
    return expand_hard_core_plan(u);
}
void give_up_biker_plan(Biker* u, Plan* p) {
    if (u->driver_part.is_driving() && (Action(p->action) == Action::Goto || Action(p->action) == Action::GotoThing))
        if (Car* const car = as<Car>(u->driver_part.vehicle.get())) car->thing.info->status &= ~kDriving;
    give_up_plan(u, p);
}
} // namespace hgn::logic
