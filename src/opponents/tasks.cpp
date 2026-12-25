#include "opponents/tasks.h"
#include "opponents/game.h"

namespace hgn::opponents {
namespace {
enum BuildingKind : int32_t { kShelter = 1, kPub = 3 };  // ThingInfo::building_kind
int32_t squared_distance_to(Command* c, KnownUnit* u) {
    const int32_t dy = c->y() - u->y();
    return distance_squared(c->x() - u->x(), dy);
}
} // namespace

// ---- parts of several tasks ------------------------------------------------------------------------------
void TargetTask::construct_with(addr table, const Numbers* n) {
    construct_as(table);
    set(targets, copy_numbers(n));
}
void TargetTask::end(addr table) {
    begin(this, table);
    delete_array(targets.get());
    base::destruct_object(base::kProgram, this);
}
void TargetTask::list_targets(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Targets", targets.get());
}
void TargetTask::replace_targets(const char* text) {
    set_numbers(targets, text);
    destroy(commands);
}
int32_t TargetTask::set_and_stop(int32_t place, const char* text) {
    if (place != 1) return Own::set_property(this, place, text);
    replace_targets(text);
    Task::stop();
    return 0;
}
int32_t TargetTask::set_and_start(int32_t place, const char* text) {
    if (place != 1) return Own::set_property(this, place, text);
    replace_targets(text);
    Task::stop();
    if (bot) Task::start();                       // the original crashes without one
    return 0;
}
bool TargetTask::is_everything_destroyed() const {
    for (const int32_t n : *targets) if (const KnownThing* const t = master_mind()->thing(n); t && t->info->health > 0) return false;
    return true;
}
void TargetTask::drop_destroyed_targets() {
    Pointers<Command>& all = list_of(commands.get());
    for (int32_t i = 0; i < all.count; ++i) {
        ThingCommand* const c = as_thing_command(all[i]);
        if (!c || c->thing->info->health > 0) continue;
        c->release_all();
        base::destroy_object(c);
        all.put(i, nullptr);
    }
}
void SectorTask::list_sector(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Sector", sector);
}
int32_t SectorTask::set_and_start(int32_t place, const char* text) {
    if (place != 1) return Own::set_property(this, place, text);
    sector = std::atoi(text);
    Task::stop();
    if (bot) Task::start();                       // the original crashes without one
    return 0;
}
// Everybody follows the first command and is near its place. The more people, the farther away they may be.
template <class IsNear> bool are_all_there(Task* t, IsNear is_near) {
    if (!t->commands || !t->commands->size()) return false; // the original crashes
    const int32_t most = t->people() * t->people();
    Command* const c = (*t->commands)[0];
    for (int32_t i = 0; i < t->people(); ++i) {
        KnownUnit* const u = t->person(i);
        if (!u) continue;
        if (u->command.get() != c) return false;
        if (!is_near(u) && squared_distance_to(c, u) > most) return false;
    }
    return true;
}

// ---- wait, move, guard -----------------------------------------------------------------------------------
bool WaitTask::start() {
    if (!Own::start(this)) return false;
    command<construct_stop>();
    return true;
}
bool WaitTask::step() { return follow_first_command(); }

bool MoveTask::start() {
    if (!Own::start(this)) return false;
    if (KnownSector* const s = master_mind()->sector(sector)) command<construct_go_to_sector>(s); // the original crashes without it
    return true;
}
bool MoveTask::step() { return follow_first_command(); }
bool MoveTask::is_done() { return are_all_there(this, [&](KnownUnit* u) { return u->sector_number() == sector; }); }

void GuardTask::construct_at(int32_t x, int32_t y) {
    construct_as(kTable);
    place_x = x;
    place_y = y;
}
void GuardTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "X", place_x);
    add_property(names, values, "Y", place_y);
}
int32_t GuardTask::set_property(int32_t place, const char* text) {
    if (place != 1 && place != 2) return Own::set_property(this, place, text);
    (place == 1 ? place_x : place_y) = std::atoi(text);
    Task::stop();
    return place - 1;
}
bool GuardTask::start() {
    if (!Own::start(this)) return false;
    command<construct_go_to>(int32_t(place_x), int32_t(place_y));
    return true;
}
bool GuardTask::step() { return follow_first_command(); }

void GuardBorderTask::construct_for(int32_t b, int32_t s) {
    construct_as(kTable);
    border = b;
    sector = s;
}
void GuardBorderTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Border", border);
}
bool GuardBorderTask::start() {
    if (!Own::start(this)) return false;
    if (SectorBorder* const b = sectors_of(master_mind()->map.get())->border(border)) command<construct_go_to_border>(b); // the original crashes without it
    return true;
}
bool GuardBorderTask::step() { return follow_first_command(); }
bool GuardBorderTask::is_done() {
    const MasterMind* const m = master_mind();
    const KnownSector* const here = m->sector(sector);
    const SectorBorder* const b = sectors_of(m->map.get())->border(border);
    if (!here || !b) return false;                // the original crashes
    uint32_t other = 0;
    if (b->left.get() == here->sector.get() && b->right) other = b->right->id;
    if (b->right.get() == here->sector.get() && b->left) other = b->left->id;
    if (other && is_not_zero(m->root->strength_of_others(int32_t(other), team()))) return false;
    return are_all_there(this, [](KnownUnit*) { return false; });
}

// ---- patrol, loot, check ---------------------------------------------------------------------------------
bool PatrolTask::start() {
    if (!Own::start(this)) return false;
    next = 0;
    KnownSector* const s = master_mind()->sector(sector);
    if (!s) return false;
    for (int32_t i = 0; KnownBuilding* const b = s->building(i); ++i) {
        const int32_t y = b->y();
        command<construct_patrol>(b->x(), int32_t(y));
    }
    command<construct_patrol>(int32_t(s->x), int32_t(s->y));
    return commands->size() > 0;
}
bool PatrolTask::step() {
    constexpr int32_t kArrived = 10;              // squared distance
    if (!Own::step(this)) return false;
    for_each_person([&](KnownUnit* u) {
        if (u->command && squared_distance_to(u->command.get(), u) < kArrived) u->command->remove(u);
        if (u->command) return;
        (*commands)[next]->add(u, true);
        if (++next >= commands->size()) next = 0;
    });
    return true;
}
bool PatrolTask::is_done() {
    const KnownSector* const s = master_mind()->sector(sector);
    return s && !is_not_zero(master_mind()->root->strength_of_others(s->number(), team())); // the original crashes without a sector
}

bool LootTask::start() {
    if (!Own::start(this)) return false;
    if (const KnownSector* const s = master_mind()->sector(sector)) for (int32_t i = 0; KnownBuilding* const b = s->building(i); ++i) command<construct_loot>(b);
    return commands->size() > 0;
}
bool LootTask::step() {
    constexpr int32_t kEnoughPeople = 5;          // for one building
    if (!Own::step(this)) return false;
    Pointers<Command>& all = list_of(commands.get());
    const auto money_in = [](const ThingCommand* c) { return static_cast<const logic::BuildingInfo&>(*c->thing->info).money; };
    for (int32_t i = 0; i < all.count; ++i) {
        ThingCommand* const c = as_command<ThingCommand>(all[i], command_type::kLoot);
        if (!c || money_in(c)) continue;
        c->release_all();
        all.erase(i--);
    }
    for_each_person([&](KnownUnit* u) {
        if (u->command) return;
        ThingCommand* best = nullptr;
        float most = kNever;
        for (int32_t i = 0; i < all.count; ++i) {
            ThingCommand* const c = as_command<ThingCommand>(all[i], command_type::kLoot);
            if (!c) continue;
            const double value = c->size() < kEnoughPeople ? money_in(c) : 0;
            if (!(value > most)) continue;
            best = c;
            most = float(value);
        }
        if (best) best->add(u, true);
    });
    return true;
}

void CheckTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_text(names, "Target");
    add_text(values, target == -1 ? " " : std::to_string(target).c_str());
}
int32_t CheckTask::set_property(int32_t place, const char* text) {
    if (place != 1) return Own::set_property(this, place, text);
    target = std::atoi(text);
    Task::stop();
    return 0;
}
bool CheckTask::start() {
    if (!Own::start(this)) return false;
    if (KnownUnit* const u = master_mind()->unit(target)) {
        const int32_t y = u->y();
        command<construct_run>(u->x(), int32_t(y));
    }
    return true;
}
bool CheckTask::step() { return follow_first_command(); }
bool CheckTask::is_done() {
    KnownThing* const t = master_mind()->thing(target);
    if (!t) return false;                         // the original crashes
    const uint8_t there = t->sector_number();
    return are_all_there(this, [&](KnownUnit* u) { return u->sector_number() == there; });
}

// ---- chant, throw from a pile of bricks, gas -------------------------------------------------------------
bool ChantTask::start() {
    if (!Own::start(this)) return false;
    set(chant, command<construct_chant>());
    return true;
}
bool ChantTask::step() { return follow_first_command(); } // `chant` is the only one

void TurretTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Pile", pile);
}
bool TurretTask::start() {
    if (!Own::start(this)) return false;
    if (KnownThing* const t = master_mind()->thing(pile)) command<construct_throw_from_pile>(t);
    return true;
}
bool TurretTask::step() { return follow_first_command(); }

bool GasTask::step() {
    constexpr int32_t kRiotPoliceman = 6;
    if (!commands || commands->size()) return false; // the original crashes without commands
    int32_t x = 0, y = 0, count = 0;
    for (const int32_t n : *targets) {
        KnownUnit* const u = master_mind()->unit(n);
        if (!u || is_out_of_fight(u)) continue;
        x += u->x();
        y += u->y();
        ++count;
    }
    if (!count) return false;                     // the original stops with a division by zero
    Command* const gas = command<construct_gas>(x / count, y / count);
    for (int32_t i = 0; i < people(); ++i) {
        KnownUnit* const u = person(i);
        if (!u || u->kind() != kRiotPoliceman) continue;
        gas->add(u, true);
        break;
    }
    return true;
}
bool GasTask::is_done() {
    for (const int32_t n : *targets) if (const KnownUnit* const u = master_mind()->unit(n); u && !is_out_of_fight(u)) return false;
    return true;
}

// ---- buildings and vehicles ------------------------------------------------------------------------------
bool EnterTask::start() {
    if (!Own::start(this) || !targets) return false;
    const MasterMind* const m = master_mind();
    const int32_t count = targets->count;
    for (int32_t i = 0; i < count; ++i) {
        const int32_t n = (*targets)[i];
        if (KnownBuilding* const b = m->building(n)) command<construct_enter>(b);
        else if (KnownVehicle* const v = m->vehicle(n)) command<construct_enter_vehicle>(v);
    }
    return true;
}
bool EnterTask::step() {
    if (!Own::step(this)) return false;
    drop_destroyed_targets();
    for_each_person([&](KnownUnit* u) {
        if (u->command) return;
        ThingCommand* best = nullptr;
        float most = kNever;
        for (int32_t i = 0; i < commands->size(); ++i) {
            auto* const c = static_cast<ThingCommand*>((*commands)[i]);
            if (!c) continue;
            const int32_t distance = squared_distance_to(c, u);
            if (!(c->thing->info->health > 0)) continue;
            const double value = double(distance) / (c->size() + 1); // a fault of the original: the farthest one is the best
            if (!(value > most)) continue;
            best = c;
            most = float(value);
        }
        if (best) best->add(u, true);
    });
    return true;
}
bool EnterTask::is_done() {
    for (int32_t i = 0; i < people(); ++i) {
        const KnownUnit* const u = person(i);
        if (!u) continue;
        bool inside = false;
        for (const int32_t n : *targets) if (const KnownBuilding* const b = master_mind()->building(n); b && b->contains(u)) { inside = true; break; }
        if (!inside) return false;
    }
    return true;
}

void HideTask::on_free() {
    if (assignment) for_each_person([](KnownUnit* u) {
        if (Command* const c = as_command<Command>(u->command.get(), command_type::kBurgle)) base::destroy_object(c);
    });
    Own::on_free(this);
}
void HideTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Sectors", sectors.get());
}
int32_t HideTask::set_property(int32_t place, const char* text) {
    if (place != 1) return Own::set_property(this, place, text);
    set_numbers(sectors, text);
    Task::stop();
    return 0;
}
bool HideTask::start() {
    if (!Own::start(this) || !sectors) return false;
    for (const int32_t n : *sectors) {
        const KnownSector* const s = master_mind()->sector(n);
        if (s) for (int32_t i = 0; KnownBuilding* const b = s->building(i); ++i) if (b->info->building_kind == kShelter) command<construct_enter>(b);
    }
    return true;
}
namespace {
const KnownContainer& place_of(const ThingCommand* c) { return static_cast<const KnownContainer&>(*c->thing); }
}
// The first rat goes to a building for which people are waiting and opens it.
void HideTask::break_in(KnownUnit* rat) {
    for (int32_t i = 0; i < commands->size(); ++i) {
        ThingCommand* const c = as_command<ThingCommand>((*commands)[i], command_type::kEnter);
        if (!c || !c->size() || place_of(c).people()) continue;
        if (rat->command) rat->command->remove(rat);
        CommandOf<construct_burgle>::make(bot.get(), this, c->thing.get())->add(rat, true); // not in the list of commands
        return;
    }
}
void HideTask::go_on_breaking_in(ThingCommand* burgle, const KnownUnit* rat) {
    constexpr int32_t kOpen = 2;                  // people inside
    const auto stop = [&] {
        burgle->release_all();
        base::destroy_object(burgle);
    };
    if (place_of(burgle).people() >= kOpen && place_of(burgle).contains(rat)) return stop();
    for (int32_t i = 0; i < commands->size(); ++i) {
        const ThingCommand* const c = as_command<ThingCommand>((*commands)[i], command_type::kEnter);
        if (c && c->thing.get() == burgle->thing.get() && !c->size()) return stop(); // nobody waits any more
    }
}
bool HideTask::step() {
    if (!Own::step(this)) return false;
    for_each_person([&](KnownUnit* u) {
        if (u->kind() != int32_t(logic::UnitKind::Rat)) return;
        if (ThingCommand* const c = as_command<ThingCommand>(u->command.get(), command_type::kBurgle)) go_on_breaking_in(c, u);
        else break_in(u);
    });
    for_each_person([&](KnownUnit* u) {
        if (u->command) return;
        ThingCommand* best = nullptr;
        float most = kNever;
        for (int32_t i = 0; i < commands->size(); ++i) {
            ThingCommand* const c = as_command<ThingCommand>((*commands)[i], command_type::kEnter);
            if (!c) continue;
            const KnownUnit* const somebody = master_mind()->unit(place_of(c).person(0));
            if (somebody && somebody->team() != team()) continue;
            const double value = double(-squared_distance_to(c, u)) * (c->size() + 1);
            if (!(value > most)) continue;
            best = c;
            most = float(value);
        }
        if (best) best->add(u, true);
    });
    return true;
}

// ---- beer ------------------------------------------------------------------------------------------------
void BeerTask::construct_for(int32_t s, float l) {
    construct_as(kTable);
    enter = leave = {};
    sector = s;
    limit = l;
}
void BeerTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Limit", int32_t(limit * 100.0));
    add_property(names, values, "Sectors", sector);
}
int32_t BeerTask::set_property(int32_t place, const char* text) {
    if (place != 1 && place != 2) return Own::set_property(this, place, text);
    if (place == 1) {
        limit = float(std::atoi(text) * double(0.01f));
        if (!(limit >= 0)) limit = 0;
        if (limit > 1) limit = 1;
    } else sector = std::atoi(text);
    Task::stop();
    return place - 1;
}
bool BeerTask::start() {
    if (!Own::start(this)) return false;
    const KnownSector* const s = master_mind()->sector(sector);
    if (!s) return false;
    for (int32_t i = 0; KnownBuilding* const b = s->building(i); ++i) {
        if (b->info->building_kind != kPub || (b->team() && b->team() != team())) continue;
        set(enter, command<construct_enter>(b));
        set(leave, command<construct_leave>(b));
        break;
    }
    return enter && leave;
}
bool BeerTask::stop() {
    if (!commands) return true;
    if (leave) {                                  // the original crashes when it has found no pub
        for_each_person([&](KnownUnit* u) { if (place_of(leave.get()).contains(u) && u->command.get() != leave.get()) leave->add(u, false); });
        leave->issue();
    }
    if (!Own::stop(this)) return false;
    enter = leave = {};
    return true;
}
bool BeerTask::step() {
    constexpr int32_t kStepsForBeer = 12;
    if (!Own::step(this)) return false;
    if (!enter || !leave) return false;         // it has found no pub; the original crashes
    bool somebody_leaves = false, somebody_enters = false;
    for_each_person([&](KnownUnit* u) {
        const float beer = u->unit().beer;
        if (u->command.get() == enter.get()) {
            if (!(beer > limit)) return;
            leave->add(u, false);
            somebody_leaves = true;
        } else if (u->command.get() != leave.get()) {
            if (enter->size() >= static_cast<const logic::ContainerInfo&>(*enter->thing->info).most || !(double(limit) * 0.5 > beer)) return;
            enter->add(u, false);
            somebody_enters = true;
        }
    });
    if (somebody_enters) enter->issue();
    if (somebody_leaves) leave->issue();
    if (steps < kStepsForBeer) ++steps;
    else {
        steps = 0;
        order_beer();
    }
    return true;
}
void BeerTask::order_beer() {
    constexpr int32_t kPrice = 5;
    int32_t price = 0;
    for (int32_t i = 0; i < enter->size(); ++i) if (const KnownUnit* const u = enter->unit(i); u && place_of(enter.get()).contains(u)) price += kPrice;
    if (price > bot->money) for_each_person([&](KnownUnit* u) { if (u->command.get() != leave.get()) leave->add(u, true); });
    else if (price > 0) bot->order_and_delete(logic::pack_trade_order(OrderKind::GiveBeer, bot->id, enter->thing->number(), price));
}
bool BeerTask::is_done() {
    for (int32_t i = 0; i < people(); ++i) if (const KnownUnit* const u = person(i); u && u->command.get() != leave.get()) return false;
    return true;
}
} // namespace hgn::opponents
