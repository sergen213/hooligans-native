#include "opponents/propositions.h"
#include <algorithm>
#include <cstdio>

namespace hgn::opponents {
namespace {
bool has(const Crew* c, logic::UnitKind k) { return c->specials >> int32_t(k) & 1; }
void head_for(Crew* c, int32_t sector) { c->destination = c->final_destination = int16_t(sector); }
int32_t& money_of_crew(Situation* s) { return s->money.get()[s->moved->team]; } // a fault of the original: the parent has the same money
template <class T, class... A> Task* create_task(A... a) {
    T* const t = allocate<T>();
    t->construct_for(a...);
    return t;
}
} // namespace
Crew* copy_of(const Crew* c) {
    auto* const copy = allocate<Crew>();
    copy->construct_copy(c);
    return copy;
}

// ---- in a sector -----------------------------------------------------------------------------------------
Task* PatrolProposition::get_task() {
    if (!task) set(task, create_task<PatrolTask>(int32_t(sector)));
    return task.get();
}
Situation* PatrolProposition::play(Situation* from, Crew* crew) {
    Situation* const next = Own::play(this, from, crew);
    next->moved->set_sector(int16_t(sector));
    head_for(next->moved.get(), sector);
    next->compute_strength();
    return next;
}
void PatrolProposition::describe(char* text) const { std::sprintf(text, "Patrol sector %d", sector); }

Task* GuardProposition::get_task() {
    if (task) return task.get();
    const KnownSector* const s = master_mind()->sector(sector);
    if (!s) return nullptr;
    auto* const t = allocate<GuardTask>();
    t->construct_at(s->x, s->y);
    set<Task>(task, t);
    return t;
}
Situation* GuardProposition::play(Situation* from, Crew* crew) {
    if (crew->sector != sector) return nullptr;
    Situation* const next = Own::play(this, from, crew);
    next->moved->set_sector(int16_t(sector));
    next->moved->destination = int16_t(sector);
    next->compute_strength();
    return next;
}
void GuardProposition::describe(char* text) const { std::sprintf(text, "Guard %d", sector); }

Task* LootProposition::get_task() {
    if (!task) set(task, create_task<LootTask>(int32_t(sector)));
    return task.get();
}
Situation* LootProposition::play(Situation* from, Crew* crew) {
    int32_t loot = 0;
    if (const KnownSector* const s = master_mind()->sector(sector)) for (int32_t i = 0; const KnownBuilding* const b = s->building(i); ++i) loot += static_cast<const logic::BuildingInfo&>(*b->info).money;
    if (crew->sector != sector || loot <= 0) return nullptr;
    Situation* const next = Own::play(this, from, crew);
    money_of_crew(next) += loot;
    next->compute_strength();
    return next;
}
void LootProposition::describe(char* text) const { std::sprintf(text, "Loot %d", sector); }

namespace {
// The crew is at the end of the way it was already on.
Situation* arrive(Situation* next, int32_t sector) {
    Crew* const c = next->moved.get();
    c->set_sector(int16_t(sector));
    c->destination = int16_t(sector);
    c->take_path(nullptr);
    return next;
}
// It goes to where it was heading and from there on the way.
void set_out(Crew* c, const Crew* before, const Objects<KnownSector>* path, int32_t sector) {
    c->set_sector(before->destination);
    c->destination = path->size() < 1 ? c->sector : int16_t((*path)[0]->number());
    c->final_destination = int16_t(sector);
}
} // namespace
Task* MoveProposition::get_task() {
    if (!task) set(task, create_task<MoveTask>(int32_t(sector)));
    return task.get();
}
Situation* MoveProposition::play(Situation* from, Crew* crew) {
    MasterMind* const m = master_mind();
    const KnownSector* const here = m->sector(crew->sector);
    KnownSector* const goal = m->sector(sector);
    if (!goal || crew->sector == sector) return nullptr;
    if (crew->destination == sector) return arrive(Own::play(this, from, crew), sector);
    Objects<KnownSector>* path = m->path(crew->x, crew->y, goal, false);
    if (!path && here) path = m->path(here->x, here->y, goal, false);
    if (!path || !path->size()) {
        base::destroy_object(path);
        return nullptr;
    }
    Situation* const next = Own::play(this, from, crew);
    Crew* const c = next->moved.get();
    c->take_path(path);
    c->stamina = crew->stamina;
    set_out(c, crew, path, sector);
    return next;
}
void MoveProposition::describe(char* text) const { std::sprintf(text, "Move %d", sector); }

void DriveProposition::construct(int32_t s, const Numbers* v) {
    construct_as(kTable);
    sector = s;
    set(vehicles, v ? copy_numbers(v) : nullptr);
}
Task* DriveProposition::get_task() {
    if (task) return task.get();
    const auto make = [&](const Numbers* with) {
        auto* const t = allocate<DriveTask>();
        t->construct_for(sector, with);
        set<Task>(task, t);
    };
    if (vehicles) make(vehicles.get());
    else {
        const MasterMind* const m = master_mind();
        Numbers* const there = create_numbers();
        // A fault of the original: it stops at the first thing that is not a vehicle, and number 0 is nothing.
        for (int32_t i = 0; i < m->things->count; ++i) {
            KnownVehicle* const v = m->vehicle(i);
            if (!v) break;
            if (v->sector_number() == sector) there->append(v->number());
        }
        make(there);
        delete_array(there);
    }
    return task.get();
}
Situation* DriveProposition::play(Situation* from, Crew* crew) {
    constexpr int32_t kTooShort = 2;              // sectors: not worth a drive
    MasterMind* const m = master_mind();
    if (crew->sector == sector) return nullptr;
    if (crew->destination == sector) return arrive(Own::play(this, from, crew), sector);
    KnownSector* const goal = m->sector(sector);
    Objects<KnownSector>* const path = goal ? m->path(crew->x, crew->y, goal, true) : nullptr; // the original crashes without a goal
    if (!path) return nullptr;
    if (path->size() <= kTooShort) {
        base::destroy_object(path);
        return nullptr;
    }
    Situation* const next = Own::play(this, from, crew);
    next->moved->take_path(path);
    set_out(next->moved.get(), crew, path, sector);
    return next;
}
void DriveProposition::describe(char* text) const { std::sprintf(text, "Drive %d", sector); }

void BeerProposition::construct(int32_t s, float l) {
    construct_as(kTable);
    sector = s;
    limit = l;
}
int32_t BeerProposition::key() { return int32_t(int64_t(double(uint32_t(Own::key(this) ^ sector)) * limit)); }
Task* BeerProposition::get_task() {
    if (task) return task.get();
    auto* const t = allocate<BeerTask>();
    t->construct_for(sector, limit);
    t->steps = 0;
    set<Task>(task, t);
    return t;
}
Situation* BeerProposition::play(Situation* from, Crew* crew) {
    constexpr double kPrice = 10;                 // for each man
    constexpr float kDrunk = 0.5f;
    const auto price = float(double(crew->health) * limit * kPrice);
    if (!(from->money.get()[crew->team] >= double(price)) || crew->intoxication >= kDrunk || !crew->can_reach(uint32_t(sector))) return nullptr;
    Situation* const next = Own::play(this, from, crew);
    head_for(next->moved.get(), sector);
    money_of_crew(next) -= int32_t(price);
    next->compute_strength();
    return next;
}
void BeerProposition::describe(char* text) const { std::sprintf(text, "Beer %.2f @ %d", double(limit), sector); }

Task* ChantProposition::get_task() {
    if (!task) set(task, static_cast<Task*>(create<ChantTask>()));
    return task.get();
}
Situation* ChantProposition::play(Situation* from, Crew* crew) {
    constexpr float kLoyal = 0.8f;
    if (crew->loyalty >= kLoyal || !is_not_zero(crew->support)) return nullptr;
    Situation* const next = Own::play(this, from, crew);
    next->moved->loyalty = float(crew->loyalty - (1.0 - crew->loyalty) * double(-0.4f));
    return next;
}
void ChantProposition::describe(char* text) const { std::strcpy(text, "Chant"); }

// ---- to another crew -------------------------------------------------------------------------------------
bool CrewProposition::meets(const Crew* t, const Crew* crew) const {
    return t->sector == crew->sector || t->destination == crew->sector || t->sector == crew->destination || t->destination == crew->destination;
}
Numbers* CrewProposition::people_of_target() const {
    Numbers* const numbers = create_numbers();
    const CrewAssignment* const crew = master_mind()->crew_with_estimate(target);
    if (!crew) return nullptr;
    numbers->set_count(crew->size());
    for (int32_t i = 0; i < numbers->count; ++i) (*numbers)[i] = crew->man(i)->number();
    return numbers;
}
Task* AttackProposition::get_task() {
    if (task) return task.get();
    const Numbers* const people = people_of_target();
    if (!people) return nullptr;
    auto* const t = allocate<AttackTask>();
    t->construct_against(people);
    set<Task>(task, t);
    return t;
}
// Both sides lose: who is stronger as much as the other one had, the weaker one most of all.
Situation* AttackProposition::play(Situation* from, Crew* crew) {
    Crew* const before = target_in(from);
    if (!before || !meets(before, crew)) return nullptr;
    Situation* const next = Own::play(this, from, crew);
    Crew* const mine = next->moved.get();
    mine->set_sector(before->sector);
    head_for(mine, before->sector);
    Crew* const enemy = copy_of(before);
    next->replace_crew(before, enemy);

    const bool i_win = mine->exact_strength() >= float(enemy->exact_strength());
    Crew *const winner = i_win ? mine : enemy, *const loser = i_win ? enemy : mine;
    const double advantage = float(winner->exact_strength()) - loser->exact_strength();
    const auto rest = float(arc_tangent_times(advantage, kTwoByPi)); // of the winner, 0 to 1
    const auto rest_of_loser = float(1.0 - rest);
    loser->health *= rest_of_loser;
    loser->consciousness *= rest_of_loser;
    if (!(loser->health >= 0)) next->remove_crew(loser);
    winner->health *= rest;
    winner->consciousness *= rest;
    winner->anger = float(winner->anger - rest * 0.5);
    winner->fear = float((double(winner->fear) + rest) * 0.5);
    winner->stamina *= rest;
    next->compute_strength();
    return next;
}
void AttackProposition::describe(char* text) const { std::sprintf(text, "Attack crew %d", target); }

Task* GasProposition::get_task() {
    if (task) return task.get();
    const Numbers* const people = people_of_target();
    if (!people) return nullptr;
    set(task, create_task<GasTask>(people));
    return task.get();
}
Situation* GasProposition::play(Situation* from, Crew* crew) {
    constexpr int32_t kUpToRiotSquad = 0x7f;      // bits of UnitKind
    Crew* const before = target_in(from);
    // A fault of the original: it looks for riot policemen in the crew that is to be gassed.
    if (!before || !has(before, logic::UnitKind::RiotSquad) || !meets(before, crew)) return nullptr;
    Situation* const next = Own::play(this, from, crew);
    next->moved->specials &= ~kUpToRiotSquad;
    Crew* const after = copy_of(before);
    next->replace_crew(before, after);
    after->consciousness = 0;
    next->compute_strength();
    return next;
}
void GasProposition::describe(char* text) const { std::sprintf(text, "Gas crew %d", target); }

Task* CheckProposition::get_task() {
    if (!task) set(task, create_task<CheckTask>(int32_t(target)));
    return task.get();
}
// A fault of the original: it makes the new situation and answers that there is none.
Situation* CheckProposition::play(Situation* from, Crew* crew) {
    KnownThing* const t = master_mind()->thing(target);
    const KnownSector* const s = t ? t->sector() : nullptr; // the original crashes without them
    if (!s || crew->sector != s->number()) return nullptr;
    const Situation* const next = Own::play(this, from, crew);
    next->moved->set_sector(s->number());
    head_for(next->moved.get(), s->number());
    return nullptr;
}
void CheckProposition::describe(char* text) const { std::sprintf(text, "Check thing %d", target); }

void ArrestProposition::construct(int32_t t, int32_t p) {
    construct_as(kTable);
    target = t;
    prison = p;
}
Task* ArrestProposition::get_task() {
    if (task) return task.get();
    const Numbers* const people = people_of_target();
    if (!people) return nullptr;
    set(task, create_task<ArrestTask>(people, int32_t(prison)));
    return task.get();
}
Situation* ArrestProposition::play(Situation* from, Crew* crew) {
    MasterMind* const m = master_mind();
    Crew* const before = target_in(from);
    if (!before || crew->sector != before->sector) return nullptr;
    KnownThing* const to = m->prison ? m->prison.get() : m->thing(prison);
    if (!to) return nullptr;
    Situation* const next = Own::play(this, from, crew);
    next->moved->final_destination = to->sector_number();
    Crew* const after = copy_of(before);
    next->replace_crew(before, after);
    after->consciousness = 0;
    after->crime = 0;
    return next;
}
void ArrestProposition::describe(char* text) const { std::sprintf(text, "Arrest crew %d prison %d", target, prison); }

void BrickProposition::construct(int32_t t, int32_t p) {
    construct_as(kTable);
    target = t;
    pile = p;
}
Task* BrickProposition::get_task() {
    if (task) return task.get();
    const Numbers* const people = people_of_target();
    if (!people) return nullptr;
    set(task, create_task<BrickTask>(people, int32_t(pile)));
    return task.get();
}
Situation* BrickProposition::play(Situation* from, Crew* crew) {
    const MasterMind* const m = master_mind();
    const KnownSector* const here = m->sector(crew->sector);
    Crew* const before = target_in(from);
    if (!before || before->sector == crew->sector || !here || !here->bricks || has(crew, logic::UnitKind::Police) || has(crew, logic::UnitKind::RiotSquad)) return nullptr;
    const KnownSector* const there = m->sector(before->sector);
    if (!there || !here->is_beside(there)) return nullptr; // the original crashes without it
    Situation* const next = Own::play(this, from, crew);
    head_for(next->moved.get(), before->sector);
    Crew* const after = copy_of(before);
    after->consciousness = float(before->consciousness - next->moved->consciousness * double(0.3f));
    after->anger = 1;
    next->replace_crew(before, after);
    next->compute_strength();
    return next;
}
void BrickProposition::describe(char* text) const { std::sprintf(text, "Brick crew %d pile %d ", target, pile); }

// ---- at a border -----------------------------------------------------------------------------------------
namespace {
const SectorBorder* border_with_number(int32_t i) { return sectors_of(master_mind()->map.get())->border(i); }
bool is(const Sector* s, int32_t number) { return s && s->id == number; } // the original crashes without a sector
} // namespace
void CordonBorderProposition::construct(int32_t b, int32_t s) {
    construct_as(kTable);
    border = b;
    sector = s;
    const SectorBorder* const at = border_with_number(b);
    if (!at) return;
    set(here, master_mind()->sector(sector));
    const Sector* const other = is(at->left.get(), sector) ? at->right.get() : is(at->right.get(), sector) ? at->left.get() : nullptr;
    if (other) set(beyond, master_mind()->sector(other->id));
}
Task* CordonBorderProposition::get_task() {
    if (!task) set(task, create_task<CordonBorderTask>(int32_t(border), int32_t(sector)));
    return task.get();
}
Situation* CordonBorderProposition::play(Situation* from, Crew* crew) {
    if (has(crew, logic::UnitKind::RiotSquad) && crew->sector != here->number() && crew->sector != beyond->number()) return nullptr;
    Situation* const next = Own::play(this, from, crew);
    next->moved->set_sector(beyond->number());
    head_for(next->moved.get(), here->number());
    return next;
}
void CordonBorderProposition::describe(char* text) const { std::sprintf(text, "Cordon %d @%d", sector, border); }

void GuardBorderProposition::construct(int32_t b, int32_t s) {
    construct_as(kTable);
    border = b;
    sector = s;
    const SectorBorder* const at = border_with_number(b);
    if (!at) return;
    const bool is_left = is(at->left.get(), sector);
    if (!is_left && !is(at->right.get(), sector)) return;
    set(here, master_mind()->sector(sector));
    const Sector* const other = is_left ? at->right.get() : at->left.get();
    beyond = here;
    if (other) set(beyond, master_mind()->sector(other->id));
}
Task* GuardBorderProposition::get_task() {
    if (!task) set(task, create_task<GuardBorderTask>(int32_t(border), int32_t(sector)));
    return task.get();
}
Situation* GuardBorderProposition::play(Situation* from, Crew* crew) {
    if (crew->sector != here->number()) return nullptr;
    Situation* const next = Own::play(this, from, crew);
    Crew* const c = next->moved.get();
    c->set_sector(here->number());
    c->destination = beyond->number();
    c->final_destination = here->number();
    next->compute_strength();
    return next;
}
void GuardBorderProposition::describe(char* text) const { std::sprintf(text, "Guard border %d", border); }

void RoutProposition::construct(int32_t s, int32_t b) {
    construct_as(kTable);
    sector = s;
    border = b;
}
Task* RoutProposition::get_task() {
    if (!task) set(task, create_task<RoutTask>(int32_t(border), int32_t(sector)));
    return task.get();
}
// The policemen go to the other side, and with them all other crews of the sector.
Situation* RoutProposition::play(Situation* from, Crew* crew) {
    const SectorBorder* const at = border_with_number(border);
    if ((!has(crew, logic::UnitKind::RiotSquad) || crew->sector != sector) && crew->destination != sector) return nullptr;
    if (!at || !at->left || !at->right) return nullptr; // the original crashes
    Situation* const next = Own::play(this, from, crew);
    const uint8_t other = at->left->id == sector ? at->right->id : at->left->id;
    const Crew* const mine = next->moved.get();
    head_for(next->moved.get(), other);
    for (int32_t i = 0; Crew* const c = next->crew(i); ++i) {
        if (c == mine || c->team == mine->team || c->sector != sector) continue;
        Crew* const driven_out = copy_of(c);
        driven_out->set_sector(other);
        next->replace_crew(c, driven_out);
    }
    return next;
}
void RoutProposition::describe(char* text) const { std::sprintf(text, "Rout %d to %d", sector, border); }

// ---- with things -----------------------------------------------------------------------------------------
void TargetsProposition::end(addr table) {
    begin(this, table);
    delete_array(targets.get());
    base::destruct_object(base::kProgram, this);
}
int32_t TargetsProposition::key() {
    auto k = uint32_t(Own::key(this));
    for (int32_t i = 0; i < targets->count; ++i) k ^= uint32_t((*targets)[i]) << i % 16;
    return int32_t(k);
}
Situation* TargetsProposition::play(Situation* from, Crew* crew) {
    const auto is_near = [&](int32_t n) {
        KnownThing* const t = master_mind()->thing(n);
        if (!t || t->is_gone()) return false;
        const KnownSector* const s = t->sector();
        return s && (s->number() == crew->sector || s->number() == crew->destination);
    };
    return std::ranges::any_of(targets->begin(), targets->end(), is_near) ? Own::play(this, from, crew) : nullptr;
}
void TargetsProposition::describe_as(const char* verb, char* text) const {
    char* const numbers = text_from_numbers(targets.get());
    std::sprintf(text, "%s %s", verb, numbers);
    guest::free(guest::to_guest(numbers));
}
Task* EnterProposition::get_task() {
    if (!task) set(task, create_task<EnterTask>(static_cast<const Numbers*>(targets.get())));
    return task.get();
}
void EnterProposition::describe(char* text) const { describe_as("Enter", text); }
Task* DestroyProposition::get_task() {
    if (!task) set(task, create_task<DestroyTask>(static_cast<const Numbers*>(targets.get())));
    return task.get();
}
void DestroyProposition::describe(char* text) const { describe_as("Destroy", text); }
} // namespace hgn::opponents
