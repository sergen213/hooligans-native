#include "opponents/objectives.h"
#include "opponents/master_mind.h"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace hgn::opponents {
namespace {
using logic::UnitKind;
template <class T, class... A> void propose_to(NodeList* ideas, float priority, A... values) {
    auto* const p = create<T>(values...);
    ideas->append(p);
    p->set_priority(priority);
}
template <class Do> void for_each_crew(const Situation* s, Do act) {
    for (int32_t i = 0; Crew* const c = s->crew(i); ++i) act(c);
}
bool is_enemy(const Crew* c, int32_t player) { return c->team != player && c->team; }
bool contains(const Numbers* n, int32_t v) { return std::ranges::contains(n->begin(), n->end(), v); }
int32_t border_count(const Sector* s) { return s->borders ? s->borders->count : 0; }
uint32_t sector_behind(const SectorBorder* b, const Sector* here) {
    if (b->left.get() == here && b->right) return b->right->id;
    if (b->right.get() == here && b->left) return b->left->id;
    return kNoSector;
}
KnownSector* sector_of_thing(int32_t number) {
    KnownThing* const t = master_mind()->thing(number);
    return t ? t->sector() : nullptr;
}
float share_of_two(double x) { return float(arc_tangent_times(x, kTwoByPi)); } // 0 to 1
// How strong the player and all others are in a sector.
struct Strength {
    double mine;
    float others;
    Strength(const Situation* s, int32_t sector, int32_t player) : mine(s->strength_of(sector, player)), others(s->strength_of_others(sector, player)) {}
};
// The better the enemies are beaten, the more. Without enemies some presence is enough.
void add_fight(float& sum, const Strength& s, bool counts) {
    if (s.others > 0) sum = float(arc_tangent_times(s.mine - s.others, kTwoByPi) + sum);
    else if (counts) sum = float(sum + arc_tangent_times(s.mine, kTwoByPi) * 0.4f);
}
// A fault of the original: it uses the variable of the situation for the sum and forgets to set it to 0, so the address is part of it.
float address_as_number(const Situation* s) { return std::bit_cast<float>(guest::to_guest(s)); }
} // namespace

// ---- with a list -----------------------------------------------------------------------------------------
void ListObjective::list_sectors(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Sectors", targets.get());
}
void ListObjective::list_targets(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Targets", targets.get());
}
int32_t ListObjective::set_property(int32_t place, const char* text) {
    if (place != 4) return Own::set_property(this, place, text);
    set_numbers(targets, text);
    return 0;
}
bool ListObjective::is_in(const Crew* c) const { return contains(targets.get(), c->sector) || contains(targets.get(), c->destination); }

double AvoidObjective::value(Situation* s) {
    double v = 0;
    for_each_crew(s, [&](const Crew* c) {
        if (c->team != player()) return;
        if (is_in(c)) v -= 1;
        if (c->path) for (int32_t i = 0; i < c->path->size(); ++i)
            if (const KnownSector* const on_the_way = (*c->path)[i]; on_the_way && contains(targets.get(), on_the_way->number())) v -= 0.5 / (i + 1.0);
    });
    return v;
}

NodeList* DonutObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    for (const int32_t n : *targets) propose_to<MoveProposition>(ideas, 0.2f, n);
    return ideas;
}

NodeList* PartyObjective::propose(Situation* s) {
    constexpr int32_t kPub = 3;
    NodeList* const ideas = Own::propose(this, s);
    for (const int32_t n : *targets) {
        Proposition* last = create<MoveProposition>(n);
        const auto add = [&](float priority) {
            ideas->append(last);
            last->set_priority(priority);
        };
        add(0.2f);
        const KnownSector* const here = master_mind()->sector(n);
        if (!here) continue;                      // the original crashes
        for (int32_t i = 0; const KnownBuilding* const b = here->building(i); ++i) {
            last->set_priority(0.4f);             // a fault of the original: this is not always the move
            if (b->info->building_kind != kPub) continue;
            if (!b->team() || b->team() == player()) {
                last = create<BeerProposition>(n, 0.8f);
                add(0.5f);
                continue;
            }
            Numbers* const pub = create_numbers();
            pub->append(b->number());
            last = create<DestroyProposition>(static_cast<const Numbers*>(pub));
            add(0.7f);
            delete_array(pub);
        }
    }
    propose_to<ChantProposition>(ideas, 0.3f);
    return ideas;
}
double PartyObjective::value(Situation* s) {
    double sum = 0;
    for_each_crew(s, [&](const Crew* c) { sum += c->loyalty * arc_tangent_times(c->support * double(0.3f), kTwoByPi) + c->intoxication * double(0.7f); });
    return arc_tangent_times(sum, kTwoByPi) + Own::value(this, s);
}

NodeList* TroubleObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    for (int32_t i = 0; i < targets->count; ++i) {
        const int32_t n = (*targets)[i];
        const KnownSector* const here = master_mind()->sector(n);
        if (!here) continue;
        const Sector* const sector = here->sector.get();
        bool has_enemies = false;
        for_each_crew(s, [&](const Crew* c) {
            if (!is_enemy(c, player())) return;
            if (uint16_t(c->sector) == here->number()) {
                propose_to<MoveProposition>(ideas, 0.4f, n);
                propose_to<AttackProposition>(ideas, 0.8f, int32_t(c->id));
                has_enemies = true;
            }
            if (here->bricks) for (int32_t k = 0; k < border_count(sector); ++k) {
                const SectorBorder* const b = sector->border(k);
                if (!b->is_open(SectorBorder::kThrow)) continue;
                if (const uint32_t beside = sector_behind(b, sector); beside != kNoSector && uint16_t(c->sector) == beside)
                    propose_to<BrickProposition>(ideas, 0.4f, int32_t(c->id), here->bricks->number());
            }
        });
        if (!has_enemies) propose_to<MoveProposition>(ideas, float(double(i) / targets->count * 0.4f), n);
    }
    return ideas;
}
double TroubleObjective::value(Situation* s) {
    float sum = 0;
    for (const int32_t n : *targets) {
        const Strength strength(s, n, player());
        add_fight(sum, strength, is_not_zero(strength.mine));
    }
    return double(sum) / targets->count + Own::value(this, s);
}

NodeList* DefendObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    // Where nobody else is, somebody of ours is needed most.
    const auto need = [&](int32_t sector, float share) { return float(0.1f + arc_tangent_times(s->strength_of_others(sector, player()), kTwoByPi) * share); };
    const auto weakness = [](const Crew* c) { return float(arc_tangent_times(c->exact_strength(), kOneByPi) + 0.5); };
    for (const int32_t n : *targets) {
        const KnownSector* const here = master_mind()->sector(n);
        if (!here) continue;                      // the original crashes
        const Sector* const sector = here->sector.get();
        propose_to<MoveProposition>(ideas, need(n, 0.2f), n);
        for (int32_t i = 0; i < border_count(sector); ++i) {
            SectorBorder* const b = sector->border(i);
            const uint32_t beside = sector_behind(b, sector);
            if (beside == kNoSector) continue;
            if (b->is_open(SectorBorder::kWalk) && !contains(targets.get(), int32_t(beside))) propose_to<GuardBorderProposition>(ideas, need(int32_t(beside), 0.6f), number_of(b), n);
            if (here->bricks && b->is_open(SectorBorder::kThrow)) for_each_crew(s, [&](const Crew* c) {
                if (c->sector == int32_t(beside) && is_enemy(c, player())) propose_to<BrickProposition>(ideas, weakness(c), int32_t(c->id), here->bricks->number());
            });
        }
    }
    for_each_crew(s, [&](const Crew* c) {
        if (is_enemy(c, player()) && !(c->specials >> int32_t(UnitKind::Police) & 1) && is_in(c)) propose_to<AttackProposition>(ideas, weakness(c), int32_t(c->id));
    });
    return ideas;
}
double DefendObjective::value(Situation* s) {
    float sum = 0;
    for (const int32_t n : *targets) {
        const Strength strength(s, n, player());
        if (strength.others > 0) sum = -share_of_two(strength.others); // a fault of the original: the sectors before are forgotten
        if (strength.mine > 0) sum = float(sum + arc_tangent_times(strength.mine, kTwoByPi) * 0.4f);
    }
    return double(sum) / targets->count + Own::value(this, s);
}

NodeList* MoneyObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    const auto less = [](float most, float strength) { return float(most - arc_tangent_times(strength, kTwoByPi) * 0.5); };
    for (const int32_t n : *targets) {
        propose_to<MoveProposition>(ideas, less(0.6f, s->strength_of_others(n, player())), n);
        propose_to<LootProposition>(ideas, less(1, s->strength_of(n, kPolice)), n);
    }
    return ideas;
}
double MoneyObjective::value(Situation* s) {
    float sum = 0;
    for (const int32_t n : *targets) {
        const Strength strength(s, n, player());
        if (strength.others > 0) sum = float(sum + (arc_tangent_times((strength.mine - strength.others) * 0.1f, kOneByPi) + 0.5 - 0.25) * 0.7f);
        else sum = float(sum + arc_tangent_times(strength.mine * 0.1f, kOneByPi) * 0.6f + 0.20000002f); // that last digit is in the original
    }
    int32_t gain = 0;                             // of the moves since the last round began, and of the one before
    const Situation* before;
    for (const Situation* at = s;; at = before) {
        before = at->parent();
        if (!before) break;
        gain += std::max(at->money.get()[player()] - before->money.get()[player()], 0);
        if (before->ply / opponents::kPlayers != s->ply / opponents::kPlayers) break;
    }
    return double(sum) / targets->count + arc_tangent_times(gain * double(0.01f), kTwoByPi) + Own::value(this, s);
}

NodeList* ControlObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    for (const int32_t n : *targets) {
        const KnownThing* const t = master_mind()->thing(n);
        const KnownSector* const there = sector_of_thing(n);
        if (!there || t->team() == player()) continue;
        const int32_t sector = there->number();
        if (!t->team()) {
            propose_to<MoveProposition>(ideas, 0.3f, sector);
            propose_to<BeerProposition>(ideas, 0.8f, sector, 0.2f);
            continue;
        }
        Numbers* const thing = create_numbers();
        propose_to<MoveProposition>(ideas, 0.3f, sector);
        thing->set_count(1);
        (*thing)[0] = t->number();
        propose_to<DestroyProposition>(ideas, 0.8f, static_cast<const Numbers*>(thing));
        delete_array(thing);
    }
    return ideas;
}
double ControlObjective::value(Situation* s) {
    float sum = address_as_number(s);
    for (const int32_t n : *targets) if (const KnownThing* const t = master_mind()->thing(n)) {
        if (t->team() == player()) sum += 1;
        else if (t->team()) sum -= 1;
    }
    return double(sum) / targets->count + Own::value(this, s);
}

NodeList* DestroyObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    Numbers* const thing = create_numbers();
    thing->set_count(1);
    for (const int32_t n : *targets) {
        KnownThing* const t = master_mind()->thing(n);
        const KnownSector* const there = t && !t->is_gone() ? t->sector() : nullptr;
        if (!there) continue;
        propose_to<MoveProposition>(ideas, 0.5f, int32_t(there->number()));
        (*thing)[0] = n;
        propose_to<DestroyProposition>(ideas, 1, static_cast<const Numbers*>(thing));
    }
    delete_array(thing);
    return ideas;
}

NodeList* EnterObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    for (const int32_t n : *targets) {
        const KnownSector* const there = sector_of_thing(n);
        if (!there) continue;
        propose_to<MoveProposition>(ideas, 0.5f, int32_t(there->number()));
        Numbers* const thing = create_numbers();
        thing->append(n);
        propose_to<EnterProposition>(ideas, 0.7f, static_cast<const Numbers*>(thing));
        delete_array(thing);
    }
    return ideas;
}

NodeList* ProtectObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    for (const int32_t n : *targets) if (const KnownSector* const there = sector_of_thing(n)) {
        propose_to<MoveProposition>(ideas, 0.5f, int32_t(there->number()));
        propose_to<GuardProposition>(ideas, 0.7f, int32_t(there->number()));
    }
    return ideas;
}
double ProtectObjective::value(Situation* s) {
    float sum = address_as_number(s);
    for (const int32_t n : *targets) if (const KnownSector* const there = sector_of_thing(n)) {
        const Strength strength(s, there->number(), player());
        add_fight(sum, strength, strength.mine > 0);
    }
    return double(sum) / targets->count + Own::value(this, s);
}

void BackupObjective::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Vehicles", targets.get());
}
int32_t BackupObjective::set_property(int32_t place, const char* text) {
    if (place != 4) return Own::set_property(this, place, text);
    set_numbers(targets, text);
    if (!targets) set(targets, create_numbers());
    return 0;
}
NodeList* BackupObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    for_each_crew(s, [&](const Crew* c) {
        if (!is_enemy(c, player()) || !(c->crime > 0)) return;
        const auto arrest = [&](int32_t prison) { propose_to<ArrestProposition>(ideas, share_of_two(c->crime), int32_t(c->id), prison); };
        if (!targets || !targets->count) arrest(0);
        else for (const int32_t prison : *targets) arrest(prison);
    });
    const int32_t count = sectors_of(master_mind()->map.get())->sectors->size();
    for (int32_t i = 0; i < count; ++i) {
        const double trouble = s->trouble_in(i);
        if (!is_not_zero(trouble)) continue;
        propose_to<DriveProposition>(ideas, share_of_two(trouble - 0.1f), i, static_cast<const Numbers*>(targets.get()));
        propose_to<MoveProposition>(ideas, share_of_two(trouble - 0.2f), i);
    }
    return ideas;
}
double BackupObjective::value(Situation* s) { return arc_tangent_times(0, kTwoByPi) + Own::value(this, s); }

void PatrolObjective::on_free() {
    ListObjective::on_free();
    if (suspects) suspects->delete_this();
}
NodeList* PatrolObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    for (const auto* n = static_cast<const base::DataNode*>(suspects->first.get()); n; n = static_cast<const base::DataNode*>(n->next.get()))
        propose_to<CheckProposition>(ideas, 0.8f, guest::ptr<KnownThing>(n->data)->number());
    for (int32_t i = 0; i < targets->count; ++i) {
        const int32_t n = (*targets)[i];
        const auto danger = [&](float share) { return float(arc_tangent_times(s->strength_of_others(n, player()), kTwoByPi) * share); };
        if (!i) propose_to<MoveProposition>(ideas, 0.1f, n);
        propose_to<PatrolProposition>(ideas, danger(0.5f), n);
        for_each_crew(s, [&](const Crew* c) { if (c->sector == n && is_not_zero(c->crime)) propose_to<ArrestProposition>(ideas, share_of_two(c->crime), int32_t(c->id), 0); });
        propose_to<GuardProposition>(ideas, danger(0.3f), n);
    }
    return ideas;
}
double PatrolObjective::value(Situation* s) { return arc_tangent_times(0.0 / targets->count, kOneByPi) + Own::value(this, s) + 0.5; }

// ---- clear -----------------------------------------------------------------------------------------------
void ClearObjective::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Sectors", sectors.get());
    if (destination != -1) return add_property(names, values, "Destination", destination);
    add_text(names, "Destination");
    add_text(values, " ");
}
int32_t ClearObjective::set_property(int32_t place, const char* text) {
    if (place != 4 && place != 5) return Own::set_property(this, place, text);
    if (place == 4) {
        set_numbers(sectors, text);
        delete_array(borders.get());
        borders = {};
    } else if (std::sscanf(text, "%d", &destination) != 1) destination = -1;
    return 0;
}
void ClearObjective::find_borders() {
    MasterMind* const m = master_mind();
    set(borders, create_numbers());
    borders->set_count(sectors->count);
    for (int32_t i = 0; i < sectors->count; ++i) {
        const KnownSector* const here = m->sector((*sectors)[i]);
        (*borders)[i] = -1;
        KnownSector* const goal = m->sector(destination);
        if (!here || !goal) continue;             // the original crashes
        Objects<KnownSector>* const path = m->path(here->x, here->y, goal, false);
        if (!path) continue;
        if (path->size() > 0) (*borders)[i] = here->border_with(m->sector((*path)[0]->number()));
        base::destroy_object(path);
    }
}
NodeList* ClearObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    if (!borders) find_borders();
    for (int32_t i = 0; i < sectors->count; ++i) {
        const int32_t border = (*borders)[i], n = (*sectors)[i];
        if (border < 0) continue;
        const float need = share_of_two(s->strength_of_others(n, player()));
        propose_to<MoveProposition>(ideas, need, n);
        propose_to<RoutProposition>(ideas, need, n, border);
    }
    for_each_crew(s, [&](const Crew* c) {
        if (is_enemy(c, player()) && (contains(sectors.get(), c->sector) || contains(sectors.get(), c->destination)))
            propose_to<GasProposition>(ideas, float(arc_tangent_times(c->consciousness, kOneByPi) + 0.5), int32_t(c->id));
    });
    return ideas;
}
double ClearObjective::value(Situation* s) {
    float sum = 0;
    for (const int32_t n : *sectors) sum = float(arc_tangent_times(s->strength_of_others(n, player()) * double(0.1f), kTwoByPi) + sum);
    return 1.0 - arc_tangent_times(double(sum) / sectors->count, kTwoByPi) + Own::value(this, s);
}

// ---- contain ---------------------------------------------------------------------------------------------
void ContainObjective::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    if (sector != -1) add_property(names, values, "Sector", sector);
    else {
        add_text(names, "Sector");
        add_text(values, " ");
    }
    add_property(names, values, "Units", units.get());
}
int32_t ContainObjective::set_property(int32_t place, const char* text) {
    if (place != 4 && place != 5) return Own::set_property(this, place, text);
    if (place == 5) set_numbers(units, text);
    else if (std::sscanf(text, "%d", &sector) != 1) sector = -1;
    return 0;
}
void ContainObjective::find_leaving_crews(const Situation* s) {
    for (int32_t i = 0; const Crew* const c = s->crew(i); ++i) {
        if (c->team == player() || c->sector != sector || c->destination == sector) continue;
        if (!crews) set(crews, create_numbers());
        else if (contains(crews.get(), int32_t(c->id))) return; // a fault of the original: it does not look at the others
        crews->append(int32_t(c->id));
    }
}
NodeList* ContainObjective::propose(Situation* s) {
    NodeList* const ideas = Own::propose(this, s);
    propose_to<MoveProposition>(ideas, 0.2f, int32_t(sector));
    const KnownSector* const known = master_mind()->sector(sector);
    if (!known) return ideas;                     // the original crashes
    const Sector* const here = known->sector.get();
    const float need = share_of_two(s->strength_of_others(sector, player()));
    for (int32_t i = 0; i < border_count(here); ++i)
        if (SectorBorder* const b = here->border(i); b->is_open(SectorBorder::kWalk)) propose_to<CordonBorderProposition>(ideas, need, number_of(b), int32_t(sector));
    find_leaving_crews(s);
    if (crews) for (const int32_t id : *crews) if (const Crew* const c = s->crew_with_id(id)) {
        propose_to<MoveProposition>(ideas, 0.8f, int32_t(c->sector));
        propose_to<AttackProposition>(ideas, 1, id);
    }
    return ideas;
}
// How well the open borders are held by cordons.
double ContainObjective::value(Situation* s) {
    const double base_value = Own::value(this, s);
    const KnownSector* const known = master_mind()->sector(sector);
    if (!known) return base_value;                // the original crashes
    if (!(s->strength_of_others(sector, player()) > 0)) return base_value;
    const Sectors* const all = sectors_of(master_mind()->map.get());
    const Sector* const here = known->sector.get();
    const auto holds = [&](const Crew* c, SectorBorder* b) {
        Proposition* const p = c->proposition.get();
        return c->team == player() && p && p->kind() == TaskKind::CordonBorder && static_cast<const CordonBorderProposition*>(p)->border == number_of(b);
    };
    float held = 0, others = 0, open = 1;
    for (int32_t i = 0; i < border_count(here); ++i) {
        SectorBorder* const b = here->border(i);
        if (!b->is_open(SectorBorder::kWalk)) continue;
        const Vertex *const from = all->vertex(b->a), *const to = all->vertex(b->b);
        const auto length = float(std::sqrt(double(distance_squared(from->x - to->x, from->y - to->y))));
        bool is_first = true;
        for (int32_t k = 0; const Crew* const c = s->crew(k); ++k) {
            if (holds(c, b)) {
                held = float(arc_tangent_times(length / c->exact_strength(), kTwoByPi) + held);
                break;
            }
            others += 1;
            is_first = false;
        }
        if (is_first) open += 1;                  // a fault of the original: also when the first crew holds it
    }
    return double(held) / others / open + base_value;
}

// ---- tasks one after the other ---------------------------------------------------------------------------
void ProgramObjective::list_properties(Texts* names, Texts* values) {
    constexpr int32_t kLongest = 4096;
    Own::list_properties(this, names, values);
    add_text(names, "Tasks");
    if (!tasks || !tasks->size()) return add_text(values, " ");
    const port::Temporary<std::array<char, kLongest>> text;
    char* const all = text->data();
    all[0] = 0;
    for (int32_t i = 0; i < tasks->size(); ++i) {
        Task* const t = (*tasks)[i];
        t->describe(all + std::strlen(all));
        if (t->next) std::strcat(all, " ; ");     // a fault of the original: the tasks are not in a list, so it is missing at first
    }
    add_text(values, all);
}
int32_t ProgramObjective::set_property(int32_t place, const char* text) {
    if (place == 1) {
        Own::set_property(this, place, text);
        return 0;
    }
    if (place != 4) return Own::set_property(this, place, text);
    base::destroy_object(tasks.get());
    set(tasks, create_objects<Task>(false));
    while (text) {
        while (*text == ' ') ++text;
        Task* t = task_from_text(text);
        if (!t) t = create<Task>();
        list_of(tasks.get()).append(t);
        set(t->bot, master_mind()->bot(player()));
        t->flags |= Task::kOrdered;
        text = std::strchr(text, ';');
        if (text) ++text;
    }
    return 0;
}
bool ProgramObjective::read_tasks(Stream* s) {
    set(tasks, static_cast<Objects<Task>*>(base::load_object(base::kProgram, s, nullptr)));
    return true;
}
bool ProgramObjective::write_tasks(Stream* s) {
    if (!tasks) set(tasks, create_objects<Task>(false));
    return base::save_object(base::kProgram, tasks.get(), s, 0);
}
// The first task that is not done, and in the end the last one again.
NodeList* ProgramObjective::propose(Situation*) {
    auto* const ideas = base::construct_xiii_list(base::kProgram, allocate<NodeList>());
    Task* next = nullptr;                         // without any task the original takes its own list for one, and crashes later
    for (int32_t i = 0; i < tasks->size(); ++i) {
        next = (*tasks)[i];
        if (next && !next->is_done()) break;
    }
    if (next) propose_to<ProgramProposition>(ideas, 1, next);
    return ideas;
}
void ProgramProposition::describe(char* text) const {
    if (!task) {
        std::strcpy(text, "Program nuthin");
        return;
    }
    const port::Temporary<std::array<char, 256>> words;
    task->describe(words->data());
    std::sprintf(text, "Program %s", words->data());
}
} // namespace hgn::opponents
