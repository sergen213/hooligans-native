// What a unit thinks: it looks around, answers what it noticed, and carries out its plans one move after the other.
#include "logic/combat.h"
#include "logic/info.h"
#include "logic/things.h"
#include "logic/world.h"

namespace hgn::logic {
namespace {
constexpr int32_t kNoWait = 32;                   // from here on a move is no move

bool can_plan(const Unit* u) { return !(u->info->status & (status::kArrested | status::kOutOfPlay)); }
} // namespace

Unit* unit_of(Brain* b) { return reinterpret_cast<Unit*>(reinterpret_cast<uint8_t*>(b) - offsetof(Unit, brain)); }

void notice(Unit* u, int32_t thing, uint32_t what, float strength) {
    constexpr uint8_t kMost = 3;
    Brain& b = u->brain;
    if (b.notice_count >= kMost) return;
    b.notices.get()[b.notice_count++] = {thing, int32_t(what & 0xff), strength};
}
void end(Brain* b) {
    static const addr base_table = port::place("logix", 0x10092844);
    b->table = base_table;
    guest::free(b->notices.value);
    b->unused.clear();
    b->in_sight.clear();
}

// ---- the order of thinking ------------------------------------------------------------------------------
// The slots of the brain's table: units of some classes think differently.
namespace {
enum Slot : uint32_t { kLook = 5, kAnswer = 6, kBored = 7, kDoors = 8, kFollow = 9, kForget = 10, kBegin = 11 };
template <class R = void, class... A> R part(Brain* b, Slot s, A... a) { return port::virtual_call<R>(b, s, a...); }
}
uint8_t think(Brain* b) {
    if (b->wait > 0) return --b->wait;
    part(b, kLook);
    part(b, kAnswer);
    const int32_t move = part<int32_t>(b, kFollow);
    b->wait = part<uint8_t>(b, kBegin, move);
    return b->wait;
}
void think_at_once(Brain* b) {
    part(b, kForget);
    part(b, kBored);
    part(b, kDoors);
}
void decide(Brain* b) {
    Unit* const u = unit_of(b);
    if (u->info->status & status::kOutOfPlay) return;
    port::virtual_call<void>(u, 87);
    port::virtual_call<void>(u, 88);
    think_at_once(b);
}

// ---- parts ----------------------------------------------------------------------------------------------
void go_first(Unit* u, Plan* p) {
    add_first_sub_plan(&u->plan, p);
    u->rethink();
}
void cancel_plans(Unit* u) {
    delete_parts(&u->plan);
    u->info->status |= status::kNewPlan;
}
void answer_notices(Brain* b) {
    Unit* const u = unit_of(b);
    if (Plan& p = u->plan.current(); Action(p.action) != Action::None) u->remember(p.copy());
    constexpr int32_t kPleaseMove = 3;
    for (int32_t i = 0; const Notice* const n = b->notice(i); ++i) {
        if (n->what != kPleaseMove) continue;
        Thing* const t = things_world()->thing(n->thing);
        if (Action(u->plan.current().action) == Action::FuckOff || !t) continue; // without the thing the original crashes
        const int32_t owner = t->owner();
        if (owner != u->owner() && !as<Car>(t->container())) continue;
        if (u->plan.current().motivation >= n->strength) continue;
        int32_t x, y;
        nearest_cell(t, u->info->x, u->info->y, &x, &y);
        go_first(u, make_plan(plans::kFuckOff, x, y, n->strength, false));
    }
    if (u->inside && !(u->inside->info->status & status::kAlive)) go_first(u, make_plan(plans::kLeave, u->inside->info->number, 0, 0.5f, false));
    b->notice_count = 0;
}
void get_bored(Brain* b) {
    Unit* const u = unit_of(b);
    if (!can_plan(u)) return;
    port::virtual_call<void>(u, 128);
    port::virtual_call<void>(u, 129);
    if (u->info->status & status::kNeverBored || &u->plan.current() != &u->plan) return;
    const double boredom = u->frustration - double(-0.06f);
    u->frustration = float(boredom);
    if (!(boredom > 0.93f) && u->inside && u->inside->owner() == 0) return;
    u->frustration = 0;
    NumberList houses;
    Thing* t;
    for (int32_t i = 1; (t = things_world()->thing(i)); ++i) {
        Building* const house = as<Building>(t);
        if (!house || house == u->inside.get() || as<Bank>(house)) continue;
        int32_t x, y;
        absolute_exit(&house->inside(), &x, &y);
        if (things_map()->strategy->contains(x, y)) houses.append(i);
    }
    if (houses.count == 0) return;
    const int32_t house = houses[random().up_to(houses.count - 1)];
    u->set_plan(make_plan(plans::kEnter, house, 0, 0.4f, false));
    add_plan(u, make_plan(plans::kShop, house, 0, 0.4f, false));
}
void find_other_door(Brain* b) {
    Unit* const u = unit_of(b);
    const Plan& p = u->plan.current();
    if (Action(p.action) != Action::Enter) return;
    Building* const full = as<Building>(things_world()->thing(p.target));
    if (!full || full->admits(u)) return;
    cancel_plans(u);
    int32_t number;
    for (int32_t i = 0; (number = b->seen(i)) != 0; ++i) {
        Building* const other = as<Building>(things_world()->thing(number));
        if (!other || !other->admits(u)) continue;
        u->set_plan(make_plan(plans::kEnter, number, 0, 0.75f, false));
        return;
    }
}
int32_t follow_plan(Brain* b) {
    Unit* const u = unit_of(b);
    if (!u->move) return 0;
    const int32_t move = port::virtual_call<int32_t>(u->move.get(), 27, u);
    if (move != kNoMove) return move;
    u->give_up(u->move.get());
    return 0;
}
void forget_move(Brain* b) {
    Unit* const u = unit_of(b);
    if (!u->move) return;
    port::virtual_call<void>(u->move.get(), 2, 1);
    u->move = {};
}

// ---- moves ----------------------------------------------------------------------------------------------
namespace {
constexpr int32_t kStand = 0, kStep = 2, kRunLeft = 3, kRunRight = 4, kChant = 16, kLie = 18;

int32_t next_run(UnitInfo& i) {                   // one foot after the other
    switch (i.situation) {
    case Situation::RightFoot: i.situation = Situation::LeftFoot; return kRunLeft;
    case Situation::LeftFoot: i.situation = Situation::RightFoot; return kRunRight;
    case Situation::InVehicle: return kRunLeft;
    default: return kStand;
    }
}
} // namespace
uint8_t begin_move(Brain* b, int32_t number) {
    Unit* const u = unit_of(b);
    UnitInfo& i = u->unit();
    if (number >= kNoWait) return 1;
    const int32_t present = move_number(i.action.get());
    if (number == kStand && present == kStand) return 2;
    if (number == kLie && present == kLie) return 6;
    if (number == kChant && present == kChant) {
        hear_chant(things_world(), u);
        i.step = 0;
        return uint8_t(u->move_at(kChant)->duration(i.picture, i.direction & 7));
    }
    if (number == kRunLeft) number = next_run(i);
    Move* m = u->move_at(number);
    if (below(i.stamina - m->effort / u->endurance(), 0)) m = u->move_at(number == kRunLeft || number == kRunRight ? kStep : kStand); // out of breath
    if (!m->is_possible(u, things_world())) m = u->move_at(kStand);
    const float used = m->effort;
    i.stamina = float(i.stamina - used / u->endurance());
    if (i.stamina > 1) i.stamina = 1;
    MoveStep* const s = fill_step(*allocate<MoveStep>(), u, m);
    u->begin(m);
    notify::action(things_world(), i.number, s);
    u->set_x(s->x);
    u->set_y(s->y);
    u->set_direction(uint8_t(s->direction));
    guest::free(guest::to_guest(s));
    return uint8_t(m->duration(i.picture, i.direction & 7));
}
bool remember(Unit* u, Plan* p) {
    if (below(p->motivation, 0)) return false;          // fault of the original: the plan is never deleted
    if (u->move && below(p->motivation, u->move->motivation)) {
        port::virtual_call<void>(p, 2, 1);
        return false;
    }
    u->goal_x = u->goal_y = 0;
    if (u->move) port::virtual_call<void>(u->move.get(), 2, 1);
    u->move = {guest::to_guest(p)};
    return true;
}
void give_up_plan(Unit* u, Plan* p) {
    Plan* const current = &u->plan.current();
    if (!same_task(p, current)) return;
    constexpr int32_t kNoWay = 2;
    if (current->parent && Action(current->parent->action) == Action::None) show_sign(things_world(), u, kNoWay, p->action); // for the root the original crashes
    u->already_there = false;
    if (u->move && same_task(current, u->move.get())) u->brain.forget_move();
    port::virtual_call<void>(current, 29);
    port::virtual_call<void>(current, 2, 1);
    u->rethink();
}

// ---- reflexes -------------------------------------------------------------------------------------------
namespace {
// Jumps to the side of a vehicle that is far enough from it.
void jump_aside(Unit* u, const Car* car, int32_t car_x, int32_t car_y) {
    const int32_t x = u->info->x, y = u->info->y, away = distance(x, y, car_x, car_y), driving = car->thing.info->direction & 7;
    const int32_t left = (driving + 6) % 8, right = (driving + 2) % 8;
    const int32_t left_x = x + 2 * kStepX[left], left_y = y + 2 * kStepY[left], right_x = x + 2 * kStepX[right], right_y = y + 2 * kStepY[right];
    const bool to_right = distance(right_x, right_y, car_x, car_y) > distance(left_x, left_y, car_x, car_y);
    u->remember(make_plan(plans::kGoto, to_right ? right_x : left_x, to_right ? right_y : left_y, float(2.0 - away * 0.15), away < 4));
}
} // namespace
void react(Unit* u) {
    const UnitInfo& own = u->unit();
    int32_t least = 10, number;
    Unit* enemy = nullptr;
    for (int32_t i = 0; (number = u->brain.seen(i)) != 0; ++i) {
        Thing* const t = things_world()->thing(number);
        if (Unit* const other = as<Unit>(t)) {
            if (other->owner() == 0 || other->owner() == u->owner()) continue;
            const int32_t away = distance(own.x, own.y, other->info->x, other->info->y);
            if (away >= least) continue;
            least = away;
            enemy = other;
            continue;
        }
        Car* const car = as<Car>(t);
        if (!car) continue;
        int32_t x, y;
        if (car->kind() == CarKind::Tram) {       // only when it comes nearer
            nearest_cell(&car->thing, own.x, own.y, &x, &y);
            if (std::abs(direction_to(own.x, own.y, 0, x, y) + 4) % 8 != (car->thing.info->direction & 7)) continue;
        } else {
            const int32_t owner = car->thing.owner();
            if (owner == 0 || owner == u->owner() || move_number(car->thing.info->action.get()) == 0) continue;
            const Plan& p = u->plan.current();
            if (Action(p.action) == Action::Attack && p.target == number) continue;
            nearest_cell(&car->thing, own.x, own.y, &x, &y);
        }
        jump_aside(u, car, x, y);
    }
    const float fear = float((11.0 - least) * own.fear * 0.1f);
    if (enemy) u->remember(make_plan(plans::kFlee, enemy->info->number, 0, fear, fear > 0.5f));
}
void idle(Unit* u) {
    if (u->inside) return;
    const double chance = random().fraction();
    if (!(chance > 0.6) || !(chance < 0.62)) return;
    u->frustration = 0;
    go_first(u, make_plan(plans::kAmbient, 0, 0, 1, false));
}
} // namespace hgn::logic
