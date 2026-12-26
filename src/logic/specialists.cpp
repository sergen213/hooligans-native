// The men with a special talent, the leaders, and the owners of shops.
#include "logic/buildings.h"
#include "logic/characters.h"
#include "logic/combat.h"
#include "logic/info.h"
#include "logic/things.h"
#include "logic/ways.h"
#include "logic/world.h"

namespace hgn::logic {
namespace {
constexpr int32_t kNotNow = 0, kTurnRight = 5, kTurnLeft = 6, kStepRight = 7, kStepLeft = 8, kShoot = 11, kPunch = 12, kThrow = 14, kWrecked = 1;

int32_t action_of(const Thing* t) { return move_number(t->info->action.get()); }
Action doing(const Plan& p) { return Action(p.action); }
int32_t number_of(const Thing* t) { return t->info->number; }
bool has(const Thing* t, uint32_t bits) { return t->info->status & bits; }
int32_t distance_from(const Unit* u, int32_t number) { return distance_to_thing(number, u->info->x, u->info->y); }

double fraction() { return random().fraction(); }
Thing* target_of(const Plan& p) { return things_world()->thing(p.target); }
WeaponTable& weapons() { return *things_world()->weapons; }
bool done(Plan& p) {
    p.expandable = false;
    return true;
}
bool go_there(Unit* u, Plan& p, int32_t x, int32_t y, int32_t range = 0) { return plan_way(u, u->info->x, u->info->y, x, y, &p, range) && done(p); }
// The turn towards a place; 0 when the unit looks there already.
int32_t turn_to(const Unit* u, int32_t x, int32_t y) {
    int32_t turn = direction_to(u->info->x, u->info->y, u->info->direction & 7, x, y);
    if (turn > 4) turn -= 8;
    if (turn > 3 || turn < -3) return fraction() > 0.5 ? kTurnRight : kTurnLeft;
    return turn > 0 ? kTurnRight : turn < 0 ? kTurnLeft : 0;
}
} // namespace

// ---- bulches: they carry baricades ----------------------------------------------------------------------
namespace {
constexpr int32_t kUnknown = 10000;
struct Place { int32_t x, y; };
// The first cell in a direction that the thing does not cover.
Place edge(const Thing* t, int32_t direction) {
    Place p{t->info->x, t->info->y};
    do {
        p.x += kStepX[direction];
        p.y += kStepY[direction];
    } while (things_map()->strategy->thing(p.x, p.y) == number_of(t));
    return p;
}
void stand_at(Bulch* u, Place p) {
    u->baricade_x = p.x;
    u->baricade_y = p.y;
}
} // namespace
int32_t move_baricade(Bulch* u, float motivation, int32_t number, int32_t direction, bool fast, bool down) {
    constexpr int32_t kPush = 23;
    constexpr uint32_t kPleaseMove = 3;
    Thing* const t = things_world()->thing(number);
    if (const Baricade* const b = as<Baricade>(t); !t || (b && b->cleaned != down)) return kNoMove; // without the thing the original crashes
    if (u->baricade_x == kUnknown) stand_at(u, edge(t, (direction + 4) % 8));
    if (const int32_t move = u->walk_towards(motivation, u->baricade_x, u->baricade_y, fast, 0); move != kNoMove) return move;
    const int32_t there = things_map()->strategy->thing(u->baricade_x, u->baricade_y);
    if (there != number_of(u)) {
        alert(things_world(), number_of(u), there, kPleaseMove, std::bit_cast<uint32_t>(motivation));
        return kNotNow;
    }
    if (const int32_t turn = direction - (u->info->direction & 7); turn != 0) return turn > 0 ? kTurnRight : kTurnLeft;
    if (below(u->unit().stamina - static_cast<double>(u->move_at(kPush)->effort), 0)) return kNotNow;
    u->goal_x = u->baricade_x + kStepX[direction & 7];
    u->goal_y = u->baricade_y + kStepY[direction & 7];
    u->baricade_x = kUnknown;                     // the row keeps its value
    return kPush;
}
bool expand_bulch_plan(Bulch* u) {
    if (expand_hard_core_plan(u)) return true;
    Plan& p = u->plan.current();
    if (!p.expandable) return true;
    if (doing(p) != Action::Baricade) return false;
    Thing* const t = target_of(p);
    if (!t) return true;
    const int32_t x = u->info->x, y = u->info->y;
    const auto go = [&](Place to, int32_t direction) {
        plan_way(u, x, y, to.x, to.y, &p, 0);
        stand_at(u, to);
        p.detail = direction;
        return done(p);
    };
    const Baricade* const b = as<Baricade>(t);
    if (!b) {
        const Place to = edge(t, std::abs(p.detail + 4) % 8);
        stand_at(u, to);
        return go_there(u, p, to.x, to.y);
    }
    static_cast<PlanBaricade&>(p).down = b->cleaned;
    const int32_t ahead = b->info->direction & 7, back = (ahead + 4) % 8;
    const Place behind = edge(t, back), before = edge(t, ahead); // from behind he pushes it ahead
    PathFinder* const finder = things_map()->finder.get();
    const WayPoint* const to_behind = finder->find(x, y, behind.x, behind.y);
    const WayPoint* const to_before = finder->find(x, y, before.x, before.y);
    if (!to_behind && !to_before) {
        stand_at(u, before);
        return done(p);
    }
    if (!to_behind || (to_before && to_behind->length_left() > to_before->length_left())) return go(before, back);
    return go(behind, ahead);
}

// ---- chicks ---------------------------------------------------------------------------------------------
int32_t flirt_with(Chick* u, float motivation, int32_t number) {
    constexpr int32_t kFlirt = 21;
    if (u->already_there) return kNoMove;
    const Thing* const t = things_world()->thing(number);
    if (!t || !has(t, status::kAlive)) return kNoMove;
    if (distance_from(u, number) > 8) {
        const int32_t move = u->walk_to_thing(motivation, number, false);
        return move == kNoMove ? kNotNow : move;
    }
    u->already_there = true;
    u->flirts = 0;
    return kFlirt;
}
bool flirt_once(Chick* u) {
    if (u->flirts >= u->most_flirts) return false;
    ++u->flirts;
    return true;
}
double charm(const Chick* u) { return u->clothes == 2 ? 1.03f : u->clothes == 1 ? 1.0225f : 1.015f; }
bool expand_chick_plan(Chick* u) {
    if (expand_hard_core_plan(u)) return true;
    u->frustration = 0;
    Plan& p = u->plan.current();
    if (!p.expandable) return true;
    const Thing* const t = doing(p) == Action::Flirt ? target_of(p) : nullptr;
    return t && go_there(u, p, t->info->x, t->info->y);
}
void find_door_as_chick(Brain* b) {
    Unit* const u = unit_of(b);
    Plan& p = u->plan.current();
    if (doing(p) != Action::GotoThing || doing(*p.parent) != Action::Flirt) return find_door_as_hard_core(b);
    if (distance_from(u, p.target) >= 8) return;
    port::virtual_call<void>(&p, 29);
    port::virtual_call<void>(&p, 2, 1);
}

// ---- hooligans ------------------------------------------------------------------------------------------
namespace { constexpr int32_t kThrowMolotov = 27, kMolotovRange = 15, kHooligan = int32_t(UnitKind::Hooligan); }
int32_t throw_molotov_at(Hooligan* u, float motivation, int32_t number, bool fast) {
    if (u->thrown) {
        u->thrown = false;
        return kNoMove;
    }
    u->info->status |= status::kHasBrick;         // it is as good as one
    const int32_t move = port::virtual_call<int32_t>(u, 117, motivation, number, 0, uint32_t(fast));
    if (move != kThrow) return move;
    u->thrown = true;
    const ThingInfo& his = *things_world()->thing(number)->info;
    u->goal_x = his.x;
    u->goal_y = his.y;
    return kThrowMolotov;
}
int32_t throw_molotov_to(Hooligan* u, float motivation, int32_t x, int32_t y, bool fast) {
    if (u->thrown) {
        u->thrown = false;
        return kNoMove;
    }
    if (distance(x, y, u->info->x, u->info->y) > kMolotovRange) return u->walk_towards(motivation, x, y, fast, 0);
    if (const int32_t turn = turn_to(u, x, y)) return turn;
    u->thrown = true;
    u->goal_x = x;
    u->goal_y = y;
    return kThrowMolotov;
}
Weapon* hooligan_weapon(const Hooligan* u) { return u->unit().ammo > 0 ? weapons().hit[kHooligan][u->unit().weapon].get() : nullptr; }
uint8_t begin_move_as_hooligan(Brain* b, int32_t number) {
    auto* const u = static_cast<Hooligan*>(unit_of(b));
    UnitInfo& i = u->unit();
    Move* m = u->move_at(number);
    if (number == kShoot || number == kPunch) {
        const int32_t d = i.direction & 7, x = i.x + kStepX[d], y = i.y + kStepY[d];
        Weapon* const bare = weapons().hit[kHooligan][0].get();
        i.anger = float(i.anger - (double(bare->health_damage) + bare->consciousness_damage) * 3.0);
        if (below(i.anger, 0)) i.anger = 0;
        use_weapon(things_world(), u, bare, x, y);
    } else if (number == kThrow && u->thrown) {
        if (i.weapon < 1) m = u->move_at(0);
        else {
            const ThingInfo& his = *things_world()->thing(u->move->target)->info;
            use_weapon(things_world(), u, weapons().hit[kHooligan][i.weapon % 4].get(), his.x, his.y);
            port::virtual_call<void>(u, 105, 0);
        }
    } else return begin_move(b, number);
    MoveStep* const s = fill_step(*allocate<MoveStep>(), u, m);
    u->begin(m);
    notify::action(things_world(), i.number, s);
    u->set_x(s->x);
    u->set_y(s->y);
    u->set_direction(uint8_t(s->direction));
    guest::free(guest::to_guest(s));
    return uint8_t(m->duration(i.picture, i.direction & 7));
}
bool expand_hooligan_plan(Hooligan* u) {
    if (expand_hard_core_plan(u)) return true;
    Plan& p = u->plan.current();
    if (!p.expandable) return true;
    const UnitInfo& i = u->unit();
    if (i.ammo == 0 || i.weapon == 0) return false;
    const int32_t range = weapons().hit[kHooligan][i.weapon]->attack_range;
    if (doing(p) == Action::ThrowMolotovPlace) return go_there(u, p, p.target, p.detail, range);
    const Thing* const t = doing(p) == Action::ThrowMolotov ? target_of(p) : nullptr;
    return t && go_there(u, p, t->info->x, t->info->y, range);
}

// ---- rats: they open doors ------------------------------------------------------------------------------
int32_t burgle_building(Unit* u, float motivation, int32_t number, bool fast) {
    constexpr int32_t kEnter = 9, kOpenLock = 22;
    if (u->inside && number_of(u->inside.get()) == number) return kNoMove;
    Building* const b = as<Building>(things_world()->thing(number));
    if (!b) return kNoMove;
    const int32_t x = b->entrance_x(), y = b->entrance_y();
    if (const int32_t move = u->walk_towards(motivation, x, y, fast, 0); move != kNoMove) return move;
    return b->admits(u) && distance(x, y, u->info->x, u->info->y) < 2 ? kEnter : kOpenLock;
}

// ---- ravers ---------------------------------------------------------------------------------------------
void answer_as_raver(Brain* b) {
    auto* const u = static_cast<Raver*>(unit_of(b));
    constexpr int32_t kRaveNearby = 9;
    for (int32_t i = 0; const Notice* const n = b->notice(i); ++i) {
        if (n->what != kRaveNearby) continue;
        if (Plan& p = u->plan.current(); doing(p) == Action::Rave) u->give_up(&p);
        u->rave_steps = 1;
        u->raver = n->thing;
        break;
    }
    answer_as_supporter(b);
    if (u->rave_steps != 0) u->remember(make_plan(plans::kJoinRave, u->raver, 0, 0.5f, false));
}
void set_wait_as_raver(Brain* b, uint8_t steps) {
    Unit* const u = unit_of(b);
    if (Plan& p = u->plan.current(); doing(p) == Action::Rave) u->give_up(&p);
    b->wait = steps;
}
bool step_raver(Raver* u) {
    constexpr int32_t kRemembers = 35;
    if (u->rave_steps != 0) ++u->rave_steps;
    if (u->rave_steps > kRemembers) u->rave_steps = u->raver = 0;
    return step(u);
}
bool expand_raver_plan(Raver* u) {
    if (expand_hard_core_plan(u)) return true;
    const Plan& p = u->plan.current();
    return !p.expandable || doing(p) == Action::Rave;
}
int32_t join_rave_at(Raver* u, float motivation, int32_t number) {
    constexpr int32_t kDance = 31;
    const int32_t away = distance_from(u, number);
    const double chance = fraction();
    if (below(chance, double(away) * 0.3f)) return u->walk_to_thing(motivation, number, false);
    return chance > 0.9f ? kStepRight : chance > 0.8f ? kStepLeft : kDance;
}

// ---- suits ----------------------------------------------------------------------------------------------
namespace { constexpr float kJobDone = 0.98765f; } // motivation of the plan that brings a suit home. Compared bit by bit
static_assert(std::bit_cast<uint32_t>(kJobDone) == 0x3f7cd6a1);
int32_t lay_bomb_at(Suit* u, float motivation, int32_t x, int32_t y, bool fast) {
    constexpr int32_t kLayBomb = 25;
    if (u->job != 0) return kNoMove;
    if (const int32_t move = u->walk_towards(motivation, x, y, fast, 0); move != kNoMove) return move;
    if (u->hangout != 0) u->set_plan(make_plan(plans::kEnter, u->hangout, 0, kJobDone, true));
    return kLayBomb;
}
int32_t open_safe(Suit* u, float motivation, int32_t number) {
    if (!u->inside || number_of(u->inside.get()) != number) return u->walk_in(motivation, number, false);
    Bank* const b = as<Bank>(u->inside.get());
    if (!b) return kNoMove;
    if (u->job != 0) return static_cast<BuildingInfo&>(*b->info).money > 0 ? kNotNow : kNoMove;
    u->goal_x = b->entrance_x();
    u->goal_y = b->entrance_y();
    return kShoot;
}
namespace {
Weapon* begin_job(Suit* u, uint8_t job, Ptr<Weapon> tool) {
    if (u->job != 0) return nullptr;
    u->job = job;
    return tool.get();
}
} // namespace
Weapon* begin_bomb(Suit* u) { return begin_job(u, 1, weapons().bomb); }
Weapon* begin_safe(Suit* u) { return begin_job(u, 2, weapons().safecracker); }
void give_up_suit_plan(Suit* u, Plan* p) {
    give_up_plan(u, p);
    if (u->inside && u->job != 0 && number_of(u->inside.get()) == u->hangout) port::virtual_call<void>(u, 73, kNobody); // at home, he belongs to nobody again
}
void set_suit_plan(Suit* u, Plan* p) {
    if (u->owner() == kNobody) return;
    if (u->job == 1 && std::bit_cast<uint32_t>(u->plan.current().motivation) == std::bit_cast<uint32_t>(kJobDone)) base::destroy_object(p); // nobody stops him on his way home
    else take_plan(u, p);
}
int32_t flee_as_suit(Suit* u, float motivation, int32_t number, bool fast) {
    return u->inside && number_of(u->inside.get()) == u->hangout ? kNotNow : flee_from(u, motivation, number, fast);
}
bool expand_suit_plan(Suit* u) {
    if (expand_hard_core_plan(u)) return true;
    Plan& p = u->plan.current();
    if (!p.expandable) return true;
    return doing(p) == Action::Bomb && go_there(u, p, p.target, p.detail);
}

// ---- leaders --------------------------------------------------------------------------------------------
void make_leader_info(Leader* u, int32_t move) {
    u->info = {guest::to_guest(static_cast<ThingInfo*>(make_leader_info()))};
    begin(u, move);
    u->info->armour = 0.2f;
}
bool expand_leader_plan(Leader* u) {
    if (expand_hard_core_plan(u)) return true;
    Plan& p = u->plan.current();
    if (!p.expandable || doing(p) == Action::GetDope) return true;
    if (doing(p) != Action::AttackShoot) return false;
    const Thing* const t = target_of(p);
    return !t || go_there(u, p, t->info->x, t->info->y, weapons().gun->attack_range);
}
int32_t shoot_as_leader(Leader* u, float motivation, int32_t number, bool fast) {
    constexpr int32_t kDrawGun = 29;
    Thing* const t = things_world()->thing(number);
    if (!t || !has(t, status::kAlive) || u->unit().weapon == 0 || u->unit().ammo == 0) return kNoMove;
    if (t->info->is_building() && action_of(t) == kWrecked) return kNoMove;
    if (distance_from(u, number) >= weapons().gun->attack_range) return u->walk_to_thing(motivation, number, fast);
    const ThingInfo& own = *u->info;
    const int32_t turn = direction_to_thing(number, own.x, own.y, own.direction & 7);
    if (turn != 0) return turn > 0 ? kStepRight : kStepLeft;
    if (!has(u, status::kGunDrawn)) return kDrawGun;
    u->set_direction(own.direction & 7);
    nearest_cell(t, own.x, own.y, &u->goal_x, &u->goal_y);
    return kShoot;
}
void after_loading_leader(Leader* u) {
    after_loading(u);
    LeaderInfo& l = u->leader();
    for (int32_t i = 0; i < l.group_size;) {      // only his own men stay
        HardCore* const man = as<HardCore>(things_world()->thing(l.group[i]));
        if (man && man->owner() == u->owner()) {
            ++i;
            continue;
        }
        for (int32_t k = i + 1; k < l.group_size; ++k) l.group[k - 1] = l.group[k];
        --l.group_size;
    }
}

// ---- owners of shops ------------------------------------------------------------------------------------
namespace {
void go_back_in(ShopOwner* u) {
    u->watch_time = -1;
    notify::entered(things_world(), number_of(u), u->shop);
    u->info->status &= ~kOnWatch;
}
} // namespace
void answer_as_shop_owner(Brain* b) {
    constexpr int32_t kWatches = 12;              // steps
    auto* const u = static_cast<ShopOwner*>(unit_of(b));
    Building* const shop = as<Building>(things_world()->thing(u->shop));
    if (!shop) return;
    const auto stay = [u] { u->remember(make_plan(plans::kHold, 0, 0, 1, false)); };
    if (action_of(shop) != 0) {                   // it burns or is wrecked
        u->attackers.clear();
        if (has(u, kOnWatch)) go_back_in(u);
        return stay();
    }
    if (const int32_t attacker = take_attacker(shop); attacker != 0 && std::ranges::find(u->attackers, attacker) == u->attackers.end()) u->attackers.append(attacker);
    if (u->attackers.count > 0) {
        if (!has(u, kOnWatch)) {
            notify::left(things_world(), number_of(u), u->shop);
            u->info->status |= kOnWatch;
        }
        u->remember(make_plan(plans::kAttackShoot, u->attackers[0], 0, 1, false));
        u->watch_time = kWatches;
        return;
    }
    if (u->watch_time > 0) --u->watch_time;
    if (u->watch_time == 0 && has(u, kOnWatch)) go_back_in(u);
    stay();
}
void give_up_shop_owner_plan(ShopOwner* u, Plan* p) {
    if (doing(*p) == Action::AttackShoot && u->attackers.count > 0 && p->target == u->attackers[0]) u->attackers.erase(0);
    give_up_plan(u, p);
}
int32_t shoot_as_shop_owner(ShopOwner* u, float, int32_t number, bool) {
    const Building* const shop = as<Building>(things_world()->thing(u->shop));
    Thing* const t = things_world()->thing(number);
    if (!shop || !t || !has(t, status::kAlive) || t->container()) return kNoMove;
    const int32_t away = distance_from(u, number);
    if (away >= port::virtual_call<Weapon*>(u, 101)->attack_range) return kNoMove;
    const int32_t ahead = ((shop->info->direction & 7) + 4) % 8; // he stands in the door and turns by one step at most
    const int32_t turn = direction_to_thing(number, u->info->x, u->info->y, uint8_t(ahead));
    u->set_direction(uint8_t(turn > 0 ? (ahead + 1) % 8 : turn < 0 ? (ahead + 7) % 8 : ahead));
    u->goal_x = t->info->x;
    u->goal_y = t->info->y;
    u->unit().ammo = 1;
    return kShoot;
}
bool find_shop(ShopOwner* u, KnowledgeMap* cells) {
    u->shop = 0;
    const int32_t number = cells->thing(u->info->x, u->info->y);
    if (number == 0) return true;
    u->shop = number;
    // Fault of the original: it crashes when something else stands there, for instance after loading an owner who is outside of his shop.
    ContainerThing* const shop = as<ContainerThing>(things_world()->thing(number));
    if (!shop) return true;
    remove_thing(things_world()->map.get(), u);
    shop->enter(u);
    notify::entered(things_world(), number_of(u), u->shop);
    return true;
}
void daze_shop_owner(ShopOwner* u, float strength) {
    UnitInfo& i = u->unit();
    if (!below(i.consciousness, 0)) i.consciousness = float(i.consciousness - (1.0 - i.armour) * strength);
}
} // namespace hgn::logic
