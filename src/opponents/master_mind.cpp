#include "opponents/master_mind.h"
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <strings.h>

namespace hgn::opponents {
namespace {
constexpr int32_t kPoliceStation = 13, kBrickPile = 14; // ThingInfo::building_kind
constexpr int32_t kLastUnitKind = 14;
constexpr float kLootCrime = 10;
bool is_vehicle_with_prison(const ThingInfo* v) { return (v->status >> 24 & 15) == 2; }
} // namespace

void MasterMind::construct() {
    base::construct_xiii_object(base::kProgram, this);
    begin(this, kTable);
    set(objectives, base::construct_xiii_list(base::kProgram, allocate<NodeList>()));
    map = {};
    root = shown = {};
    for (auto& list : open) {
        base::Array* const a = create_array(original::kAlwaysAfter);
        a->destroy = original::at(original::kNoAction);
        a->compare_key = base::kProgram.at(base::kProgram.compare_key_with_object);
        list.value = guest::to_guest(a);
    }
    things = {};
    sectors = {};
    paths = {};
    time = 0;
    variable<int32_t>(original::kLastGas) = 0;
    crews = {};
    variable<Ptr<MasterMind>>(original::kMasterMind).value = guest::to_guest(this);
    criminals = {};
    prison = {};
    distances = {};
    diagonal = 100;
}
void MasterMind::on_free() {
    destroy(objectives);
    destroy(root);
    destroy(sectors);
    destroy(crews);
    destroy(criminals);
    for (int32_t i = 0; i < things->count; ++i) base::destroy_object((*things)[i]);
    delete_array(things.get());
    things = {};
    for (const auto& list : open) delete_array(list.get()); // the original keeps the pointers
    delete_paths();
    if (distances) guest::free(distances.value);
    distances = {};
}

// ---- knowledge ------------------------------------------------------------------------------------------
void MasterMind::watch(KnowledgeMap* m) {
    set(map, m);
    set(variable<Ptr<Sectors>>(original::kSectors), sectors_of(m));
    delete_array(things.get());
    set(things, static_cast<Pointers<KnownThing>*>(create_array(original::kCompareThings)));
    const Sectors* const all = sectors_of(m);
    set(sectors, create_objects<KnownSector>(true));
    list_of(sectors.get()).reserve(all->sectors->size(), 4);
    delete_paths();
    set(paths, logic::construct(logic::kProgramWays, allocate<PathFinder>()));
    paths->use(m);
    for (int32_t i = 0; i < sectors->size(); ++i) {
        Sector* const s = all->sector(i);
        if (!s) continue;
        const port::Temporary<int32_t> x, y;
        middle_of(s, &*x, &*y, all);
        list_of(sectors.get()).put(i, create<KnownSector>(s, *x, *y));
    }
    if (!criminals) set(criminals, create_objects<Criminal>(true));
    compute_distances();
    set(crews, create_objects<CrewAssignment>(true));
    variable<int32_t>(original::kCrewNumber) = 0;
}
void MasterMind::delete_paths() {
    if (paths) port::virtual_call<void>(paths.get(), 0, 1);
    paths = {};
}
void MasterMind::compute_distances() {
    const int32_t n = sectors->size();
    set(distances, allocate<int16_t>(uint32_t((n + 1) * n / 2) * 2));
    int16_t* out = distances.get();
    for (int32_t i = 0; i < n; ++i) {
        const KnownSector* const a = sector(i);
        for (int32_t j = 0; j < i; ++j) {
            const KnownSector* const b = sector(j);
            *out++ = a && b ? int16_t(int32_t(std::sqrt(double(distance_squared(a->x - b->x, a->y - b->y))))) : int16_t(-1);
        }
        *out++ = 0;
    }
    diagonal = float(std::sqrt(double(distance_squared(map->width, map->height))));
}
int32_t MasterMind::index_of_pair(uint32_t a, uint32_t b) const {
    if (int32_t(b) > int32_t(a)) std::swap(a, b);
    return int32_t((a + 1) * a / 2 + b);
}
int32_t MasterMind::distance(uint32_t a, uint32_t b) const {
    return a == kNoSector || b == kNoSector ? kFar : distances.get()[index_of_pair(a, b)];
}
double MasterMind::nearness(uint32_t a, uint32_t b) const { return 1.0 - distance(a, b) / double(diagonal); }

void MasterMind::put_thing(KnownThing* t) {
    const int32_t number = t->number();
    if (things->count <= number) things->reserve(number + 1, 4);
    if (KnownThing* const old = (*things)[number]) base::destroy_object(old);
    things->put(number, t);
}
void MasterMind::add_thing(ThingInfo* info) {
    enum Slot : uint32_t { kIsUnit = 27, kIsVehicle = 30, kIsBuilding };
    const auto is = [&](Slot s) { return port::virtual_call<bool>(info, s); };
    const auto here = [&] { return sector(map->sector(info->x, info->y)); };
    if (is(kIsUnit)) {
        auto* const u = create<KnownUnit>(info);
        put_thing(u);
        add_to_crew(u);
    } else if (is(kIsBuilding)) {
        auto* const b = create<KnownBuilding>(info);
        put_thing(b);
        if (KnownSector* const s = here()) s->add_building(b);
        if (info->building_kind == kPoliceStation) set<KnownThing>(prison, b);
    } else if (is(kIsVehicle)) {
        auto* const v = create<KnownVehicle>(info);
        put_thing(v);
        if (KnownSector* const s = here()) s->add_vehicle(v);
        if (!prison && is_vehicle_with_prison(info)) set<KnownThing>(prison, v);
    } else {
        auto* const t = create<KnownThing>(info);
        put_thing(t);
        if (info->building_kind != kBrickPile) return;
        if (KnownSector* const s = here()) set(s->bricks, t);
    }
}
void MasterMind::unit_moved(int32_t, ThingInfo*) {} // the original looks some things up and does nothing with them
KnownContainer* MasterMind::container_of(const KnownThing* t) const {
    for (int32_t i = 0; i < things->count; ++i)
        if (KnownContainer* const c = as_container((*things)[i]); c && c->contains(t)) return c;
    return nullptr;
}
KnownThing* MasterMind::thing_on(int32_t x, int32_t y) const {
    const int32_t number = map->thing(x, y);
    return number ? things->at(number) : nullptr;
}
KnownSector* MasterMind::sector_at(int32_t x, int32_t y) const { return sector(map->sector(x, y)); }
KnownSector* MasterMind::nearest_sector(int32_t x, int32_t y) const {
    KnownSector* nearest = nullptr;
    int32_t least = 0x7fffffff;
    for (int32_t i = 0; i < sectors->size(); ++i) {
        KnownSector* const s = (*sectors)[i];
        if (!s) continue;                         // the original crashes
        const int32_t d = distance_squared(x - s->x, y - s->y);
        if (d >= least) continue;
        nearest = s;
        least = d;
    }
    return nearest;
}
Objects<KnownSector>* MasterMind::path(int32_t x, int32_t y, KnownSector* to, bool by_car) {
    if (sector_at(x, y) == to || !paths) return nullptr;
    auto* const way = create_objects<KnownSector>(false);
    const logic::WayPoint* p = by_car ? paths->find_road(x, y, to->x, to->y) : paths->find(x, y, to->x, to->y);
    for (; p; p = p->next.get()) if (p->border) list_of(way).append(sector(p->sector_ahead()->id));
    list_of(way).append(to);
    return way;
}
Criminal* MasterMind::add_crime(const KnownThing* unit, float crime) {
    const int32_t number = unit->number();
    if (criminals->size() <= number) list_of(criminals.get()).reserve(number + 1, 4);
    Criminal* c = (*criminals)[number];
    if (!c) {
        c = create<Criminal>();
        port::virtual_call<void>(c, Node::kSetId, number);
        list_of(criminals.get()).put(number, c);
    }
    enum Slot : uint32_t { kSetCrime = 56, kSetTime = 59 };
    port::virtual_call<float>(c, kSetCrime, float(double(c->crime) + crime));
    port::virtual_call<void>(c, kSetTime, time);
    return c;
}

// ---- crews ----------------------------------------------------------------------------------------------
Bot* MasterMind::bot(int32_t player) const {
    for (Bot* b = first_of<Bot>(bots.get()); b; b = next_of(b)) if (b->id == player) return b;
    return nullptr;
}
CrewAssignment* MasterMind::crew(int32_t i) const { return crews ? list_of(crews.get()).at(i) : nullptr; }
CrewAssignment* MasterMind::crew_with_estimate(int32_t id) const {
    for (int32_t i = 0; i < crews->size(); ++i) if (CrewAssignment* const c = (*crews)[i]; c->estimate && c->estimate->id == id) return c;
    return nullptr;
}
CrewAssignment* MasterMind::new_crew() {
    auto* const c = create<CrewAssignment>();
    list_of(crews.get()).append(c);
    return c;
}
void MasterMind::make_crew(const Numbers* units, Objective* o) {
    CrewAssignment* const c = new_crew();
    Crew* const estimate = create<Crew>();
    set(c->estimate, estimate);
    int32_t team = -1;
    for (int32_t i = 0; i < units->count; ++i) {
        KnownUnit* const u = unit((*units)[i]);
        if (!u) {
            base::debug("(BOT) HBMasterMind::AddAssigment(...) with thing {} that is not a unit\n", (*units)[i]);
            continue;
        }
        if (team == -1) team = u->team();
        else if (team != u->team()) base::debug("(BOT) HBMasterMind::AddAssigment(...) with units owned by different players {} and {}\n", team, u->team());
        if (u->crew) u->crew->remove(u);
        c->add(u);
    }
    estimate->change_team(team);
    if (o) {
        estimate->fixed |= 1;
        set(c->objective, o);
    }
    c->update();
}
void MasterMind::add_to_crew(KnownUnit* u) {
    if (!u || u->kind() > kLastUnitKind) return;
    CrewAssignment* mine = nullptr;
    const auto search = [&](auto matches) {
        for (int32_t i = 0; i < crews->size(); ++i) {
            CrewAssignment* const c = (*crews)[i];
            if (c->estimate && c->estimate->team == u->team() && matches(c) && c->sector == u->sector_number()) return c; // the original crashes without an estimate
        }
        return static_cast<CrewAssignment*>(nullptr);
    };
    const auto make = [&](Objective* o) {
        CrewAssignment* const c = new_crew();
        set(c->estimate, create<Crew>());
        if (o) {
            c->estimate->change_team(u->team());
            c->estimate->fixed |= 1;
        }
        c->sector = u->sector_number();
        set(c->objective, o);
        return c;
    };
    for (Objective* o = first_of<Objective>(objectives.get()); o; o = next_of(o)) {
        if (!(o->priority >= 0) || !o->has_unit(u->number())) continue;
        if (CrewAssignment* const c = search([&](const CrewAssignment* a) { return a->objective.get() == o; })) { mine = c; break; }
        if (!mine) mine = make(o);
    }
    if (!mine) mine = search([](const CrewAssignment* a) { return !a->estimate->objective; });
    if (!mine) mine = make(nullptr);
    mine->estimate->change_team(u->team());
    mine->add(u);
}
void MasterMind::update_crews() {
    for (int32_t i = 0; i < things->count; ++i) {
        KnownUnit* const u = unit(i);
        if (!u || u->kind() > kLastUnitKind || !(u->info->health > 0) || u->crew) continue;
        CrewAssignment* mine = nullptr;
        for (int32_t n = 0; n < crews->size() && !mine; ++n)
            if (CrewAssignment* const c = (*crews)[n]; c->team() == u->team() && u->sector_number() == c->sector && !c->objective) mine = c;
        if (!mine) {
            mine = new_crew();
            mine->sector = mine->destination = u->sector_number();
        }
        mine->add(u);
    }
    for (int32_t i = 0; i < crews->size(); ++i) {
        CrewAssignment* const c = (*crews)[i];
        c->update();
        if (!c->size()) list_of(crews.get()).erase(i--);
    }
}

// ---- thinking -------------------------------------------------------------------------------------------
bool MasterMind::step() {
    using Clock = std::chrono::steady_clock;
    const auto begun = Clock::now();
    if (time == 0) first_round();
    else if (time % kStepsForRound == 0) {
        update_crews();
        next_round(choose_line());
        remove_idle_tasks();
    }
    ++time;
    expand_open_situations();
    speed = int32_t(std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - begun).count());
    return true;
}
void MasterMind::open_situation(Situation* s) { open[s->player()]->append(s); }
void MasterMind::first_round() {
    auto* const s = create<Situation>();
    set(root, s);
    for (int32_t i = 0; i < crews->size(); ++i) {
        CrewAssignment* const c = (*crews)[i];
        c->update();
        root->add_crew(c->estimate.get());
        c->estimate->estimate(c);
    }
    root->compute_vehicles();
    root->compute_trouble();
    root->set_money(money);
    root->compute_strength();
    root->compute_scores(objectives.get());
    open_situation(root.get());
    shown = root;
}
double MasterMind::likelihood(int32_t player, const Situation* s) const {
    double same = 0;
    int32_t count = 0;
    for (int32_t i = 0; const Crew* const c = s->crew(i); ++i) {
        if (c->team != player) continue;
        ++count;
        for (int32_t n = 0; n < crews->size(); ++n) {
            const CrewAssignment* const a = (*crews)[n];
            if (a->estimate && a->estimate->id == c->id && a->sector == c->sector) same += 1;
        }
    }
    return count < 1 ? 1 : same / count;
}
// Follows the best line of play to the end of the round. The players of the computer begin what they do there.
Situation* MasterMind::choose_line() {
    Situation* s = root.get();
    if (!s) return nullptr;
    while (s->count) {
        if (s->ply / kPlayers != root->ply / kPlayers) return s;
        const int32_t player = s->player();
        Situation* next;
        if (bot(player)) {
            next = s->first_of_player(player);
            for (const Situation* n = next; n && n != s; n = n->parent()) if (n->moved) begin_task(n->moved.get());
        } else next = s->likeliest(player);
        if (!next) return s;                      // the original crashes
        s = next;
        if (s->player() == player && !s->count) {
            s->next_ply();
            break;
        }
    }
    return s;
}
void MasterMind::begin_task(const Crew* wanted) {
    Bot* const b = bot(wanted->team);
    if (!b) return;
    for (int32_t i = 0; i < crews->size(); ++i) {
        CrewAssignment* const c = (*crews)[i];
        Proposition* const p = wanted->proposition.get();
        if (!c->estimate || c->estimate->id != wanted->id || !p) continue;
        Task* const t = p->get_task();
        if (!t || c->task.get() == t || (c->task && c->task->kind() == TaskKind::SelfDefence)) continue;
        if (c->task) {
            c->task->assign(nullptr);
            c->task = {};
        }
        t->assign(c);
        b->add(t);
        if (t->start()) continue;
        if (t->is_ordered()) t->assign(nullptr);
        else base::destroy_object(t);
        c->task = {};
        p->set_task(nullptr);
    }
}
void MasterMind::merge_crews(int32_t i) {
    CrewAssignment* const c = (*crews)[i];
    Crew* const mine = c->estimate.get();
    const auto same_proposition = [&](const Crew* other) {
        Proposition *const a = mine->proposition.get(), *const b = other->proposition.get();
        return a && b ? a->known_key() == b->known_key() : !a && !b;
    };
    const auto may_change = [](const CrewAssignment* a) { return !a->task || !a->task->is_ordered(); };
    for (int32_t n = i + 1; n < crews->size();) {
        CrewAssignment* const other = (*crews)[n];
        const Crew* const theirs = other->estimate.get();
        if (c->team() != other->team() || c->sector != other->sector || !theirs || theirs->fixed & 1 || mine->objective.get() != theirs->objective.get() || !same_proposition(theirs) ||
            !may_change(other) || !may_change(c)) {
            ++n;
            continue;
        }
        base::destroy_object(other->task.get());
        c->add_all(other);
        list_of(crews.get()).erase(n);
        if (!c->task) continue;
        c->task->stop();
        c->task->assign(c);
        c->task->start();
    }
}
void MasterMind::take_over_estimate(CrewAssignment* c, const Situation* chosen, int32_t place) {
    const Crew* const there = chosen->crew_with_id(c->estimate->id);
    if (!there) return;
    auto* const estimate = allocate<Crew>();
    estimate->construct_copy(there);
    estimate->change_id(place);
    if (there->fixed & 1 && !(c->objective->priority >= 0)) {
        estimate->fixed &= ~1;
        if (c->task) c->task->assign(nullptr);
        c->objective = {};
        estimate->objective = {};
    }
    estimate->take_proposition(there->proposition && c->task ? there->proposition->copy() : nullptr);
    if (there->path) {
        auto* const own = create_objects<KnownSector>(false);
        for (int32_t i = 0; i < there->path->size(); ++i) list_of(own).append((*there->path)[i]);
        estimate->take_path(own);
    }
    set(c->estimate, estimate);
}
void MasterMind::give_default_task(CrewAssignment* c) {
    Bot* const b = bot(c->team());
    if (!b) return;
    Task* const t = create<Task>();
    t->assign(c);
    b->add(t);
    if (t->start()) return;
    b->remove(t);
    c->task = {};
}
void MasterMind::park_vehicle(KnownVehicle* v) {
    const int32_t x = v->x(), y = v->y();
    KnownSector* s = sector(map->sector(x, y));
    if (!s) s = nearest_sector(x, y);
    KnownSector* const before = v->parked_in.get();
    if (!s || s == before) return;
    if (before) before->remove_vehicle(v);
    s->add_vehicle(v);
}
void MasterMind::next_round(Situation* chosen) {
    auto* const next = create<Situation>();
    enum Slot : uint32_t { kSetTime = 75, kSetPly = 78 };
    port::virtual_call<void>(next, kSetPly, chosen->ply);
    port::virtual_call<void>(next, kSetTime, chosen->time);
    next->set_money(money);
    for (int32_t i = 0; i < crews->size();) {
        CrewAssignment* const c = (*crews)[i];
        if (!c->size()) {
            list_of(crews.get()).erase(i);
            continue;
        }
        if (c->task && c->task->is_over()) {
            c->task->assign(nullptr);
            c->task = {};
        }
        if (!c->estimate) {
            set(c->estimate, create<Crew>());
            c->estimate->change_team(c->team());
        } else {
            if (!(c->estimate->fixed & 1)) merge_crews(i);
            take_over_estimate(c, chosen, i);
        }
        next->add_crew(c->estimate.get());
        c->estimate->estimate(c);
        if (!c->task) give_default_task(c);
        ++i;
    }
    for (const auto& list : open) list->clear();
    for (int32_t i = 0; i < things->count; ++i) {
        if (KnownVehicle* const v = vehicle(i)) park_vehicle(v);
        const KnownUnit* const u = unit(i);
        if (!u || !(u->info->status & status::kHasLoot)) continue;
        if (Criminal* const known = criminal(i); !known) add_crime(u, kLootCrime);
        else if (!(known->crime >= kLootCrime)) port::virtual_call<float>(known, 56, kLootCrime);
    }
    next->compute_strength();
    next->compute_trouble();
    next->compute_vehicles();
    next->compute_scores(objectives.get());
    for (int32_t i = 0; i < sectors->size(); ++i) if (KnownSector* const s = (*sectors)[i]) s->trouble = 0;
    base::destroy_object(root.get());
    set(root, next);
    open_situation(next);
    shown = root;
}
void MasterMind::remove_idle_tasks() {
    const auto is_needed = [&](const Task* t) {
        if ((t->assignment && t->assignment->count) || t->is_ordered()) return true;
        for (int32_t i = 0; i < crews->size(); ++i) if (const CrewAssignment* const c = (*crews)[i]; c && c->task.get() == t) return true;
        for (int32_t i = 0; const Crew* const c = root->crew(i); ++i) if (c->proposition && c->proposition->task.get() == t) return true;
        return false;
    };
    for (Bot* b = first_of<Bot>(bots.get()); b; b = next_of(b))
        for (int32_t i = 0; Task* const t = b->tasks && i < b->tasks->count ? static_cast<Task*>(b->tasks->at(i)) : nullptr;) {
            if (is_needed(t)) ++i;
            else b->remove(t);
        }
}
// All situations below this one in which the same player moves.
void collect_children(Pointers<Situation>* list, const Situation* s) {
    for (Situation* child = first_of<Situation>(s); child; child = next_of(child)) {
        if (child->ply != s->ply) continue;
        list->append(child);
        collect_children(list, child);
    }
}
void MasterMind::expand_open_situations() {
    constexpr int32_t kForPlayer = 2;             // situations in one step
    const int32_t most = (kStepsForRound - time % kStepsForRound) * 8;
    for (int32_t player = 0; player < kPlayers; ++player)
        for (int32_t n = 0; n < kForPlayer; ++n) {
            Pointers<Situation>& list = *open[player];
            if (!list.count) break;
            Situation* const s = list[list.count - 1];
            list.reserve(list.count - 1, 4);
            if (!s) break;
            if (s->player() != player) {
                base::debug("(BOT) Situation of player {} in the list of player {}\n", s->player(), player);
                continue;
            }
            Situation* const best = s->expand(objectives.get());
            collect_children(&list, s);
            if (list.count > most) list.reserve(most, 4);
            // A fault of the original: it looks whether the situation is in the list already, but its lists never find anything.
            if (best) open_situation(best);
        }
}

// ---- orders from the level ------------------------------------------------------------------------------
void MasterMind::command_objective(int32_t number, int32_t place, const char* value) {
    constexpr int32_t kPriority = 2, kUnits = 3;
    for (int32_t i = 0; i < objectives->count; ++i) {
        auto* const o = static_cast<Objective*>(objectives->at(i));
        if (!o || o->number() != number) continue;
        switch (place) {
        case 0: case 1: base::debug("(BOT) The number and the player of an objective cannot be changed\n"); break;
        case kPriority:
            o->change_priority(strcasecmp(value, "Off") == 0 ? Objective::kOff : float(std::strtod(value, nullptr) * double(0.01f)));
            break;
        case kUnits: {
            Numbers* const units = numbers_from_text(value);
            o->assign(units);
            delete_array(units);
            break;
        }
        default: o->set_property(place, value);
        }
    }
}
// What the police know. what: 1 everybody in these sectors, 2 these units, 3 everybody who carries loot; player -1: of all players.
void MasterMind::command_police(int32_t what, int32_t player, const char* text) {
    const auto accuse = [&](KnownUnit* u) {
        add_crime(u, 1);
        if (KnownSector* const s = u->sector()) s->trouble += 1;
    };
    const auto matches = [&](const KnownUnit* u) { return u && (player == -1 || u->team() == player); };
    if (what == 1) {
        Numbers* const wanted = numbers_from_text(text);
        if (!wanted) return;
        for (int32_t i = 0; i < things->count; ++i) {
            KnownUnit* const u = unit(i);
            if (matches(u)) for (const int32_t n : *wanted) if (u->sector_number() == n) accuse(u);
        }
        delete_array(wanted);
    } else if (what == 2) {
        const Numbers* const units = numbers_from_text(text); // the original does not give them back
        if (units) for (const int32_t n : *units) if (KnownUnit* const u = as_unit(thing(n)); matches(u)) accuse(u); // the original reads behind the list for larger numbers
    } else if (what == 3) {
        for (int32_t i = 0; i < things->count; ++i) if (KnownUnit* const u = unit(i); matches(u) && u->info->status & status::kHasLoot) accuse(u);
    }
}
} // namespace hgn::opponents
