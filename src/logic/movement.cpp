// How units walk: each function answers with the number of the move that the unit begins next.
#include "logic/units.h"
#include "logic/world.h"
#include <bit>
#include <cmath>

namespace hgn::logic {
namespace {
constexpr int32_t kNotNow = 0, kSlowly = 2, kFast = 3, kTurnRight = 5, kTurnLeft = 6;
constexpr uint32_t kPleaseMove = 3;               // kind of a notice

int32_t direction_of(const Thing* t) { return t->info->direction & 7; }
double fraction() { return random().fraction(); }
bool is_driving(Unit* u) {
    DriverPart* const d = u->driver();
    return d && d->is_driving();
}
int32_t about_turn(double chance) { return chance > 0.5 ? kTurnRight : kTurnLeft; }
// The first step into a direction: turn, or walk.
int32_t turn_or(int32_t turn, int32_t walk, double chance) {
    if (turn == 4) return about_turn(chance);
    return turn > 0 ? kTurnRight : turn < 0 ? kTurnLeft : walk;
}
int32_t walk(bool fast) { return fast ? kFast : kSlowly; }

// Looks to both sides of a direction in turn: 0, 1, -2, 3, -4 from the last one.
class Fan {
public:
    explicit Fan(int32_t direction) : m_direction(direction) {}
    bool next() {
        if (m_step >= 5) return false;
        m_direction = (m_direction + 8 + (m_step % 2 ? m_step : -m_step)) % 8;
        ++m_step;
        return true;
    }
    int32_t direction() const { return m_direction; }

private:
    int32_t m_direction, m_step = 0;
};
// Asks people who stand around to go away, at most 3; returns how many.
int32_t ask_to_move(const Unit* u, int32_t direction, int32_t turned, float motivation) {
    int32_t asked = 0;
    for (Fan fan(direction); asked < 3 && fan.next();) {
        const int32_t d = (fan.direction() + turned) % 8;
        const Unit* const other = as<Unit>(thing_at(things_world(), u->info->x + kStepX[d], u->info->y + kStepY[d]));
        if (!other || move_number(other->info->action.get()) != 0) continue;
        alert(things_world(), u->info->number, other->info->number, kPleaseMove, std::bit_cast<uint32_t>(motivation));
        ++asked;
    }
    return asked;
}
} // namespace

// ---- what is around -------------------------------------------------------------------------------------
void nearest_cell(Thing* t, int32_t from_x, int32_t from_y, int32_t* x, int32_t* y) {
    const ThingInfo& info = *t->info;
    if (!info.ground) {
        *x = t->entrance_x();
        *y = t->entrance_y();
        return;
    }
    *x = info.x;
    *y = info.y;
    const int32_t dx = from_x - info.x, dy = from_y - info.y, direction = info.direction & 7;
    constexpr int32_t kFar = 15;
    int32_t least = kFar, cx = 0, cy = 0;
    NumberList best;
    for (int32_t i = 0; info.ground->point(direction, i, cx, cy); ++i) {
        const int32_t d = distance(dx, dy, cx, cy);
        if (d > least) continue;
        if (d < least) best.clear();
        least = d;
        best.append(i);
    }
    if (least == kFar || !info.ground->point(direction, best[0], cx, cy)) return;
    if (best.count == 3) {                        // fault of the original: half of the sum of three, not a third
        int32_t sum_x = cx - dx, sum_y = cy - dy;
        for (int32_t i = 1; i < 3; ++i) {
            info.ground->point(direction, best[i], cx, cy);
            sum_x += cx - dx;
            sum_y += cy - dy;
        }
        *x += sum_x / 2 + dx;
        *y += sum_y / 2 + dy;
        return;
    }
    info.ground->point(direction, best[random().up_to(best.count - 1)], cx, cy);
    *x += cx;
    *y += cy;
}
int32_t distance_to_thing(int32_t number, int32_t x, int32_t y) {
    if (number >= kNoThing) return 1;
    Thing* const t = things_world()->thing(number);
    if (!t) return 1;                             // the original crashes here
    int32_t cx, cy;
    nearest_cell(t, x, y, &cx, &cy);
    return distance(x, y, cx, cy);
}
int32_t direction_to_thing(int32_t number, int32_t x, int32_t y, uint8_t direction) {
    if (number >= kNoThing) {
        const uint8_t d = uint8_t(number - direction + 16);
        return d > 4 ? uint8_t(d - 8) : d;
    }
    Thing* const t = things_world()->thing(number);
    if (!t) return 0;                             // the original crashes here
    int32_t cx, cy;
    nearest_cell(t, x, y, &cx, &cy);
    return direction_to(x, y, direction, cx, cy);
}
void look_around(Unit* u) {
    const Situation s = u->unit().situation;
    Thing* const place = s == Situation::LeftFoot || s == Situation::RightFoot ? static_cast<Thing*>(u)
        : s >= Situation::InVehicle && s <= Situation::Eight                   ? u->inside.get()
                                                                               : nullptr;
    for (int32_t d = 0; d < 8; ++d) {
        const int32_t n = !place ? kNoThing
            : s == Situation::InVehicle ? neighbour_of_vehicle(things_map(), u->inside.get(), kStepX[d], kStepY[d])
                                        : neighbour(things_map(), place, kStepX[d], kStepY[d]);
        u->open[d] = n ? 0.f : 1.f;
    }
}
double balance_around(Unit* u, int32_t dx, int32_t dy) {
    float sum = 0;
    for (int32_t x = -1; x < 2; ++x)
        for (int32_t y = -1; y < 2; ++y) {
            const int32_t n = neighbour(things_map(), u, x + dx, y + dy);
            if (n == 0 || n == u->info->number) continue;
            Thing* const t = things_world()->thing(n);
            constexpr int32_t kLying = 18;
            if (!t || (as<Unit>(t) && move_number(t->info->action.get()) == kLying)) continue;
            const int32_t owner = t->owner();
            if (owner == 0) continue;
            const bool friendly = owner == u->owner();
            const double strength = port::virtual_call<double>(t, 64);
            sum = float(friendly ? strength + sum : sum - strength);
        }
    return sum;
}
void rate_directions(const Unit* u, float* rates, int32_t to_x, int32_t to_y) {
    const int32_t x = u->info->x, y = u->info->y;
    if (distance(x, y, to_x, to_y) < 4) {
        float least = 2000;
        for (int32_t d = 0; d < 8; ++d) {
            rates[d] = float(distance(x + kStepX[d], y + kStepY[d], to_x, to_y));
            if (rates[d] < least) least = rates[d];
        }
        for (int32_t d = 0; d < 8; ++d) rates[d] = rates[d] == 0 ? 1.f : float(double(least) / rates[d]);
        return;
    }
    const int32_t wanted = direction_to(x, y, 0, to_x, to_y);
    for (int32_t d = 0; d < 8; ++d) {
        int32_t turn = d - wanted;
        if (turn > 4) turn -= 8;
        if (turn < -4) turn += 8;
        turn = std::abs(turn);
        rates[d] = turn > 3 ? 0.f : float(1.0 / (turn + 1.0));
    }
}

// ---- steps ----------------------------------------------------------------------------------------------
namespace {
constexpr int32_t kGoOn = -1;
// Before walking a unit has to get out of what it is in; kGoOn: it is outside, or drives.
int32_t get_out(Unit* u, float motivation, bool fast) {
    const Situation s = u->unit().situation;
    if (s == Situation::LeftFoot || s == Situation::RightFoot || (s == Situation::InVehicle && is_driving(u))) return kGoOn;
    if (!u->inside) return kNoMove;               // in a vehicle the original crashes here
    if (s != Situation::InVehicle) return u->walk_out(motivation, u->inside->info->number, false);
    if (const Car* const car = as<Car>(u->inside.get()); car && car->driver) {
        const int32_t number = port::virtual_call<int32_t>(car->driver.get(), 3);
        if (Unit* const driver = as<Unit>(things_world()->thing(number)); driver && same_task(&driver->plan.current(), &u->plan.current())) return kNoMove;
    }
    return u->walk_out(motivation, u->inside->info->number, fast);
}
} // namespace
int32_t walk_towards(Unit* u, float motivation, int32_t x, int32_t y, bool fast, int32_t near_enough) {
    if (x == u->info->x && y == u->info->y) return kNoMove;
    if (const int32_t move = get_out(u, motivation, fast); move != kGoOn) return move;
    const double chance = fraction();
    const int32_t from_x = u->info->x, from_y = u->info->y, away = distance(x, y, from_x, from_y), wanted = direction_to(from_x, from_y, 0, x, y);
    if (away == 1 && (number_at(things_map(), x, y) != 0 || things_map()->strategy->is_blocked(x, y))) // turns to it
        return turn_or(turn_between(direction_of(u), wanted), kNoMove, chance);
    if (away < 1 || away <= near_enough) return kNoMove;

    float rates[8];
    rate_directions(u, rates, x, y);
    double worth[8];
    for (int32_t d = 0; d < 8; ++d) worth[d] = double(u->open[d]) * rates[d];
    int32_t best = 0, same = 0;
    for (int32_t d = 1; d < 8; ++d) {
        if (worth[d] > worth[best]) best = d;
        else if (worth[d] == worth[best]) same = d;
    }
    if (worth[best] < double(0.4f) && motivation > 0.3f && (ask_to_move(u, wanted, 0, motivation) > 0 || worth[best] == 0)) return kNotNow;
    if (worth[best] == worth[same] && fraction() > 0.5) best = same;
    return turn_or(turn_between(direction_of(u), best), walk(fast), chance);
}
int32_t walk_to_thing(Unit* u, float motivation, int32_t number, bool fast) {
    Thing* const t = things_world()->thing(number);
    if (!t) return kNoMove;
    int32_t x = t->entrance_x(), y = t->entrance_y();
    if (distance(x, y, u->info->x, u->info->y) < 9) nearest_cell(t, u->info->x, u->info->y, &x, &y);
    u->goal_x = x;
    u->goal_y = y;
    return u->walk_towards(motivation, x, y, fast, 0);
}
int32_t flee_from(Unit* u, float motivation, int32_t number, bool fast) {
    return distance_to_thing(number, u->info->x, u->info->y) < 3 ? u->dodge(motivation, number, fast) : u->walk_away(motivation, number, fast);
}
int32_t walk_in(Unit* u, float motivation, int32_t number, bool fast) {
    if (u->inside && u->inside->info->number == number) return kNoMove;
    ContainerThing* const c = as<ContainerThing>(things_world()->thing(number));
    if (!c) return kNoMove;
    int32_t x = c->entrance_x(), y = c->entrance_y();
    if (Car* const car = as<Car>(c)) {
        const CarKind k = car->kind();
        if (k == CarKind::Manta || k == CarKind::PoliceBus || k == CarKind::GolfCart) nearest_cell(&car->thing, u->info->x, u->info->y, &x, &y);
    } else if (!things_map()->strategy->is_entrance(x, y)) return kNoMove;
    constexpr int32_t kEnter = 9;
    const int32_t move = u->walk_towards(motivation, x, y, fast, 0);
    return move == kNoMove ? kEnter : move;
}
int32_t walk_out(Unit* u, float motivation, int32_t number, bool) {
    if (!u->inside || u->inside->info->number != number) return kNoMove;
    if (u->unit().situation == Situation::InVehicle)
        if (const int32_t driving = move_number(u->inside->info->action.get()); driving != 0 && driving != 1) return kNotNow;
    int32_t best = 0;
    for (int32_t d = 1; d < 8; ++d)
        if (u->open[d] > u->open[best]) best = d;
    if (u->open[best] != 0) {
        constexpr int32_t kLeave = 10;
        u->set_direction(uint8_t(best));
        return kLeave;
    }
    const int32_t first = random().up_to(7);      // everything is full: asks one to move
    for (int32_t i = 0; i < 8; ++i) {
        const int32_t d = (i + first) % 8;
        const Unit* const other = as<Unit>(thing_at(things_world(), u->info->x + kStepX[d], u->info->y + kStepY[d]));
        if (!other) continue;
        alert(things_world(), u->info->number, other->info->number, kPleaseMove, std::bit_cast<uint32_t>(motivation));
        break;
    }
    return kNotNow;
}
int32_t step_aside(Unit* u, float motivation, int32_t for_x, int32_t for_y) {
    const Situation s = u->unit().situation;
    if (s == Situation::InBuilding || s == Situation::InAmusement || s == Situation::Eight) return kNoMove;
    const int32_t x = u->info->x, y = u->info->y, own = direction_of(u);
    if (distance(x, y, for_x, for_y) > 3) return kNoMove;
    int32_t away = direction_to(x, y, uint8_t(own), for_x, for_y) + 4;
    if (away > 4) away -= 8;
    for (Fan fan(away); fan.next();) {
        const int32_t d = (fan.direction() + own) % 8, to_x = x + kStepX[d], to_y = y + kStepY[d];
        if (!things_map()->strategy->is_blocked(to_x, to_y) && number_at(things_map(), to_x, to_y) == 0) return u->walk_towards(motivation, to_x, to_y, true, 0);
    }
    return ask_to_move(u, away, own, motivation) ? kNotNow : kNoMove;
}
int32_t walk_away(Unit* u, float motivation, int32_t number, bool fast) {
    const int32_t x = u->info->x, y = u->info->y, d = std::abs(direction_to_thing(number, x, y, uint8_t(direction_of(u))) + 4) % 8;
    // Fault of the original: the direction is relative to the unit but is used as one of the map.
    return u->walk_towards(motivation, x + 2 * kStepX[d], y + 2 * kStepY[d], fast, 0);
}
int32_t dodge(Unit* u, float motivation, int32_t, bool fast) {
    if (u->inside) return u->walk_out(motivation, u->inside->info->number, false);
    constexpr float kPerDirection = -0.1f;        // while the unit turns, `frustration` holds the direction
    int32_t chosen;
    if (same_number(u->frustration, 0)) {
        float scores[8];
        for (int32_t d = 0; d < 8; ++d) scores[d] = float(balance_around(u, kStepX[d], kStepY[d]));
        int32_t worst = 0;
        for (int32_t d = 0; d < 8; ++d) {
            if (below(scores[d], scores[worst])) worst = d;
            if (u->open[d] == 0) scores[d] = -1;
        }
        if (scores[worst] >= 0) return kNoMove; // no enemies
        NumberList best;
        best.append(0);
        for (int32_t d = 1; d < 8; ++d) {
            if (scores[d] > scores[best[0]]) best.clear();
            else if (!same_number(scores[d], scores[best[0]])) continue;
            best.append(d);
        }
        chosen = best[best.count > 1 ? random().up_to(best.count - 1) : 0];
        if (scores[chosen] == -1) return kNoMove;
        u->frustration = float(double(0.05f) - double(chosen) * kPerDirection);
    } else chosen = uint8_t(int32_t(double(u->frustration) * 10.0));
    const int32_t turn = turn_between(direction_of(u), chosen);
    if (turn == 0) u->frustration = 0;
    return turn_or(turn, walk(fast), turn == 4 ? fraction() : 0);
}
int32_t walk_off_the_map(Unit* u, int32_t x, int32_t y) {
    if (u->info->x == x && u->info->y == y) {
        constexpr int32_t kLying = 18;
        die_for_player(u);
        return kLying;
    }
    constexpr int32_t kAhead = 3, kRight = 7, kLeft = 8;
    const int32_t turn = direction_to(u->info->x, u->info->y, uint8_t(direction_of(u)), x, y);
    return turn > 0 ? kRight : turn == 0 ? kAhead : kLeft;
}
int32_t follow_officer(Unit* u, float motivation, int32_t officer, bool fast) {
    const Police* const p = as<Police>(things_world()->thing(officer));
    if (!p || !(p->info->status & status::kAlive) || !(p->info->status & status::kArrested)) { // he does not lead prisoners any more
        u->info->status &= ~status::kArrested;
        return kNoMove;
    }
    if (u->inside) return u->walk_out(motivation, u->inside->info->number, fast);
    return distance_to_thing(officer, u->info->x, u->info->y) > 1 ? u->walk_to_thing(motivation, officer, fast) : kNotNow;
}
int32_t walk_to_jail(Unit* u, float motivation, int32_t jail, bool fast) {
    if (!as<PoliceContainer>(things_world()->thing(jail))) {
        u->info->status &= ~status::kArrested;
        return kNoMove;
    }
    const int32_t move = u->walk_in(motivation, jail, fast);
    if (move != kNoMove) return move;
    take_from_map(u);
    return kNotNow;
}
int32_t hesitate(Unit* u) {
    const double patience = fraction() * 0.1f + u->frustration - double(-0.05f);
    u->frustration = float(patience);
    if (below(patience, 0.2f)) return kNotNow;
    if (patience < 0.3f) return 1;
    if (patience < 0.5f) return kNotNow;
    u->frustration = 0;
    return kNoMove;
}
int32_t throw_brick_at(Unit* u, float motivation, int32_t number, int32_t bricks, bool fast) {
    constexpr int32_t kWrecked = 1, kThrow = 14, kRange = 15;
    constexpr float kPerStep = 0.1f;              // `frustration` counts down to the throw
    Thing* const t = things_world()->thing(number);
    if (!t || !(t->info->status & status::kAlive)) return kNoMove; // the original crashes without the thing, and a guest of a network game can send any number
    if (t->info->is_building() && move_number(t->info->action.get()) == kWrecked) return kNoMove;
    const auto wait = [u] {
        u->frustration = float(double(u->frustration) - kPerStep);
        return kNotNow;
    };
    if (!(u->info->status & status::kHasBrick)) {
        if (bricks == 0) return kNoMove;
        if (u->frustration >= kPerStep) return wait();
        const int32_t move = port::virtual_call<int32_t>(u, 120, motivation, bricks, uint32_t(fast));
        if (move != kNoMove) return move;
        u->frustration = float(double(0.3f) - fraction() * -0.5);
    }
    if (distance_to_thing(number, u->info->x, u->info->y) > kRange) return u->walk_to_thing(motivation, number, fast);
    int32_t turn = direction_to_thing(number, u->info->x, u->info->y, uint8_t(direction_of(u)));
    if (turn > 4) turn -= 8;
    if (turn > 3 || turn < -3) return fraction() > 0.5 ? kTurnRight : kTurnLeft;
    if (turn != 0) return turn > 0 ? kTurnRight : kTurnLeft;
    if (u->frustration >= kPerStep) return wait();
    u->frustration = float(double(0.2f) - fraction() * -0.25);
    u->goal_x = t->info->x;
    u->goal_y = t->info->y;
    return kThrow;
}
int32_t rob(Unit* u, int32_t building) {
    if (Building* const b = as<Building>(u->inside.get()); b && b->info->number == building)
        static_cast<BuildingInfo&>(*b->info).money += random().up_to(45) + 10;
    return kNoMove;
}
} // namespace hgn::logic
