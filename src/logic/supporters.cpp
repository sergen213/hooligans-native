// Supporters, who come by themselves, and the men of the players, who are supporters with orders (HLUnitSupporter, HLUnitHardCore).
#include "logic/characters.h"
#include "logic/ways.h"
#include "logic/world.h"
#include <algorithm>

namespace hgn::logic {
namespace {
constexpr int32_t kNotNow = 0, kAttack = 11, kPunch = 12, kKick = 13, kThrow = 14, kLying = 18, kPickUp = 19, kChanting = 16;
constexpr int32_t kTurnRight = 5, kTurnLeft = 6, kBricksKind = 14; // kind of the buildings where bricks lie around
enum Sign : int32_t { kSeesEnemy = 7 };

int32_t action_of(const Thing* t) { return move_number(t->info->action.get()); }
Action doing(const Plan& p) { return Action(p.action); }
int32_t number_of(const Thing* t) { return t->info->number; }
bool has(const Thing* t, uint32_t bits) { return t->info->status & bits; }
int32_t distance_from(const Unit* u, int32_t number) { return distance_to_thing(number, u->info->x, u->info->y); }

double fraction() { return random().fraction(); }
bool can_think(const Unit* u) { return !has(u, status::kArrested | status::kOutOfPlay); }
Thing* seen_thing(int32_t number) { return number < kNoThing ? things_world()->thing(number) : nullptr; }
// Marks the plan as worked out.
bool done(Plan& p) {
    p.expandable = false;
    return true;
}
void go_there(Unit* u, Plan& p, const Thing* t) { plan_way(u, u->info->x, u->info->y, t->info->x, t->info->y, &p, 0); }
void remove_plan(Plan* p) {
    port::virtual_call<void>(p, 29);              // out of its tree
    port::virtual_call<void>(p, 2, 1);
}
void hold(Unit* u, float motivation) { u->remember(make_plan(plans::kHold, 0, 0, motivation, false)); }
bool is_busy_inside(const Unit* u) { return u->unit().situation >= Situation::InVehicle && u->unit().situation <= Situation::Eight; }
} // namespace

// ---- what he notices ------------------------------------------------------------------------------------
void answer_as_supporter(Brain* b) {
    auto* const u = static_cast<Supporter*>(unit_of(b));
    UnitInfo& own = u->unit();
    constexpr int32_t kFollowMe = 1, kPleaseMove = 3, kFlirts = 4; // makes room for the chick at once, for others in answer_notices()
    constexpr uint32_t kLostLeader = 6;
    for (int32_t i = 0; const Notice* const n = b->notice(i); ++i) {
        Thing* const t = things_world()->thing(n->thing);
        const bool leads = port::virtual_call<bool>(&own, 28);
        if (n->what == kFollowMe && !leads && t->owner() == u->owner()) {
            own.loyalty = float(own.loyalty - double(-0.15f));
            if (own.loyalty > 1) own.loyalty = 1;
            if (u->follow_leader == own.number) alert_around(things_world(), own.number, kLostLeader, 0);
            u->follow_leader = n->thing;
        }
        if (n->what == kFlirts && !leads && t->owner() != u->owner()) {
            if (u->chick == n->thing) own.flirt = 0;
            if (Chick* const c = as<Chick>(t); c && flirt_once(c)) {
                own.status |= kInLove;
                own.flirt = float(charm(c));
                own.anger = float(double(own.anger) * 0.3f);
                own.fear = float(double(own.fear) * 0.3f);
                own.loyalty = float(double(own.loyalty) * 0.3f);
                u->chick = n->thing;
            }
        }
        if (n->what == kPleaseMove && doing(u->plan.current()) != Action::FuckOff && u->chick == n->thing) {
            int32_t x, y;
            nearest_cell(t, own.x, own.y, &x, &y);
            go_first(u, make_plan(plans::kFuckOff, x, y, n->strength, false));
        }
    }
    answer_notices(b);
    hold(u, 0.2f);
}
void get_bored_as_supporter(Brain* b) {
    Unit* const u = unit_of(b);
    if (!can_think(u)) return;
    for (const uint32_t slot : {128, 129, 149, 150, 151, 152, 153}) port::virtual_call<void>(u, slot);
}
void find_door_as_supporter(Brain* b) {
    Unit* const u = unit_of(b);
    const ThingInfo& own = *u->info;
    Plan* const first = u->plan.child.get();
    if (!first) return;
    const Action a = doing(*first);
    if (a == Action::Attack || a == Action::Enter || a == Action::GetDope || a == Action::GotoThing) {
        if (Thing* const t = things_world()->thing(first->target)) {
            if (as<Fence>(t)) return;
            const KnowledgeMap& cells = *things_map()->strategy;
            const uint8_t there = cells.sector(t->entrance_x(), t->entrance_y()), here = cells.sector(own.x, own.y);
            if (first->child) {                   // he is in the right sector: the rest of the way is of no use any more
                if (here == there) {
                    base::destroy_object(first->child.get());
                    first->child = {};
                }
            } else if (here != there && distance(own.x, own.y, t->info->x, t->info->y) < 3) go_there(u, *first, t);
        }
    }
    Plan& p = u->plan.current();
    if (doing(p) != Action::ThrowBrick) return;
    if (!has(u, status::kHasBrick)) {
        add_sub_plan(&p, make_plan(plans::kPickUpBrick, p.detail, 0, p.motivation, p.fast));
        u->rethink();
        return;
    }
    const Thing* const t = things_world()->thing(p.target);
    if (!t) u->give_up(&p);
    else if (distance(own.x, own.y, t->info->x, t->info->y) > 15) plan_way(u, own.x, own.y, t->info->x, t->info->y, &p, 14);
}

// ---- plans ----------------------------------------------------------------------------------------------
int32_t nearest_bricks(Unit* u) {
    NumberList around;
    things_around(things_map(), u, 20, 0, &around);
    int32_t least = INT32_MAX, nearest = 0;
    for (int32_t i = 0; i < around.count; ++i) {
        const Thing* const t = things_world()->thing(around[i]);
        if (!t || t->info->building_kind != kBricksKind) continue;
        const int32_t away = distance_from(u, number_of(t));
        if (away >= least) continue;
        least = away;
        nearest = number_of(t);
    }
    return nearest;
}
int32_t nearest_enemy(Unit* u) {
    NumberList around;
    things_around(things_map(), u, 20, 0, &around);
    int32_t least = INT32_MAX;
    Unit* best = nullptr;
    for (int32_t i = 0; i < around.count; ++i) {
        Unit* const other = as<Unit>(things_world()->thing(around[i])); // fault of the original: it means cars as well, but looks for them among the people
        if (other && other->owner() != kNobody && other->owner() != u->owner()) {
            const int32_t away = distance_from(u, number_of(other));
            const bool awake = has(other, status::kAwake), nearer = away < least;
            if (best && has(best, status::kAwake) ? nearer && awake : awake || nearer) {
                least = away;
                best = other;
            }
        }
    }
    return best ? number_of(best) : 0;
}
namespace {
struct Place { int32_t x, y; };
// The cells on both sides of the fence.
void sides(const Fence* f, Place& a, Place& b) {
    constexpr uint8_t kNorthWest = 7;
    const ThingInfo& i = *f->info;
    const int32_t dy = i.direction == kNorthWest ? 1 : -1;
    a = {i.x + 1, i.y + dy};
    b = {i.x - 1, i.y - dy};
}
} // namespace
void fence_sides(const Fence* f, int32_t* ax, int32_t* ay, int32_t* bx, int32_t* by) {
    Place a, b;
    sides(f, a, b);
    *ax = a.x, *ay = a.y, *bx = b.x, *by = b.y;
}
bool expand_supporter_plan(Supporter* u) {
    if (expand_plan(u)) return true;
    Plan& p = u->plan.current();
    if (!p.expandable) return true;
    const int32_t x = u->info->x, y = u->info->y;
    switch (doing(p)) {
    case Action::ThrowBrick:
        p.detail = nearest_bricks(u);
        return p.detail != 0 && done(p);
    case Action::Attack: {
        Thing* const t = things_world()->thing(p.target);
        if (!t) return true;
        if (const Fence* const f = as<Fence>(t)) { // from the side that is nearer to walk
            Place a, b;
            sides(f, a, b);
            PathFinder* const finder = things_map()->finder.get();
            const WayPoint* const to_a = finder->find(x, y, a.x, a.y);
            const WayPoint* const to_b = finder->find(x, y, b.x, b.y);
            if (!to_a && !to_b) return false;
            const Place& side = !to_a || (to_b && to_a->length_left() > to_b->length_left()) ? b : a;
            plan_way(u, x, y, side.x, side.y, &p, 0);
        } else go_there(u, p, t);
        return done(p);
    }
    case Action::PickUpBrick: {
        if (p.target == 0) p.target = nearest_bricks(u);
        if (p.target == 0) return false;
        const Thing* const t = things_world()->thing(p.target);
        if (!t) return true;
        go_there(u, p, t);
        return done(p);
    }
    case Action::Chant: return true;
    default: return false;
    }
}

// ---- how he feels ---------------------------------------------------------------------------------------
void make_supporter_info(Supporter* u, int32_t move) {
    make_info(u, move);
    u->unit().loyalty = 0;
}
void sober_up_as_supporter(Supporter* u) {
    sober_up(u);
    UnitInfo& i = u->unit();
    i.loyalty = float(i.loyalty - double(0.0003f));
    if (below(i.loyalty, 0)) i.loyalty = 0;
    i.flirt = float(i.flirt - double(0.0005f));
    if (!below(i.flirt, 1)) return;
    i.status &= ~kInLove;
    i.flirt = 0;
}
void feel_as_supporter(Supporter* u) {
    feel(u);
    if (!can_think(u)) return;
    UnitInfo& own = u->unit();
    float provoked = 0, friends = 0;              // friends: their anger, the nearer the more it counts
    int32_t weights = 0, number;
    for (int32_t i = 0; (number = u->brain.seen(i)) != 0; ++i) {
        if (number >= kNoThing) continue;
        Thing* const t = things_world()->thing(number);
        if (!t || !t->info->is_unit()) continue;  // without the thing the original crashes
        const float anger = static_cast<Unit*>(t)->unit().anger;
        if (t->owner() == own.owner) {
            const int32_t weight = 8 - distance(own.x, own.y, t->info->x, t->info->y);
            if (weight <= 0) continue;
            weights += weight;
            friends = float(double(anger) * weight + friends);
            continue;
        }
        const auto provoke = [&provoked](double share) { provoked = float(provoked - (double(0.8f) - provoked) * share); };
        provoked = float(provoked - (double(0.8f) - provoked) * anger * -0.1f);
        const int32_t action = action_of(t);
        if (action == kAttack || action == kPunch || action == kKick) provoke(-0.5);
        else if (action == kChanting) provoke(-0.07f);
    }
    if (weights > 0) friends = float(double(friends) / weights);
    double mood = port::virtual_call<double>(u, 91) * provoked;
    if (mood > 1) mood = 1;
    own.anger = float(own.anger - ((1.0 - friends) * mood + friends - own.anger) * -0.2f);
    if (u->follow_leader == 0 || !below(own.loyalty, 0.01f)) return;
    own.loyalty = 0;                              // he does not follow any more
    u->follow_leader = 0;
    cancel_plans(u);
}
namespace {
void anger(Unit* u, float fear, float share) {
    const double temper = port::virtual_call<double>(u, 91);
    UnitInfo& i = u->unit();
    i.anger = float(i.anger - (1.0 - i.anger) * temper * fear * share);
}
} // namespace
void scare_supporter(Supporter* u, float fear, int32_t sign) {
    if (!has(u, status::kAwake) || !has(u, status::kAlive)) return;
    scare(u, fear, sign);
    anger(u, fear, -2.8f);
}
void scare_supporter_from(Supporter* u, float fear, int32_t x, int32_t y) {
    if (!has(u, status::kAwake) || !has(u, status::kAlive)) return;
    scare(u, fear, 0);
    anger(u, fear, -2);
    if (const Unit* const thrower = nearest_unit(things_map(), x, y)) u->last_thrower = number_of(thrower);
}

// ---- when he has nothing to do --------------------------------------------------------------------------
void look_for_fight(Supporter* u) {
    const UnitInfo& own = u->unit();
    const Plan* const first = u->plan.child.get();
    if (u->inside || (first && doing(*first) != Action::Attack && !(own.anger > own.carefulness))) return;
    float nearness = 0;
    int32_t number, enemy = 0;
    for (int32_t i = 0; (number = u->brain.seen(i)) != 0; ++i) {
        Thing* const t = seen_thing(number);
        if (!t || !t->info->is_unit() || !has(t, status::kAlive) || t->owner() == u->owner()) continue;
        const double n = (10.0 - distance(own.x, own.y, t->info->x, t->info->y)) * 0.1f;
        if (!(n > nearness)) continue;
        nearness = float(n);
        enemy = number;
    }
    const auto attack = [u](int32_t target, double motivation, bool fast) { u->remember(make_plan(plans::kAttack, target, 0, float(motivation), fast)); };
    if (!(nearness > 0)) {
        if (u->last_thrower != 0) attack(u->last_thrower, double(own.anger) - own.carefulness, own.anger > 0.7f);
        return;
    }
    Thing* const target = things_world()->thing(enemy);
    if (first && doing(*first) == Action::Attack && distance_from(u, first->target) < 8) {
        if (Thing* const present = things_world()->thing(first->target); present && present->info->is_unit()) {
            if (present->owner() == target->owner()) attack(enemy, first->motivation - double(-0.1f), first->fast);
            return;
        }
    }
    const double courage = (target->is_police() ? own.anger - 2.0 * own.carefulness : double(own.anger) - own.carefulness) * nearness;
    if (courage > 0.35f) attack(enemy, courage, courage > 0.6f);
    else if (courage > 0.2f && things_map()->strategy->cell(own.x, own.y) & KnowledgeMap::kBricks) u->remember(make_plan(plans::kThrowBrick, enemy, 0, float(courage), false));
}
void get_drunk(Supporter* u) {
    const float beer = u->unit().beer;
    if (!(beer > 0.3f)) return;
    const double chance = fraction();
    const auto do_it = [u](const PlanKind& kind, int32_t steps) {
        Plan* const p = make_plan(kind, 0, 0, 1.1f, false);
        static_cast<CountedPlan*>(p)->steps = steps;
        go_first(u, p);
    };
    if (below(chance, double(beer) * 0.01f)) do_it(plans::kChant, 10);
    else if (beer > 0.8f && double(beer) * 0.02f > float(chance)) do_it(plans::kOut, 3);
}
namespace {
// The task that the smaller plans are for; nullptr when there is none.
Plan* task(Unit* u) {
    Plan* p = &u->plan.current();
    if (doing(*p) == Action::None) return nullptr;
    while (doing(*p->parent) != Action::None) p = p->parent.get();
    return p;
}
} // namespace
void follow_leader(Supporter* u) {
    if (u->follow_leader == 0) return;
    Leader* const l = as<Leader>(things_world()->thing(u->follow_leader));
    if (!l) {
        if (u->follow_leader != number_of(u)) u->remember(make_plan(plans::kGotoThing, u->follow_leader, 0, u->unit().loyalty, false));
        return;
    }
    Plan* const his = task(l);
    if (!his) return;
    Plan* const p = his->copy();
    if (const Plan* const own = task(u); own && same_task(own, p)) return; // fault of the original: the copy is never deleted
    cancel_plans(u);
    p->motivation = 0.6f;
    if (doing(*p) == Action::Chant) p->target = u->follow_leader;
    if (doing(*p) == Action::Attack) u->follow_leader = 0;
    u->set_plan(p);
}
void follow_chick(Supporter* u) {
    UnitInfo& i = u->unit();
    if (const Thing* const c = u->chick ? things_world()->thing(u->chick) : nullptr) { // the original crashes when she is gone
        if (action_of(c) == kLying) {
            i.flirt = 0;
            u->chick = 0;
        } else {
            const float motivation = i.flirt > 0.6f ? 1.2f : 0.75f;
            u->remember(u->inside ? make_plan(plans::kLeave, number_of(u->inside.get()), 0, motivation, false) : make_plan(plans::kGotoThing, u->chick, 0, motivation, false));
        }
    }
    if (!below(i.flirt, 0.1f)) return;
    i.flirt = 0;
    u->chick = 0;
}
void idle_as_supporter(Supporter* u) {
    if (is_busy_inside(u)) return;
    if (below(fraction(), 0.1f)) u->remember(make_plan(plans::kAmbient, 0, 0, 0.25f, false));
    const int32_t x = u->info->x, y = u->info->y;
    uint8_t heading[8] = {}, headings = 0;        // where his friends go; those who run count twice
    float friends = 0, sum_x = 0, sum_y = 0;
    int32_t close = 0, number;
    for (int32_t i = 0; close < 3 && (number = u->brain.seen(i)) != 0; ++i) {
        const Unit* const other = as<Unit>(seen_thing(number));
        if (!other || attitude(u, number) <= 0) continue;
        const ThingInfo& his = *other->info;
        if (distance(x, y, his.x, his.y) < 2) ++close;
        ++friends;
        sum_x += float(his.x - x);
        sum_y += float(his.y - y);
        const int32_t action = action_of(other), weight = action == 2 ? 1 : action == 3 || action == 4 ? 2 : 0;
        heading[his.direction & 7] += uint8_t(weight);
        headings += uint8_t(weight);
    }
    if (friends == 0 || close >= 3) return;
    const float all = headings;
    int32_t best = 0;
    for (int32_t d = 1; d < 8; ++d)
        if (below(double(heading[best]) / all, double(heading[d]) / all)) best = d;
    int32_t to_x = x, to_y = y;
    if (heading[best] > 0.4f && 2 * headings > friends) {
        to_x += kStepX[best];
        to_y += kStepY[best];
    }
    const int32_t dx = int32_t(double(sum_x) / friends), dy = int32_t(float(double(sum_y) / friends));
    Plan* const p = make_plan(plans::kGoto, std::max(to_x + dx, 0), std::max(to_y + dy, 0), 0.25f, all > friends || distance(0, 0, dx, dy) >= 4);
    u->remember(p);
}

// ---- steps ----------------------------------------------------------------------------------------------
int32_t attack_as_supporter(Unit* u, float motivation, int32_t number, bool fast) {
    constexpr int32_t kWrecked = 1, kFalling = 15;
    Thing* const t = things_world()->thing(number);
    if (!t || !has(t, status::kAlive) || (t->info->is_building() && action_of(t) == kWrecked)) return kNoMove;
    if (const int32_t move = u->walk_to_thing(motivation, number, fast); move != kNoMove) return move;
    if (u->inside) return kNoMove;
    if (const int32_t action = action_of(t); action == kLying || action == kFalling) return kKick;
    return u->unit().weapon != 0 ? kAttack : kPunch;
}
int32_t pick_up_brick_from(Unit* u, float motivation, int32_t bricks, bool fast) {
    if (has(u, status::kHasBrick)) return kNoMove;
    const int32_t move = u->walk_to_thing(motivation, bricks, fast);
    return move == kNoMove ? kPickUp : move;
}
int32_t chant_as_supporter(Supporter* u, float motivation) {
    if (Plan& p = u->plan.current(); doing(p) == Action::Chant) count_down(static_cast<CountedPlan*>(&p));
    if (u->follow_leader == 0) return kChanting;
    int32_t beside = 0, number;                   // friends who sing next to him
    for (int32_t i = 0; beside < 3 && (number = u->brain.seen(i)) != 0; ++i) {
        Unit* const other = as<Unit>(seen_thing(number));
        if (other && other->owner() == u->owner() && action_of(other) == kChanting && distance(u->info->x, u->info->y, other->info->x, other->info->y) == 1) ++beside;
    }
    const int32_t move = beside < 3 ? u->walk_to_thing(motivation, u->follow_leader, false) : kChanting;
    return move == kNoMove ? kChanting : move;
}
int32_t shop_as_supporter(Unit* u, float motivation, int32_t number, bool fast) {
    Thing* const t = things_world()->thing(number);
    if (as<Bank>(t) || !t || action_of(t) != 0) return kNoMove;
    return port::virtual_call<int32_t>(u, 115, motivation, number, uint32_t(fast));
}
int32_t go_berserk(Unit* u) {
    const double chance = fraction();
    hold(u, 0.35f);
    return below(chance, 0.45f) ? 7 : below(chance, 0.9f) ? 8 : 1;
}

// ---- men of the players ---------------------------------------------------------------------------------
void get_bored_as_hard_core(Brain* b) {
    Unit* const u = unit_of(b);
    if (!can_think(u)) return;
    get_bored_as_supporter(b);
    port::virtual_call<void>(u, 162);
    port::virtual_call<void>(u, 163);
}
void find_door_as_hard_core(Brain* b) {
    Unit* const u = unit_of(b);
    if (Plan& p = u->plan.current(); doing(p) == Action::Goto && doing(*p.parent) == Action::ThrowTurret) {
        int32_t x, y;                             // near enough to throw
        Thing* const t = things_world()->thing(p.parent->target);
        if (t) {                                  // without it the original crashes
            nearest_cell(t, u->info->x, u->info->y, &x, &y);
            if (distance(x, y, u->info->x, u->info->y) < 3) remove_plan(&p);
        }
    }
    find_door_as_supporter(b);
}
bool expand_hard_core_plan(HardCore* u) {
    if (expand_supporter_plan(u)) return true;
    Plan& p = u->plan.current();
    if (!p.expandable) return true;
    Thing* t = things_world()->thing(p.target);
    switch (doing(p)) {
    case Action::Loot: {
        constexpr int32_t kEmptied = 3;
        Building* const b = as<Building>(t);
        if (b && b->owner() == u->owner() && b->info->building_kind == kEmptied) {
            remove_plan(&p);
            return false;
        }
        const auto part = [&](const PlanKind& kind) { return make_plan(kind, p.target, 0, u->unit().loyalty, p.fast); };
        add_sub_plan(&p, part(plans::kGotoThing));
        p.expandable = false;
        put_behind(&p, part(plans::kLeave));
        put_behind(&p, part(plans::kLootInside));
        u->rethink();
        return true;
    }
    case Action::Patrol: return plan_way(u, u->info->x, u->info->y, p.target, p.detail, &p, 0) && done(p);
    case Action::ThrowTurret:
        if (t && t->info->building_kind != kBricksKind) {
            p.target = 0;
            t = nullptr;
        }
        [[fallthrough]];
    case Action::GetDope:
        if (!t) return true;
        go_there(u, p, t);
        return done(p);
    case Action::LootInside: return true;
    default: return false;
    }
}
void set_leader(HardCore* u, int32_t number) {
    int32_t& leader = u->unit().leader;
    if (auto* const old = static_cast<Leader*>(things_world()->thing(leader))) old->forget(u);
    leader = number;
}
void set_loyalty_and_armour(Unit* u) {
    UnitInfo& i = u->unit();
    i.loyalty = 1.1f;
    switch (UnitKind(i.picture)) {
    case UnitKind::Rat: i.armour = 0; break;
    case UnitKind::Raver: i.armour = 0.05f; break;
    case UnitKind::Police: i.armour = 0.3f; break;
    case UnitKind::RiotSquad: i.armour = 0.35f; break;
    case UnitKind::Biker: i.armour = 0.15f; break;
    case UnitKind::Bulch: i.armour = 0.25f; break;
    case UnitKind::Leader: i.armour = 0.2f; break;
    case UnitKind::Hooligan: i.armour = 0.1f; break;
    default: break;
    }
}
void make_hard_core_info(HardCore* u, int32_t move) {
    make_info(u, move);
    set_loyalty_and_armour(u);
}
void die_as_hard_core(HardCore* u) {
    if (auto* const l = static_cast<Leader*>(things_world()->thing(u->unit().leader))) l->forget(u);
    die(u);
}
void sober_up_as_hard_core(HardCore* u) {
    const float loyalty = u->unit().loyalty;      // it never changes
    sober_up_as_supporter(u);
    u->unit().loyalty = loyalty;
}
void idle_as_hard_core(HardCore* u) {
    if (is_busy_inside(u)) return;
    if (const Leader* const l = as<Leader>(things_world()->thing(u->unit().leader))) {
        const ThingInfo &own = *u->info, &his = *l->info;
        if (doing(u->plan.current()) == Action::None && distance(his.x, his.y, own.x, own.y) < 7) {
            fraction();                           // for nothing, but the next random number depends on it
            Plan* const p = make_plan(plans::kGoto, his.x, his.y, 0.25f, false);
            static_cast<CountedPlan*>(p)->steps = 2;
            u->remember(p);
        }
    }
    idle_as_supporter(u);
}
namespace {
void count(const Unit* u, int32_t param, int32_t amount) {
    constexpr int32_t kOwnerless = 0;
    if (const int32_t owner = u->info->owner; owner != kOwnerless) things_world()->player(owner)->add(param, amount);
}
} // namespace
void take_dope(HardCore* u, int32_t doses) {
    UnitInfo& i = u->unit();
    i.dope = float(i.dope - port::virtual_call<double>(u, 94) * doses * -0.33f);
    if (!below(i.dope, 1.15f)) die_for_player(u);
    constexpr int32_t kDopeTaken = 8;
    count(u, kDopeTaken, doses);
}
void enjoy_company(HardCore* u) {
    UnitInfo& i = u->unit();
    i.health = i.health > 0.92f ? 1.f : float(i.health - (1.0 - i.health) * -0.6f);
    i.consciousness = 1;
    i.stamina = 0.2f;
    i.fear = float(double(i.fear) * 0.5);
    i.anger = float(double(i.anger) * 0.5);
    constexpr int32_t kVisits = 9;
    count(u, kVisits, 1);
}
void drink_as_hard_core(HardCore* u, int32_t beer) {
    constexpr int32_t kBeerDrunk = 7;
    if (const int32_t owner = u->owner(); owner != kNobody) things_world()->player(owner)->add(kBeerDrunk, beer);
    drink(u, beer);
}
int32_t loot_building(HardCore* u, float motivation, int32_t number) {
    constexpr uint32_t kEmpty = 1u << 29;
    Building* const b = as<Building>(things_world()->thing(number));
    if (!b || as<Bank>(b) || has(b, kEmpty) || !b->is_amusing()) return kNoMove;
    return u->inside.get() == b ? kKick : u->walk_in(motivation, number, false);
}
int32_t fetch_dope(HardCore* u, float motivation, int32_t leader, bool fast) {
    constexpr int32_t kTake = 17;
    if (u->already_there) return kNoMove;
    const int32_t move = u->walk_to_thing(motivation, leader, fast);
    if (move != kNoMove) return move;
    Leader* const l = as<Leader>(things_world()->thing(leader));
    if (!l) return kNoMove;
    if (l->hand_out_dope(u)) port::virtual_call<void>(u, 158, 1);
    u->already_there = true;
    return kTake;
}
int32_t patrol_to(HardCore* u, float motivation, int32_t x, int32_t y, bool fast) {
    int32_t number;
    for (int32_t i = 0; (number = u->brain.seen(i)) != 0; ++i)
        if (Unit* const other = as<Unit>(things_world()->thing(number)); other && other->owner() != u->owner()) show_sign(things_world(), u, kSeesEnemy, number);
    if (u->already_there) return kNotNow;
    const int32_t move = u->walk_towards(motivation, x, y, fast, 0);
    if (move == kNoMove) u->already_there = true;
    return move;
}
int32_t throw_at_anybody(HardCore* u, float motivation, int32_t bricks, bool fast) {
    constexpr float kPerStep = 0.1f;              // `frustration` counts down to the throw
    const auto wait = [u] {
        u->frustration = float(double(u->frustration) - kPerStep);
        return kNotNow;
    };
    if (!has(u, status::kHasBrick)) {
        if (bricks == 0) return kNoMove;
        if (!below(u->frustration, kPerStep)) return wait();
        if (const int32_t move = port::virtual_call<int32_t>(u, 120, motivation, bricks, uint32_t(fast)); move != kNoMove) return move;
        u->frustration = float(double(0.3f) - fraction() * -0.5);
    }
    const int32_t number = nearest_enemy(u);
    if (number == 0) return kNotNow;
    if (distance_from(u, number) > 15) return u->walk_to_thing(motivation, number, fast);
    int32_t turn = direction_to_thing(number, u->info->x, u->info->y, u->info->direction & 7);
    if (turn > 4) turn -= 8;
    if (turn > 3 || turn < -3) return fraction() > 0.5 ? kTurnRight : kTurnLeft;
    if (turn != 0) return turn > 0 ? kTurnRight : kTurnLeft;
    if (!below(u->frustration, kPerStep)) return wait();
    u->frustration = float(fraction() - double(-0.4f));
    const ThingInfo& his = *things_world()->thing(number)->info;
    u->goal_x = his.x;
    u->goal_y = his.y;
    return kThrow;
}
} // namespace hgn::logic
