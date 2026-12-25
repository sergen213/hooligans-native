#include "opponents/tasks.h"
#include "opponents/game.h"
#include <cmath>

namespace hgn::opponents {
namespace {
using logic::UnitKind;
bool is_kind(const KnownUnit* u, UnitKind k) { return u->kind() == int32_t(k); }
bool is_captive(const KnownThing* t) { return t->info->status & status::kArrested; }
bool is_inside(const KnownThing* t) { return t->info->status & status::kInside; }
double consciousness_of(const ThingCommand* c) { return static_cast<const UnitInfo&>(*c->thing->info).consciousness; }
template <class A, class B> int32_t squared_distance(A* a, B* b) { // of things or commands
    const int32_t dy = a->y() - b->y();
    return distance_squared(a->x() - b->x(), dy);
}
// Gives the best command to somebody who has none. value: a function that returns kNever for impossible ones.
template <class Value> ThingCommand* best_of(const Task* t, Value value) {
    ThingCommand* best = nullptr;
    float most = kNever;
    for (int32_t i = 0; i < t->commands->size(); ++i) {
        ThingCommand* const c = as_thing_command((*t->commands)[i]);
        if (!c) continue;
        const double v = value(c);
        if (!(v > most)) continue;
        best = c;
        most = float(v);
    }
    return best;
}
} // namespace

// ---- attack ----------------------------------------------------------------------------------------------
void AttackTask::add_commands_against_vehicle(KnownVehicle* v) {
    command<construct_attack_vehicle>(v);
    command<construct_throw_molotov>(v);
    command<construct_shoot>(v);
}
void AttackTask::add_commands(KnownUnit* u) {
    command<construct_attack>(u);
    command<construct_throw_molotov>(u);
    command<construct_shoot>(u);
    if (!is_inside(u)) return;
    const KnownSector* const s = u->sector();
    if (!s) return;
    const auto is_target = [&](const KnownVehicle* v) {
        for (int32_t i = 0; i < commands->size(); ++i)
            if (const ThingCommand* const c = as_command<ThingCommand>((*commands)[i], command_type::kAttackVehicle); c && c->thing.get() == v) return true;
        return false;
    };
    for (int32_t i = 0; KnownVehicle* const v = s->vehicle(i); ++i) {
        if (!v->contains(u) || is_target(v)) continue;
        add_commands_against_vehicle(v);
        return;
    }
}
bool AttackTask::start() {
    if (!Own::start(this) || !targets) return false;
    const MasterMind* const m = master_mind();
    const int32_t count = targets->count;
    for (int32_t i = 0; i < count; ++i) {
        const int32_t n = (*targets)[i];
        if (KnownVehicle* const v = m->vehicle(n)) add_commands_against_vehicle(v);
        else if (KnownUnit* const u = m->unit(n)) add_commands(u);
    }
    wait = 0;
    return true;
}
double AttackTask::threat_of(KnownThing* t) const {
    const ThingInfo& i = *t->info;
    if (!i.owner || i.armour >= 1) return 0;
    const auto weakness = float((1.0 - i.armour) / i.health);
    double threat = weakness;
    if (const KnownUnit* const known = as_unit(t)) {
        const UnitInfo& u = known->unit();
        const int32_t weapon = u.ammo ? 0 : u.weapon;
        const float health = game::weapon_health_damage(u.picture, weapon);
        threat = (double(game::weapon_consciousness_damage(u.picture, weapon)) + health) * weakness;
    }
    return i.owner == team() ? -threat : threat;
}
// What burns: enemies are good, own people count twice as much.
double AttackTask::value_of_molotov(KnownThing* target, const KnownUnit* thrower) const {
    static constexpr int32_t kReach[] = {0, 4, 25, 64}; // squared, by the grade of the weapon
    const int32_t reach = kReach[thrower->unit().weapon & 3];
    float sum = 0;
    double exact = 0;                             // the last sum before it was stored
    const auto add = [&](const Numbers& units, auto change) {
        for (int32_t i = 0; i < units.count; ++i) {
            exact = sum;
            KnownUnit* const u = master_mind()->unit(units[i]);
            if (!u) continue;
            const int32_t distance = squared_distance(u, target);
            if (distance > reach) continue;
            exact = change(threat_of(u), distance + 1.0);
            sum = float(exact);
        }
    };
    add(*assignment, [&](double threat, double distance) { return sum - threat * -2.0 / distance; });
    add(*targets, [&](double threat, double distance) { return float(threat) / distance + sum; });
    return exact;
}
double AttackTask::value_of(ThingCommand* c, const KnownUnit* attacker) const {
    if (c->thing->is_gone()) return kNever;
    const auto threat = float(threat_of(c->thing.get()));
    const int32_t ammo = attacker->unit().ammo;
    double value = threat;
    if (as_command<Command>(c, command_type::kAttack)) {}
    else if (as_command<Command>(c, command_type::kMolotov)) value = is_kind(attacker, UnitKind::Hooligan) && ammo > 0 ? value_of_molotov(c->thing.get(), attacker) : kNever;
    else if (as_command<Command>(c, command_type::kShoot)) value = wait <= 0 && is_kind(attacker, UnitKind::Leader) && ammo > 0 ? double(ammo) * threat : kNever;
    else if (as_command<Command>(c, command_type::kAttackVehicle)) value = double(static_cast<const KnownContainer&>(*c->thing).people()) * threat;
    return value / (c->size() + 1);
}
bool AttackTask::step() {
    constexpr int32_t kBetweenShots = 150;
    if (wait > 0) --wait;
    if (!Own::step(this)) return false;
    Pointers<Command>& all = list_of(commands.get());
    for (int32_t i = 0; i < all.count; ++i) if (ThingCommand* const c = as_thing_command(all[i]); c && c->thing->is_gone()) all.erase(i--);
    for_each_person([&](KnownUnit* u) {
        if (u->command) return;
        ThingCommand* best = nullptr;
        float most = kNever;
        for (int32_t i = 0; i < all.count; ++i) {
            if (ThingCommand* const c = as_thing_command(all[i])) if (const double v = value_of(c, u); v > most) {
                best = c;
                most = float(v);
            }
            if (!best) continue;
            best->add(u, true);                   // a fault of the original: already while it still looks for a better one
            if (as_command<Command>(best, command_type::kShoot)) wait = kBetweenShots;
        }
    });
    return true;
}
bool AttackTask::is_done() {
    if (!commands) return false;
    for (int32_t i = 0; i < commands->size(); ++i)
        if (const ThingCommand* const c = as_command<ThingCommand>((*commands)[i], command_type::kAttack); c && c->thing->info->health > 0) return false;
    return true;
}
void AttackTask::notice(KnownUnit* u, Event e, int32_t who) {
    if (e != Event::Attacked) Own::notice(this, u, e, who);
}

// ---- destroy ---------------------------------------------------------------------------------------------
bool DestroyTask::start() {
    if (!Own::start(this) || !targets) return false;
    const MasterMind* const m = master_mind();
    const int32_t count = targets->count;
    for (int32_t i = 0; i < count; ++i) {
        const int32_t n = (*targets)[i];
        if (KnownUnit* const u = m->unit(n)) command<construct_attack>(u);
        else if (KnownBuilding* const b = m->building(n)) {
            command<construct_loot>(b);
            command<construct_throw_molotov>(b);
        } else if (KnownVehicle* const v = m->vehicle(n)) command<construct_attack_vehicle>(v);
        else if (KnownThing* const t = m->thing(n)) {
            command<construct_destroy>(t);
            command<construct_throw_molotov>(t);
        }
    }
    return true;
}
bool DestroyTask::step() {
    constexpr double kMolotov = 5;
    if (!Own::step(this)) return false;
    drop_destroyed_targets();
    for_each_person([&](KnownUnit* u) {
        if (u->command) return;
        ThingCommand* const best = best_of(this, [&](ThingCommand* c) -> double {
            const int32_t people = c->size() + 1;
            if (as_command<Command>(c, command_type::kMolotov)) return is_kind(u, UnitKind::Hooligan) && u->unit().ammo > 0 ? kMolotov / people : kNever;
            const ThingInfo& i = *c->thing->info;
            if (!(i.health > 0)) return kNever;
            return (i.armour >= 1 ? 0 : (1.0 - i.armour) / i.health) / people;
        });
        if (best) best->add(u, true);
    });
    return true;
}

// ---- throw bricks ----------------------------------------------------------------------------------------
void BrickTask::list_properties(Texts* names, Texts* values) {
    list_targets(names, values);
    add_property(names, values, "Pile", pile);
}
int32_t BrickTask::set_property(int32_t place, const char* text) {
    if (place != 1 && place != 2) return Own::set_property(this, place, text);
    if (place == 1) replace_targets(text);
    else pile = std::atoi(text);
    Task::stop();
    return place - 1;
}
bool BrickTask::start() {
    if (!Own::start(this) || !targets) return false;
    const int32_t count = targets->count;
    for (int32_t i = 0; i < count; ++i) if (KnownUnit* const u = master_mind()->unit((*targets)[i])) command<construct_throw_brick>(u);
    return true;
}
bool BrickTask::step() {
    if (!Own::step(this)) return false;
    Pointers<Command>& all = list_of(commands.get());
    for (int32_t i = 0; i < all.count; ++i) {
        ThingCommand* const c = as_command<ThingCommand>(all[i], command_type::kBrick);
        if (!c) continue;
        const bool is_down = !(consciousness_of(c) > 0), is_dead = !(c->thing->info->health > 0);
        if (is_down || is_inside(c->thing.get())) c->release_all();
        if (!is_down || !is_dead) continue;
        base::destroy_object(c);
        all.put(i, nullptr);
    }
    for_each_person([&](KnownUnit* u) {
        if (u->command) return;
        ThingCommand* const best = best_of(this, [](ThingCommand* c) -> double {
            const double consciousness = consciousness_of(c);
            if (!as_command<Command>(c, command_type::kBrick) || !(consciousness > 0) || is_inside(c->thing.get())) return kNever;
            return (1.0 - c->thing->info->armour) / consciousness / (c->size() + 1);
        });
        if (best) best->add(u, true);
    });
    return true;
}
bool BrickTask::is_done() {
    for (int32_t i = 0; i < commands->size(); ++i)
        if (const ThingCommand* const c = as_command<ThingCommand>((*commands)[i], command_type::kBrick); c && consciousness_of(c) > 0) return false;
    return true;
}

// ---- arrest ----------------------------------------------------------------------------------------------
void ArrestTask::list_properties(Texts* names, Texts* values) {
    list_targets(names, values);
    add_property(names, values, "Prison", prison_number);
}
int32_t ArrestTask::set_property(int32_t place, const char* text) {
    if (place != 1 && place != 2) return Own::set_property(this, place, text);
    if (place == 1) replace_targets(text);
    else prison_number = std::atoi(text);
    Task::stop();
    if (bot) Task::start();                       // the original crashes without one
    return place - 1;
}
bool ArrestTask::start() {
    if (!Own::start(this) || !targets) return false;
    set(prison, prison_number ? master_mind()->thing(prison_number) : master_mind()->prison.get());
    if (!prison) return false;
    for (const int32_t n : *targets) if (KnownUnit* const u = master_mind()->unit(n)) command<construct_arrest>(u, prison.get());
    return true;
}
bool ArrestTask::has_prisoner(const KnownThing* t) const { return static_cast<const KnownContainer&>(*prison).contains(t); }
double ArrestTask::value_of(ThingCommand* c, KnownUnit* u) {
    const auto near = float(10.0 / (squared_distance(c, u) + 1));
    const double near_prison = std::sqrt(double(squared_distance(prison.get(), c))) + 1.0;
    const auto value = float((consciousness_of(c) + 0.5) * (near - -10.0 / near_prison));
    const Criminal* const known = master_mind()->criminal(c->thing->number());
    return (known ? arc_tangent_times(known->crime, kTwoByPi) + value : value) / (c->size() + 1);
}
bool ArrestTask::step() {
    if (!Own::step(this)) return false;
    Pointers<Command>& all = list_of(commands.get());
    for (int32_t i = 0; i < all.count; ++i) {
        auto* const c = static_cast<ThingCommand*>(all[i]);
        if (is_captive(c->thing.get()) && has_prisoner(c->thing.get())) c->release_all();
        else if (c->thing->is_gone()) {
            c->release_all();
            all.erase(i--);
        }
    }
    for_each_person([&](KnownUnit* u) {
        if (u->command) return;
        ThingCommand* best = nullptr;
        float most = kNever;
        for (int32_t i = 0; i < all.count; ++i) {
            auto* const c = static_cast<ThingCommand*>(all[i]);
            if (!is_captive(c->thing.get())) if (const double v = value_of(c, u); v > most) {
                best = c;
                most = float(v);
            }
            if (best) best->add(u, true);         // a fault of the original: already while it still looks for a better one
        }
    });
    return true;
}
// A fault of the original: it is not done while a target is in the prison.
bool ArrestTask::is_done() {
    for (const int32_t n : *targets) if (const KnownUnit* const u = master_mind()->unit(n); u && (!is_captive(u) || has_prisoner(u))) return false;
    return true;
}
} // namespace hgn::opponents
