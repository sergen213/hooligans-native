#include "logic/combat.h"
#include "logic/events.h"
#include "logic/things.h"

namespace hgn::logic {
namespace {
constexpr int32_t kBloodySpot = 1, kSparks = 2;   // kinds of notify::hit
constexpr int32_t kSeen = 1, kFlirt = 4;          // kinds of notices
enum Splash : int32_t { kTarget = 0, kGas = 1, kFire = 2, kNothing = 7, kCrackSafe = 8 };
constexpr int32_t kHidden = 0, kBullet = 3, kThrown = 7; // projectiles

Player* owner_of(const Logic* l, Thing* t) { return l->player(t->owner()); }
void count(Player* p, Param which) {
    if (p) p->add(which, 1);
}
template <class T> T* thing_as(const Logic* l, int32_t number) { return as<T>(l->thing(number)); }

constexpr port::Original<GameObject*(void*)> construct_fire{"logix", 0x1001b5a0}, construct_gas{"logix", 0x1001c0d0};
constexpr port::Original<void(GameObject*, int32_t)> set_fire_range{"logix", 0x1001b5d0}, set_gas_range{"logix", 0x1001c2d0};
constexpr port::Original<void(GameObject*, Map*, bool)> mark_fire{"logix", 0x1001b6c0}, mark_gas{"logix", 0x1001c230};
constexpr port::Original<void(Cup*, int32_t)> give_cup{"logix", 0x1001bcb0};
constexpr port::Original<void(Bank*, Suit*)> open_safe{"logix", 0x10004410};
} // namespace

// ---- weapons --------------------------------------------------------------------------------------------
bool use_weapon(Logic* l, Unit* u, Weapon* w, int32_t x, int32_t y) {
    if (distance(x, y, u->info->x, u->info->y) > w->attack_range) return false;
    if (w->uses_ammo && !use_ammo(u)) return false;
    event::use_weapon(l, w, u->info->number, x, y, uint32_t(w->execution_time));
    return true;
}
void weapon_goes_off(Logic* l, Weapon* w, int32_t unit, int32_t x, int32_t y) {
    const Thing* const t = l->thing(unit);
    if (!t) return;                               // the original crashes here
    const ThingInfo& from = *t->info;
    const int32_t projectile = w->projectile;
    const bool visible = projectile != kHidden && projectile != kBullet;
    if (visible) notify::shot(l, from.x, from.y, x, y, projectile);
    const int32_t steps = visible && projectile != kThrown ? distance(x, y, from.x, from.y) : w->impact_time;
    event::impact(l, w, unit, x, y, uint32_t(steps));
}

namespace {
void hit_target(Logic* l, Weapon* w, Thing* attacker, int32_t number, int32_t x, int32_t y) {
    const int32_t target = number_at(l->map.get(), x, y), from_x = attacker->info->x, from_y = attacker->info->y;
    if (target == 0) return;
    float scale = 1;
    if (Unit* const u = as<Unit>(attacker)) {
        if (UnitKind(u->info->picture) != UnitKind::Leader) scale = float(port::virtual_call<double>(u, 106)); // the more anger the harder
        port::virtual_call<void>(u, 107, w);
    }
    const float health = float(double(w->health_damage) * scale), consciousness = float(double(w->consciousness_damage) * scale);
    damage(l, target, health, consciousness, from_x, from_y, number);
}
void splash(Logic* l, Weapon* w, const Thing* attacker, int32_t number, int32_t x, int32_t y, int32_t kind) {
    const int32_t from_x = attacker->info->x, from_y = attacker->info->y;
    NumberList hit;
    const float health = w->health_damage, strength = float(double(w->consciousness_damage) + health), range = w->splash_range;
    things_within(l->map.get(), x, y, int32_t(range), 0, &hit);
    for (int32_t i = 0; i < hit.count; ++i) {
        const Thing* const t = l->thing(hit[i]);
        if (!t) continue;
        const float away = float(distance(t->info->x, t->info->y, x, y));
        const double share = std::min(double(away) / range, 1.0);
        const float effect = float(1.0 - share * share);
        event::hurt(l, hit[i], float(double(w->health_damage) * effect), float(double(w->consciousness_damage) * effect), from_x, from_y, number, uint32_t(int32_t(away)));
    }
    notify::impact(l, x, y, strength, kind);
}
// Tear gas and fire have the same members.
void spread(Logic* l, GameObject* cloud, const Weapon* w, int32_t x, int32_t y, const port::Original<void(GameObject*, int32_t)>& set_range,
    const port::Original<void(GameObject*, Map*, bool)>& mark) {
    TearGas* const g = static_cast<TearGas*>(cloud);
    g->x = x;
    g->y = y;
    set_range(g, int32_t(w->splash_range));
    mark(g, l->map.get(), true);
    if (l->propagators->items.resize(l->propagators->items.count + 1, 4)) l->propagators->begin()[l->propagators->items.count - 1] = {guest::to_guest(cloud)};
}
void crack_safe(Logic* l, Thing* thief, int32_t x, int32_t y) {
    const int32_t number = number_at(l->map.get(), x, y);
    Bank* const bank = number ? thing_as<Bank>(l, number) : nullptr;
    if (Suit* const suit = bank ? as<Suit>(thief) : nullptr) open_safe(bank, suit);
}
} // namespace
void weapon_arrives(Logic* l, Weapon* w, int32_t unit, int32_t x, int32_t y) {
    Thing* const attacker = l->thing(unit);
    if (!attacker) return;                        // the original crashes here
    const auto show = [&](int32_t kind) { notify::impact(l, x, y, float(double(w->consciousness_damage) + w->health_damage), kind); };
    switch (const int32_t kind = w->splash_kind) {
    case kTarget: hit_target(l, w, attacker, unit, x, y); break;
    case kGas: spread(l, construct_gas(allocate<TearGas>()), w, x, y, set_gas_range, mark_gas); show(kGas); break;
    case kFire: spread(l, construct_fire(allocate<Fire>()), w, x, y, set_fire_range, mark_fire); break;
    case kNothing: break;
    case kCrackSafe: crack_safe(l, attacker, x, y); show(kCrackSafe); break;
    default:
        if (kind > 0 && kind <= 9) splash(l, w, attacker, unit, x, y, kind);
    }
}

namespace {
// Counts for both players who was killed or wrecked. false: nobody is responsible, then nothing more happens.
bool count_loss(Logic* l, Thing* t, Thing* attacker) {
    Player* const victim = owner_of(l, t);
    Player* killer = attacker ? owner_of(l, attacker) : nullptr; // without an attacker the original crashes
    if (!killer) {
        const auto* const hired = as<Suit>(attacker);
        killer = hired ? l->player(hired->employer) : nullptr;
        if (!killer) return false;
    }
    if (as<Unit>(t)) {
        killer->add(killer == victim ? Param::Suicides : Param::Frags, 1);
        count(victim, Param::Deaths);
    } else if (as<Building>(t)) {
        count(victim, Param::BuildingsLost);
        killer->add(Param::BuildingsWrecked, 1);
    } else killer->add(as<Car>(t) ? Param::CarsWrecked : Param::ObjectsWrecked, 1);
    return true;
}
void hurt_people_inside(Logic* l, ContainerThing* c, float health, float consciousness, int32_t from_x, int32_t from_y, int32_t attacker) {
    const double through = 1.0 - c->info->armour;
    const float their_health = float(health * through * 0.25), their_consciousness = float(consciousness * through * 0.25);
    int32_t number;
    for (int32_t i = 0; (number = occupant_number(c, i)) != 0; ++i) damage(l, number, their_health, their_consciousness, from_x, from_y, attacker);
    const ThingInfo& info = *c->info;
    if (!info.ground) {
        notify::hit(l, info.x, info.y + 1, health, kSparks);
        return;
    }
    int32_t x = 0, y = 0;
    for (int32_t i = 0; info.ground->point(info.direction & 7, i, x, y); ++i) notify::hit(l, info.x + x, info.y + y + 1, health, kSparks);
}
} // namespace
void damage(Logic* l, int32_t number, float health, float consciousness, int32_t from_x, int32_t from_y, int32_t attacker) {
    Thing* const t = l->thing(number);
    if (!t) return;
    if (port::virtual_call<bool>(t, 58, health)) { // it did not survive
        if (!count_loss(l, t, l->thing(attacker))) return;
        if (t->info->status & status::kExplosive) weapon_arrives(l, l->weapons->explosion.get(), attacker, t->info->x, t->info->y);
    }
    if (Unit* const u = as<Unit>(t)) {
        if (l->cup && u->info->status & status::kHasCup) { // whoever hits from close by takes it
            const int32_t dx = u->info->x - from_x, dy = u->info->y - from_y;
            if (dx * dx + dy * dy < 3) give_cup(static_cast<Cup*>(l->cup.get()), attacker);
        }
        port::virtual_call<void>(u, 90, consciousness);
        port::virtual_call<void>(u, 59, health, attacker);
        const float size = float(double(health) * 2.37f);
        notify::hit(l, u->info->x, u->info->y, size > 1 ? 1 : size, kBloodySpot);
        return;
    }
    port::virtual_call<void>(t, 59, health, attacker);
    if (ContainerThing* const c = as<ContainerThing>(t)) hurt_people_inside(l, c, health, consciousness, from_x, from_y, attacker);
}

// ---- what others notice ---------------------------------------------------------------------------------
constexpr int32_t kHearing = 8;                   // cells
bool hear_flirt(Logic* l, Unit* u) {
    if (!as<Chick>(u)) return true;
    NumberList near;
    things_around(l->map.get(), u, kHearing, kHearing, &near);
    for (int32_t i = 0; i < near.count; ++i) {
        Thing* const t = l->thing(near[i]);
        if (Unit* const other = as<Unit>(t)) notice(other, u->info->number, kFlirt, 0);
        else if (ContainerThing* const c = as<ContainerThing>(t))
            for (int32_t j = 0; Thing* const inside = occupant(c, j); ++j) notice(static_cast<Unit*>(inside), u->info->number, kFlirt, 0);
    }
    return true;
}
bool hear_chant(Logic* l, Unit* u) {
    if (!as<Leader>(u)) return true;
    NumberList near;
    things_around(l->map.get(), u, kHearing, kHearing, &near);
    for (int32_t i = 0; i < near.count; ++i)
        if (Unit* const other = thing_as<Unit>(l, near[i])) notice(other, u->info->number, kSeen, 0);
    return true;
}

// ---- collisions -----------------------------------------------------------------------------------------
bool can_move(Logic* l, Thing* t, int32_t x, int32_t y, uint8_t direction) { return t->container() || move_on_map(l->map.get(), t, x, y, direction); }

namespace {
void run_over(Logic* l, Thing* moving, Car* car, Unit* u, int32_t x, int32_t y) {
    event::gore(l, x, y, 2, 1, 4);
    const bool tram = car->kind() == CarKind::Tram; // nobody is responsible for it
    Player* const victim = owner_of(l, u);
    Player* const killer = owner_of(l, &car->thing);
    if (victim && victim == killer) victim->add(Param::Suicides, 1);
    else if (killer && !tram) killer->add(Param::Frags, 1);
    count(victim, Param::Deaths);
    constexpr int32_t kRunOver = 5;
    if (!tram) notify::sign(l, u->owner(), u->info->number, kRunOver, car->number());
    u->die();
    if (!tram) port::virtual_call<bool>(moving, 58, 0.1f);
}
// Both cars suffer from the health of the other one, more if it is armoured.
float force(const ThingInfo& i) { return float(i.health / (double(1.05f) - i.armour)); }
bool push_away(Logic* l, Car* tram, Pushable* object) {
    if (const Thing* const t = object->thing(); t && t->info->status & status::kAlive) {
        const ThingInfo& i = *t->info;
        damage(l, i.number, force(i), 0, tram->thing.info->x, tram->thing.info->y, tram->number());
    }
    return port::virtual_call<bool>(object, 2, tram);
}
} // namespace
bool collide(Logic* l, Thing* moving, int32_t number, int32_t x, int32_t y) {
    Car* car = nullptr;
    for (; moving->info->number != number; ) {
        car = as<Car>(moving);
        if (car) break;
        const auto* const object = as<PushableThing>(moving); // whoever pushes it is allowed to be there
        moving = object ? l->thing(object->pushable.pusher) : nullptr;
        if (!moving) return false;
    }
    if (!car) return true;
    Thing* const other = l->thing(number);
    if (Unit* const u = as<Unit>(other)) {
        run_over(l, moving, car, u, x, y);
        return true;
    }
    if (Pushable* const object = as<Pushable>(other); object && car->kind() == CarKind::Tram) return push_away(l, car, object);
    if (Car* const second = as<Car>(other)) {
        const ThingInfo &a = *car->thing.info, &b = *second->thing.info;
        damage(l, car->number(), force(a), 0, b.x, b.y, second->number());
        damage(l, second->number(), force(b), 0, a.x, a.y, car->number());
    }
    return false;
}

// ---- doors ----------------------------------------------------------------------------------------------
bool leave_container(Logic* l, Unit* u, int32_t x, int32_t y) {
    ContainerThing* const c = u->container();
    if (!c || number_at(l->map.get(), x, y) != 0 || !port::virtual_call<bool>(c, 89, u)) return false;
    c->leave(u);
    add_thing(l->map.get(), u);
    const uint8_t direction = u->info->direction & 7;
    if (!u->container()) move_on_map(l->map.get(), u, x, y, direction);
    notify::left(l, u->info->number, c->info->number);
    return true;
}
bool kick_door(Logic* l, Unit* u, Building* b) {
    if (!port::virtual_call<bool>(b, 96, 0.1f)) return true;
    Player* const p = (*l->players)[u->owner()];
    if (!p) return true;
    p->pay(port::virtual_call<int32_t>(b, 97));
    static constexpr int32_t kWrecked[] = {28, 29, 30, 32, 31, 33}; // values of the player, by kind of the building
    if (const int32_t kind = b->info->building_kind; kind >= 1 && kind <= 6) p->add(kWrecked[kind - 1], 1);
    return true;
}
namespace {
ContainerThing* door_at(const Logic* l, int32_t x, int32_t y) { return thing_as<ContainerThing>(l, number_at(l->map.get(), x, y)); }
bool carries_cup(const Logic* l, const Unit* u) { return l->cup && u->info->status & status::kHasCup; }
} // namespace
bool enter_door(Logic* l, Unit* u, int32_t x, int32_t y) {
    ContainerThing* const c = door_at(l, x, y);
    if (!c || !c->admits(u) || carries_cup(l, u)) return false;
    remove_thing(l->map.get(), u);
    c->enter(u);
    constexpr int32_t kEnter = 9;
    const uint8_t steps = uint8_t(u->move_at(kEnter)->duration(u->info->picture, u->info->direction & 7));
    event::enter(l, u->info->number, c->info->number, uint32_t(steps - 1));
    return true;
}
bool burgle_door(Logic* l, Unit* u, int32_t x, int32_t y) {
    ContainerThing* const c = door_at(l, x, y);
    if (!c || !port::virtual_call<bool>(c, 91, u) || carries_cup(l, u)) return false;
    constexpr int32_t kBurgle = 22;
    event::pick_lock(l, u->info->number, c->info->number, uint8_t(u->move_at(kBurgle)->duration(u->info->picture, u->info->direction & 7)));
    return true;
}
void open_door(Logic* l, int32_t building, int32_t burglar) {
    Unit* const u = thing_as<Unit>(l, burglar);
    ContainerThing* const c = thing_as<ContainerThing>(l, building);
    if (!u || !c) return;
    Building* const b = u->owner() ? as<Building>(c) : nullptr;
    if (Player* const p = b ? (*l->players)[u->owner()] : nullptr) {
        constexpr int32_t kBurglaries = 35;
        p->pay(port::virtual_call<int32_t>(b, 97));
        p->add(kBurglaries, 1);
    }
    remove_thing(l->map.get(), u);
    u->set_x(c->entrance_x());
    u->set_y(c->entrance_y());
    c->enter(u);
    notify::entered(l, burglar, building);
}
} // namespace hgn::logic
