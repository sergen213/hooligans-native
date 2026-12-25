#include "opponents/master_mind.h"
#include <cmath>
#include <limits>

namespace hgn::opponents {
namespace {
constexpr int32_t kPoliceman = 5, kRiotPoliceman = 6;
}
void SelfDefenceTask::construct() {
    construct_as(kTable);
    attackers = {};
    idle = 0;
}
void SelfDefenceTask::construct_against(const Numbers* against) {
    construct_as(kTable);
    set(attackers, copy_numbers(against));
    idle = 0;
}
void SelfDefenceTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Attackers", attackers.get());
}
void SelfDefenceTask::add_commands_against(KnownUnit* u) {
    add(CommandOf<construct_shoot>::make(bot.get(), this, u));
    add(CommandOf<construct_attack>::make(bot.get(), this, u));
}
bool SelfDefenceTask::start() {
    if (!Own::start(this)) return false;
    if (!attackers) set(attackers, create_numbers());
    for (int32_t i = 0; i < attackers->count; ++i) if (KnownUnit* const u = master_mind()->unit((*attackers)[i])) add_commands_against(u);
    gas = {};
    idle = 0;
    return true;
}
void SelfDefenceTask::notice(KnownUnit*, Event e, int32_t who) {
    if (e != Event::Attacked) return;
    for (const int32_t n : *attackers) if (n == who) return;
    KnownUnit* const u = master_mind()->unit(who);
    if (!u) return;
    attackers->append(u->number());
    add(CommandOf<construct_shoot>::make(bot.get(), this, u));
}
void SelfDefenceTask::forget_beaten() {
    Pointers<Command>& all = list_of(commands.get());
    for (int32_t i = 0; i < all.count; ++i) {
        ThingCommand* const against = as_thing_command(all[i]);
        if (against) {
            if (const KnownUnit* const u = as_unit(against->thing.get()); u && is_out_of_fight(u)) against->release_all();
            if (!against->thing->is_gone()) continue;
            const int32_t number = against->thing->number();
            for (int32_t n = 0; n < attackers->count; ++n) if ((*attackers)[n] == number) { attackers->erase(n); break; }
        } else if (!as_command<Command>(all[i], command_type::kFlee)) continue;
        all.erase(i--);
    }
}
void SelfDefenceTask::throw_gas(int32_t x, int32_t y) {
    constexpr float kBestDistance = 225;          // squared
    // The original looks for its last order to take it back, but its search never finds one.
    Command* const c = CommandOf<construct_gas>::make(bot.get(), this, x, y);
    set(gas, c);
    add(c);
    KnownUnit* thrower = nullptr;
    float least = std::numeric_limits<float>::max();
    for (int32_t i = 0; i < people(); ++i) {
        KnownUnit* const u = person(i);
        if (!u || u->kind() != kRiotPoliceman) continue;
        // A fault of the original: the order has no place, so this is the distance to (-1, -1).
        const int32_t dy = gas->y() - u->y();
        const double off = std::abs(double(kBestDistance) - distance_squared(gas->x() - u->x(), dy));
        if (off >= least) continue;
        thrower = u;
        least = float(off);
    }
    if (!thrower) return;
    gas->add(thrower, true);
    variable<int32_t>(original::kLastGas) = master_mind()->time;
}
Command* SelfDefenceTask::choose_command(KnownUnit* u) const {
    Command* best = nullptr;
    float most = std::numeric_limits<float>::lowest();
    const auto consider = [&](std::string_view type, auto row, auto value) {
        for (int32_t i = 0; i < commands->size(); ++i) {
            auto* const c = as_command<ThingCommand>((*commands)[i], type);
            if (!c || is_out_of_fight(c->thing.get())) continue;
            const int32_t dy = c->y() - row(), dx = c->x() - u->x();
            const double v = value(c, double(dx * dx + 1 + dy * dy));
            if (!(v > most)) continue;
            best = c;
            most = float(v);
        }
    };
    if (u->kind() == kPoliceman) consider(command_type::kShoot, [&] { return u->y(); }, [&](const ThingCommand* c, double distance) {
        const double v = 10 / distance;
        return c == u->command.get() ? v : v / (c->size() + 1);
    });
    // A fault of the original: it takes the column of the policeman for his row.
    if (!u->command) consider(command_type::kAttack, [&] { return u->x(); }, [](const ThingCommand* c, double distance) {
        return 1 / distance / (c->size() + 1.0) * static_cast<const UnitInfo&>(*c->thing->info).consciousness;
    });
    return best;
}
bool SelfDefenceTask::step() {
    constexpr int32_t kBetweenGas = 100, kTooNear = 10, kInReach = 625, kStepBack = 5; // the middle two are squared distances
    if (!Own::step(this)) return false;
    forget_beaten();
    int32_t x = 0, y = 0, count = 0;
    for (const int32_t n : *attackers) {
        KnownUnit* const u = master_mind()->unit(n);
        if (!u || is_out_of_fight(u)) continue;
        x += u->x();
        y += u->y();
        ++count;
    }
    ++idle;
    if (count < 1) return true;
    x /= count;
    y /= count;
    if (master_mind()->time - variable<int32_t>(original::kLastGas) > kBetweenGas) throw_gas(x, y);
    for (int32_t i = 0; i < people(); ++i) {
        KnownUnit* const u = person(i);
        if (!u || u->command.get() == gas.get()) continue;
        const int32_t dy = y - u->y(), dx = x - u->x(), distance = distance_squared(dx, dy);
        if (distance < kTooNear && u->kind() != kRiotPoliceman) {
            const auto away = [](int32_t from, int32_t d) { return from - (kStepBack - std::abs(d)) * ((d > 0) - (d < 0)); };
            const int32_t at_y = u->y();
            Command* const flee = CommandOf<construct_flee>::make(bot.get(), this, away(u->x(), dx), away(at_y, dy));
            add(flee);
            flee->add(u, true);
            idle = 0;
        } else if (distance < kInReach) {
            Command* const c = choose_command(u);
            if (!c) continue;
            if (u->command.get() != c) c->add(u, true);
            idle = 0;
        }
    }
    return true;
}
} // namespace hgn::opponents
