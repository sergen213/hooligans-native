#include "opponents/tasks.h"
#include "opponents/game.h"
#include <limits>

namespace hgn::opponents {
namespace {
constexpr int32_t kSuit = int32_t(logic::UnitKind::Suit), kSuitHangout = 7; // the bomber, and the kind of building where he waits
constexpr int32_t kBomberOrdered = -1;
} // namespace
KnownBuilding* find_suit_shop() {
    const MasterMind* const m = master_mind();
    for (int32_t i = 0; i < m->things->count; ++i)
        if (KnownBuilding* const b = m->building(i); b && b->info->building_kind == kSuitHangout && static_cast<const logic::BuildingInfo&>(*b->info).suit_chick > 0) return b;
    return nullptr;
}

void BombTask::construct() {
    construct_empty(kTable);
    bomber = flee_steps = 0;
    enter_shop = {};
    approach = flight = {};
}
bool BombTask::start() {
    if (!Own::start(this) || !targets) return false;
    for (const int32_t n : *targets) if (KnownThing* const t = master_mind()->thing(n)) command<construct_bomb>(t);
    bomber = flee_steps = wait = 0;
    enter_shop = {};
    approach = flight = {};
    if (KnownBuilding* const shop = find_suit_shop()) set(enter_shop, command<construct_enter>(shop));
    find_bomber();
    return true;
}
void BombTask::find_bomber() {
    const MasterMind* const m = master_mind();
    if (bomber < 1) {
        // The original wants to take the old approach back, but its search finds the first command and leaves it alone.
        for (int32_t i = 0; i < m->things->count; ++i) {
            const KnownUnit* const u = m->unit(i);
            if (!u || u->kind() != kSuit || u->team() != team() || u->unit().ammo <= 0) continue;
            if (Task* const other = u->task(); other && other->kind() == kind()) continue;
            bomber = u->number();
            set(approach, static_cast<Command*>(command<construct_approach>(m->thing(bomber))));
            break;
        }
    }
    if (bomber <= 0) return;
    if (KnownUnit* const u = m->unit(bomber)) {   // the original crashes without him
        if (!take_into_crew(u)) { wait = 0; return; }
        ThingCommand* best = nullptr;
        float most = kNever;
        for (int32_t i = 0; i < commands->size(); ++i) {
            ThingCommand* const c = as_command<ThingCommand>((*commands)[i], command_type::kBomb);
            if (!c || c->thing->is_gone()) continue;
            const int32_t y = c->thing->y(), dy = u->y() - y, distance = distance_squared(u->x() - c->thing->x(), dy);
            const double value = 1.0 / (distance + 1.0) * c->thing->info->health;
            if (!(value > most)) continue;
            best = c;
            most = float(value);
        }
        if (best) best->add(u, true);
    }
    wait = 0;
}
bool BombTask::take_into_crew(KnownUnit* u) {
    CrewAssignment* mine = nullptr;
    for (int32_t i = 0; (mine = master_mind()->crew(i)); ++i) if (mine->task.get() == this) break;
    if (!mine) return false;
    if (u->crew.get() == mine) return true;
    if (u->crew) u->crew->remove(u);
    mine->add(u);
    if (Task* const before = u->task()) before->dismiss(u);
    assignment->append(bomber);
    return true;
}
bool BombTask::step() {
    if (flee_steps) flee();
    else if (bomber > 0) bring_bomber();
    else hire_bomber();
    return true;
}
void BombTask::flee() {
    --flee_steps;
    if (!flight) return;                          // no place is far enough; the original crashes
    for_each_person([&](KnownUnit* u) { if (u->command.get() != flight.get()) flight->add(u, true); });
    if (flee_steps) return;
    flight->release_all();
    remove_first_command();                       // meant is the flight
}
void BombTask::bring_bomber() {
    constexpr int32_t kFarEnough = 50, kFleeSteps = 300, kStepsBetweenOrders = 20;
    const MasterMind* const m = master_mind();
    KnownUnit* const suit = m->unit(bomber);
    if (!suit) return;                            // the original crashes
    if (!suit->unit().ammo) {                     // the bomb is laid
        const KnownSector* best = nullptr;
        int32_t least = 100000;
        if (const KnownSector* const here = suit->sector()) for (int32_t i = 0; const KnownSector* const s = m->sector(i); ++i) {
            if (s == here) continue;
            const int32_t d = m->distance(here->number(), s->number());
            if (d <= kFarEnough || d >= least) continue;
            best = s;
            least = d;
        }
        if (best) set(flight, static_cast<Command*>(command<construct_run>(int32_t(best->x), int32_t(best->y))));
        flee_steps = kFleeSteps;
        bomber = 0;
        return;
    }
    for_each_person([&](KnownUnit* u) { if (u->number() != bomber && u->command.get() != approach.get()) approach->add(u, false); });
    if (wait == kStepsBetweenOrders) {
        approach->issue();
        wait = 0;
    } else ++wait;
}
void BombTask::hire_bomber() {
    constexpr int32_t kPrice = 5000;
    if (!enter_shop) {
        if (KnownBuilding* const shop = find_suit_shop()) set(enter_shop, command<construct_enter>(shop));
        return;
    }
    for_each_person([&](KnownUnit* u) { if (u->command.get() != enter_shop.get()) enter_shop->add(u, true); });
    if (bomber) return find_bomber();
    const KnownThing* const shop = enter_shop->thing.get();
    if (!shop || shop->team() != team() || game::player_param(team(), logic::Param::Money) < kPrice) return;
    bot->order_and_delete(logic::pack_house_order(OrderKind::BuySuit, team(), shop->number()));
    bomber = kBomberOrdered;
}
void BombTask::notice(KnownUnit* u, Event e, int32_t who) {
    if (flee_steps < 1) Own::notice(this, u, e, who);
}
} // namespace hgn::opponents
