// The police and its riot squad (Police, MEUnit).
#include "logic/characters.h"
#include "logic/combat.h"
#include "logic/things.h"
#include "logic/ways.h"
#include "logic/world.h"
#include <format>

namespace hgn::logic {
namespace {
constexpr int32_t kNotNow = 0, kTurnRight = 5, kTurnLeft = 6, kStepRight = 7, kStepLeft = 8, kShoot = 11, kPunch = 12, kKick = 13, kFalling = 15, kLying = 18, kWrecked = 1;

int32_t action_of(const Thing* t) { return move_number(t->info->action.get()); }
Action doing(const Plan& p) { return Action(p.action); }
int32_t number_of(const Thing* t) { return t->info->number; }
bool has(const Thing* t, uint32_t bits) { return t->info->status & bits; }
int32_t distance_from(const Unit* u, int32_t number) { return distance_to_thing(number, u->info->x, u->info->y); }

void free_prisoners(Unit* u) { u->info->status &= ~status::kArrested; } // the bit of an officer: he leads a prisoner
void anger(Unit* u, float fear, double share) {
    const double temper = port::virtual_call<double>(u, 91);
    UnitInfo& i = u->unit();
    i.anger = float(i.anger - (1.0 - i.anger) * temper * fear * share);
}
} // namespace

// ---- what they notice -----------------------------------------------------------------------------------
void answer_as_police(Brain* b) {
    Unit* const u = unit_of(b);
    constexpr int32_t kPleaseMove = 3, kCrime = 9;
    for (int32_t i = 0; const Notice* const n = b->notice(i); ++i) {
        if (n->what == kPleaseMove && doing(u->plan.current()) != Action::FuckOff) {
            Thing* t = things_world()->thing(n->thing);
            if (t && (t->owner() == kNobody || t->owner() == kPoliceOwner)) { // without the thing the original crashes
                if (Car* const car = as<Car>(t->container())) t = &car->thing;
                int32_t x, y;
                nearest_cell(t, u->info->x, u->info->y, &x, &y);
                go_first(u, make_plan(plans::kFuckOff, x, y, n->strength, false));
            }
        }
        if (n->what == kCrime) {
            constexpr float kUrgent = 0.9666f;
            u->remember(make_plan(plans::kAttack, n->thing, 0, kUrgent, true));
            if (0.9f > u->plan.current().motivation) go_first(u, make_plan(plans::kAttack, n->thing, 0, kUrgent, true));
        }
    }
    b->notice_count = 0;
}
void find_door_as_police(Brain* b) {
    Unit* const u = unit_of(b);
    const ThingInfo& own = *u->info;
    Plan* const first = u->plan.child.get();
    if (!first) return;
    const Action a = doing(*first);
    if (a != Action::Attack && a != Action::Enter && a != Action::Arrest && a != Action::GotoThing) return;
    Thing* const t = things_world()->thing(first->target);
    if (!t) return;
    const KnowledgeMap& cells = *things_map()->strategy;
    const uint8_t there = cells.sector(t->entrance_x(), t->entrance_y()), here = cells.sector(own.x, own.y);
    if (first->child) {                           // in the right sector the rest of the way is of no use any more
        if (here != there) return;
        base::destroy_object(first->child.get());
        first->child = {};
    } else if (here != there && distance(own.x, own.y, t->info->x, t->info->y) < 3) plan_way(u, own.x, own.y, t->info->x, t->info->y, first, 0);
}
void judge_crowd(Brain* b) {
    enum Sign : int32_t { kSeesStranger = 7, kSeesFight = 13, kSeesShot, kSeesLeaderShoot, kSeesMolotov, kSeesBomb, kSeesVehicle, kSeesBaricade };
    think_at_once(b);
    auto* const u = static_cast<Police*>(unit_of(b));
    const auto sign = [u](int32_t what, int32_t number) { show_sign(things_world(), u, what, number); };
    int32_t colleagues = 1, number;
    u->crimes = 0;
    u->threat = 0;
    NumberList lying;                             // nobody reads it, but it takes a block of the heap
    for (int32_t i = 0; (number = b->seen(i)) != 0; ++i) {
        Thing* const t = number < kNoThing ? things_world()->thing(number) : nullptr;
        if (!t) continue;                         // without the thing the original crashes
        ThingInfo& his = *t->info;
        if (!his.is_unit()) {
            if (port::virtual_call<bool>(&his, 30) && his.owner != u->owner()) sign(kSeesVehicle, number);
            continue;
        }
        if (his.owner == kNobody || his.owner == u->owner()) {
            ++colleagues;
            continue;
        }
        sign(kSeesStranger, number);
        const float nearness = float((13.0 - distance(his.x, his.y, u->info->x, u->info->y)) * 0.0769230798f);
        u->threat = float(port::virtual_call<double>(t, 64) * nearness + u->threat);
        switch (action_of(t)) {
        case kShoot: sign(port::virtual_call<bool>(&his, 28) ? kSeesLeaderShoot : kSeesShot, number); break;
        case kPunch: case kKick: case 14: sign(kSeesFight, number); break;
        case kLying: lying.append(number); break;
        case 23: sign(kSeesBaricade, number); break;
        case 25: sign(kSeesBomb, number); break;
        case 27: sign(kSeesMolotov, number); break;
        default: break;
        }
    }
    UnitInfo& own = u->unit();
    own.anger = float(double(own.anger) * 0.95f);
    const double threat = 1.0 - 1.0 / (1.0 - double(u->threat) / colleagues * -4.0);
    u->threat = below(threat, 0) ? 0.f : float(threat);
    if (u->threat > 1) u->threat = 1;
    if (own.fear > 1) own.fear = 1;
    if (below(own.fear, 0)) own.fear = 0;
    own.fear = float(own.fear - (double(u->threat) - own.fear) * -0.4f);
}

// ---- how they feel --------------------------------------------------------------------------------------
void make_police_info(Police* u, int32_t move) {
    constexpr uint32_t kOnDuty = 1u << 17;
    make_info(u, move);
    u->info->armour = 0.3f;
    u->info->status |= kOnDuty;
}
void scare_police(Police* u, float fear, int32_t sign) {
    constexpr int32_t kAfraid = 5;
    if (!has(u, status::kAwake)) return;
    anger(u, fear, -2);
    if (sign != 0) show_sign(things_world(), u, kAfraid, sign);
}
void anger_police(Police* u, float fear) {
    if (has(u, status::kAwake)) anger(u, fear, -3);
}
void idle_as_police(Police* u) {
    const double chance = random().fraction();
    if (!u->inside && below(chance, 0.1f)) u->remember(make_plan(plans::kAmbient, 0, 0, 0.25f, false));
}
void set_police_plan(Police* u, Plan* p) {
    const auto urgent = [&](float motivation) { p->motivation = u->unit().loyalty = motivation; };
    switch (doing(*p)) {
    case Action::Patrol: case Action::StandBy: urgent(0.3f); break;
    case Action::InvestigateAlarm: urgent(0.5f); break;
    case Action::Attack: case Action::Arrest: urgent(0.6f); break;
    case Action::Cordon: urgent(0.7f); break;
    case Action::Charge: case Action::TearGas: urgent(0.8f); break;
    case Action::Assistance: urgent(1.1f); break;
    default: break;
    }
    if (has(u, status::kArrested)) {
        free_prisoners(u);
        if (Unit* const prisoner = as<Unit>(things_world()->thing(u->worst_unit))) free_prisoners(prisoner);
    }
    take_plan(u, p);
}

// ---- steps ----------------------------------------------------------------------------------------------
int32_t arrest_unit(Police* u, float motivation, int32_t number, int32_t jail, bool fast) {
    constexpr int32_t kArrest = 30;
    u->worst_unit = number;
    Unit* const o = as<Unit>(things_world()->thing(number));
    if (!o) return kNoMove;
    if (!has(o, status::kAlive)) {
        free_prisoners(u);
        return kNoMove;
    }
    const bool arrested = has(o, status::kArrested);
    if (arrested && !has(u, status::kArrested)) return kNoMove; // by another officer
    if (distance_from(u, number) > 1) return u->walk_to_thing(motivation, number, !arrested);
    if (!arrested) {
        if (const int32_t move = port::virtual_call<int32_t>(u, 115, motivation, number, 1); move != kNoMove) return move;
        if (const int32_t move = u->walk_to_thing(motivation, number, true); move != kNoMove) return move;
        if (!u->already_there) {
            u->already_there = true;
            return kArrest;
        }
        o->set_plan(make_plan(plans::kArrested, number_of(u), jail, 1, fast));
        u->info->status |= status::kArrested;
        const Thing* const place = things_world()->thing(jail);
        if (!place) return kNoMove;
        go_first(u, make_plan(plans::kBringIn, place->info->x, place->info->y, 1, fast));
        return kNotNow;
    }
    if (jail != 0 && distance_from(u, jail) > 2) return u->walk_to_thing(motivation, jail, fast);
    o->set_plan(make_plan(plans::kJailed, jail, 0, 1, fast));
    free_prisoners(u);
    return kNoMove;
}
int32_t lead_prisoner(Police* u, float motivation, int32_t x, int32_t y, bool fast) {
    const Thing* const prisoner = things_world()->thing(u->worst_unit);
    if (!prisoner || !has(prisoner, status::kAlive)) return kNoMove; // without him the original crashes
    if (distance_from(u, u->worst_unit) > 1) return u->walk_to_thing(motivation, u->worst_unit, fast);
    return u->walk_towards(motivation, x, y, fast, 0);
}
int32_t attack_as_police(Police* u, float motivation, int32_t number, bool fast) {
    constexpr int32_t kStaggering = 24;
    Thing* const t = things_world()->thing(number);
    if (!t) return kNoMove;                       // the original crashes here
    int32_t action = action_of(t);
    if (action == kLying || (same_number(motivation, 0.9666f) && action != kStaggering)) return kNoMove;
    if (Unit* const o = as<Unit>(t)) {
        if (UnitKind(u->info->picture) == UnitKind::Police && !has(o, status::kAwake)) return kNoMove;
        if (o->container()) return kNoMove;
    }
    int32_t move;
    if (t->info->is_building()) {
        if (action_of(t) == kWrecked) return kNoMove;
        int32_t x, y;
        nearest_cell(t, u->info->x, u->info->y, &x, &y);
        move = u->walk_towards(motivation, x, y, fast, 0);
    } else move = u->walk_to_thing(motivation, number, fast);
    if (move != kNoMove) return move;
    action = action_of(t);
    return action == kLying || action == kFalling ? kKick : kPunch;
}
int32_t shoot_as_police(Police* u, float motivation, int32_t number, bool fast) {
    Thing* const t = things_world()->thing(number);
    if (!t || !has(t, status::kAlive) || (t->info->is_building() && action_of(t) == kWrecked)) return kNoMove;
    const int32_t away = distance_from(u, number);
    if (away >= port::virtual_call<Weapon*>(u, 101)->attack_range) return u->walk_to_thing(motivation, number, fast);
    if (u->inside) return kNoMove;
    const int32_t turn = direction_to_thing(number, u->info->x, u->info->y, u->info->direction & 7);
    if (turn != 0) return turn < 0 ? kStepLeft : kStepRight;
    u->goal_x = t->info->x;
    u->goal_y = t->info->y;
    u->unit().ammo = 1;
    u->info->status |= status::kGunDrawn;
    return kShoot;
}

// ---- riot squad -----------------------------------------------------------------------------------------
int32_t hold_line(RiotOfficer* u, float motivation, int32_t x, int32_t y, bool fast) {
    if (const int32_t move = u->walk_towards(motivation, x, y, fast, 0); move != kNoMove) return move;
    NumberList nearest;                           // to the place that he guards
    int32_t least = INT32_MAX, number;
    for (int32_t i = 0; (number = u->brain.seen(i)) != 0; ++i) {
        Unit* const o = as<Unit>(things_world()->thing(number));
        if (!o || o->owner() == kNobody || o->owner() == kPoliceOwner || action_of(o) == kLying || has(o, status::kArrested)) continue;
        const int32_t away = distance(o->info->x, o->info->y, x, y);
        if (away > least) continue;
        if (away < least) nearest.clear();
        least = away;
        nearest.append(number);
    }
    if (least != 1) return kNotNow;
    int32_t chosen = y, smallest = 5;             // y: like the original, but one of them always needs a smaller turn
    for (const int32_t n : nearest) {
        const int32_t turn = std::abs(direction_to_thing(n, x, y, u->info->direction & 7));
        if (turn >= smallest) continue;
        smallest = turn;
        chosen = n;
    }
    return port::virtual_call<int32_t>(u, 115, motivation, chosen, 0);
}
int32_t throw_gas(RiotOfficer* u, float motivation, int32_t x, int32_t y, bool fast) {
    constexpr uint32_t kThrown = 0x3f60624e;      // value of `frustration`, 0.8765
    constexpr int32_t kDrawGun = 29, kRange = 15;
    if (std::bit_cast<uint32_t>(u->frustration) == kThrown) return kNoMove;
    if (u->inside) return u->walk_out(motivation, number_of(u->inside.get()), false);
    const ThingInfo& own = *u->info;
    if (distance(x, y, own.x, own.y) > kRange) return u->walk_towards(motivation, x, y, fast, 0);
    if (!has(u, status::kGunDrawn)) return kDrawGun;
    int32_t turn = direction_to(own.x, own.y, own.direction & 7, x, y);
    if (turn > 4) turn -= 8;
    if (turn != 0) return turn > 0 ? kTurnRight : kTurnLeft;
    u->frustration = std::bit_cast<float>(kThrown);
    u->goal_x = x;
    u->goal_y = y;
    return kShoot;
}
} // namespace hgn::logic
