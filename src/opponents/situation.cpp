#include "opponents/situation.h"
#include "opponents/master_mind.h"

namespace hgn::opponents {
namespace {
int32_t sector_count() { return sectors_of(master_mind()->map.get())->sectors->size(); }
// Like the original's own copies: blocks belong to the situation as long as the flag of the block is not set.
template <class T> void copy(Ptr<T>& to, const Ptr<T>& from, int32_t count) { std::memcpy(to.get(), from.get(), size_t(count) * sizeof(T)); }
} // namespace

void Situation::construct() {
    base::construct_xiii_list(base::kProgram, this);
    begin(this, kTable);
    time = ply = key = 0;
    strength = {};
    crews = {};
    money = {};
    scores = best_scores = objective_scores = {};
    moved = {};
    best = {};
    vehicle_count = {};
    trouble = {};
    changed = ~0u;
    ++variable<int32_t>(original::kSituationsMade);
}
void Situation::construct_child(const Situation* from) {
    base::construct_xiii_list(base::kProgram, this);
    begin(this, kTable);
    flags = from->flags | kAll;
    time = from->time;
    ply = from->ply;
    strength = from->strength;
    vehicle_count = from->vehicle_count;
    trouble = from->trouble;
    crews = from->crews;
    money = from->money;
    objective_scores = from->objective_scores;
    scores = best_scores = {};
    moved = {};
    key = from->key;
    changed = 0;
    best = {};
    ++variable<int32_t>(original::kSituationsMade);
}
void Situation::on_delete() {
    begin(this, kTable);
    ++variable<int32_t>(original::kSituationsEnded);
    base::destruct_object(base::kProgram, this);
}
void Situation::on_free() {
    const auto release = [&](uint32_t shared, auto& block) {
        if (flags & shared || !block) return;
        guest::free(block.value);
        block = {};
    };
    release(kStrength, strength);
    release(kVehicles, vehicle_count);
    release(kTrouble, trouble);
    if (!(flags & kCrews) && crews) {
        for (int32_t i = 0; i < crews->size(); ++i) if (Crew* const c = (*crews)[i]; c->situation.get() == this) base::destroy_object(c);
        destroy(crews);
    }
    release(kMoney, money);
    if (!(flags & kScores) && scores) {
        if (best_scores && best_scores.value != scores.value) {
            guest::free(best_scores.value);
            best_scores = {};
        }
        release(kScores, scores);
    }
    release(kObjectiveScores, objective_scores);
}

float Situation::strength_of_others(int32_t sector, int32_t player) const {
    float sum = 0;
    for (int32_t i = 0; i < opponents::kPlayers; ++i) if (i != player) sum = strength_of(sector, i) + sum;
    return sum;
}
Crew* Situation::crew_with_id(int32_t id) const {
    for (int32_t i = 0; i < crews->size(); ++i) if ((*crews)[i]->id == id) return (*crews)[i];
    return nullptr;
}

// ---- the game tree --------------------------------------------------------------------------------------
void Situation::next_ply() {
    if (count || !(flags & kPlayers)) return;
    do ++ply; while (!(flags & 1u << (31 - player())));
    for (int32_t i = 0; i < crews->size(); ++i) {
        Crew* const c = (*crews)[i];
        if (c->team != player() || !c->proposition) continue;
        auto* const later = allocate<Crew>();
        later->construct_copy(c);
        Proposition* const p = c->proposition->copy();
        p->next_ply();
        later->take_proposition(p);
        replace_crew(c, later);
    }
}
Situation* Situation::expand(NodeList* objectives) {
    Situation* found = nullptr;
    const auto score = [&](const Situation* s) { return s->scores ? s->scores.get()[player()] : kNever; };
    for (Objective* o = first_of<Objective>(objectives); o; o = next_of(o)) {
        if (!(o->priority >= 0) || o->player() != player()) continue;
        NodeList* const ideas = o->propose(this);
        for (int32_t i = 0; i < crews->size(); ++i) {
            Crew* const c = (*crews)[i];
            const bool mine = c->objective.get() == o;
            if (!mine && o->assignment && o->assignment->count > 0) continue;
            if (c->team != o->player() || (c->fixed & 1 && !mine)) continue;
            if (c->proposition && c->proposition->ply >= ply) continue;
            for (Proposition* idea = first_of<Proposition>(ideas); idea; idea = next_of(idea)) {
                set(idea->objective, o);
                Proposition* move;
                if (Proposition* const now = c->proposition.get(); now && now->known_key() == idea->known_key()) {
                    constexpr float kForGoingOn = 0.1f;
                    move = now->copy();
                    move->set_priority(idea->priority + kForGoingOn);
                } else move = idea->copy();
                Situation* const next = move->play(this, c);
                if (!next) {
                    base::destroy_object(move);
                    continue;
                }
                set(next->moved->objective, o);
                next->compute_scores(objectives);
                if (!found || score(next) > score(found)) found = next;
            }
        }
        base::destroy_object(ideas);
    }
    if (!found) {
        found = allocate<Situation>();
        found->construct_child(this);
        append(found);
        found->compute_scores(objectives);
        found->next_ply();
    }
    pass_up(found);
    return found;
}
void Situation::pass_up(const Situation* child) {
    for (Situation* s = this; s; child = s, s = s->parent()) {
        if (s->best_scores.value == s->scores.value) {
            set(s->best_scores, allocate<float>(4 * sizeof(float)));
            copy(s->best_scores, s->scores, opponents::kPlayers);
        }
        float most = kNever;
        Situation* found = nullptr;
        for (Situation* c = first_of<Situation>(s); c; c = next_of(c)) {
            const float score = c->best_scores.get()[s->player()];
            if (!(score >= most)) continue;
            most = score;
            found = c;
        }
        if (!found) return;
        set(s->best, found);
        if (found != child) return;
        copy(s->best_scores, found->best_scores, opponents::kPlayers);
    }
}
Situation* Situation::first_of_player(int32_t player) {
    if (!best) return this;
    Situation* s = this;
    for (Situation* next = best.get(); next; s = next, next = next->best.get()) if (next->player() != player) return next;
    return s;
}
Situation* Situation::likeliest(int32_t player) {
    if (!count) return this;
    // A fault of the original: it does not keep the largest likelihood that it has seen, so this is the last one, not the likeliest.
    Situation* found = nullptr;
    for (Situation* s = first_of<Situation>(this); s; s = next_of(s)) {
        Situation* const end = s->player() == this->player() ? s->likeliest(player) : s;
        if (master_mind()->likelihood(player, end) > kNever) found = end;
    }
    return found;
}

// ---- crews ----------------------------------------------------------------------------------------------
void Situation::own_crews(bool with_content) {
    const Situation* const from = parent();
    if (from ? crews.value != from->crews.value : bool(crews)) return;
    set(crews, create_objects<Crew>(false));
    flags &= ~kCrews;
    if (!from || !with_content) return;
    const Objects<Crew>* const theirs = from->crews.get();
    list_of(crews.get()).reserve(theirs->size(), 4);
    for (int32_t i = 0; i < theirs->size(); ++i) list_of(crews.get()).put(i, (*theirs)[i]);
}
void Situation::crews_changed(bool own) { changed |= own ? kOwnCrewsChanged : kOtherCrewsChanged; }
void Situation::replace_crew(Crew* before, Crew* after) {
    own_crews(true);
    for (int32_t i = 0; i < crews->size(); ++i) if ((*crews)[i] == before) list_of(crews.get()).put(i, after);
    if (before == moved.get()) {
        moved->take_proposition(nullptr);
        moved = {};
    }
    const int32_t team = before->team;
    if (before->situation.get() == this) {
        // The copy of a crew borrows its path. The original destroys the path here with its owner, and the next round reads freed memory.
        if (before->owned & Crew::kPath && after->path.value == before->path.value) {
            before->owned &= ~Crew::kPath;
            after->owned |= Crew::kPath;
        }
        base::destroy_object(before);
    }
    if (!moved) changed |= kOwnCrewsChanged;
    crews_changed(moved && team == moved->team);
    set(after->situation, this);
}
void Situation::replace_moved_crew(Crew* before, Crew* after) {
    const NodeList* const objectives = master_mind()->objectives.get();
    set(moved, after);
    const Objective* const was = before->objective.get();
    replace_crew(before, after);
    if (is_borrowed(objective_scores, &Situation::objective_scores)) copy_objective_scores(objectives);
    for (const Objective* const o : {was, static_cast<const Objective*>(after->objective.get())})
        if (const int32_t i = objectives->index_of(o); i >= 0) objective_scores.get()[i] = kNever;
}
void Situation::add_crew(Crew* c) {
    own_crews(true);
    list_of(crews.get()).append(c);
    if (!moved) changed |= kOwnCrewsChanged;
    crews_changed(moved && c->situation.value == moved->situation.value);
    flags |= 1u << ((31 - c->team) & 31);
    set(c->situation, this);
}
void Situation::remove_crew(Crew* gone) {
    flags &= ~kPlayers;
    if (const Situation* const from = parent()) {
        const bool borrowed = crews.value == from->crews.value;
        if (borrowed) {
            const Objects<Crew>* const theirs = from->crews.get();
            own_crews(false);
            changed |= kOwnCrewsChanged;
            for (int32_t i = 0; i < theirs->size(); ++i) {
                Crew* const c = (*theirs)[i];
                if (c == gone) continue;
                list_of(crews.get()).append(c);
                flags |= 1u << ((31 - c->team) & 31);
            }
        } else for (int32_t i = 0; i < crews->size(); ++i) {
            Crew* const c = (*crews)[i];
            if (c == gone) while ((*crews)[i] == gone) list_of(crews.get()).erase(i);
            else flags |= 1u << ((31 - c->team) & 31);
        }
    }
    if (!moved) changed |= kOwnCrewsChanged;
    crews_changed(moved && gone->situation.value == moved->situation.value);
    if (!(flags & 1u << (31 - player()))) next_ply();
}

// ---- values of the situation ----------------------------------------------------------------------------
template <class T> bool Situation::is_borrowed(const Ptr<T>& mine, Ptr<T> Situation::* place) const { return !mine || (parent() && (parent()->*place).value == mine.value); }
void Situation::set_money(const int32_t* values) {
    constexpr uint32_t kBytes = opponents::kPlayers * sizeof(int32_t);
    if (is_borrowed(money, &Situation::money)) {
        set(money, allocate<int32_t>(kBytes));
        flags &= ~kMoney;
    }
    std::memcpy(money.get(), values, kBytes);
}
void Situation::compute_strength() {
    const int32_t size = sector_count() * opponents::kPlayers;
    if (is_borrowed(strength, &Situation::strength)) {
        set(strength, allocate<float>(uint32_t(size) * 4));
        flags &= ~kStrength;
        changed |= kStrengthChanged;
    }
    std::memset(strength.get(), 0, size_t(size) * 4);
    if (!crews) return;
    for (int32_t i = 0; i < crews->size(); ++i) {
        const Crew* const c = (*crews)[i];
        const auto add = [&](int16_t sector, float share) {
            if (sector <= 0) return;              // a fault of the original: sector 0 does not count
            float& v = strength.get()[c->team + sector * 4];
            v = float(v + double(c->strength()) * share);
        };
        add(c->sector, 0.7f);
        add(c->destination, 0.3f);
    }
}
void Situation::compute_vehicles() {
    if (is_borrowed(vehicle_count, &Situation::vehicle_count)) {
        set(vehicle_count, allocate<uint8_t>(uint32_t(sector_count())));
        flags &= ~kVehicles;
        changed |= kVehiclesChanged;
    }
    std::memset(vehicle_count.get(), 0, size_t(sector_count()));
    const MasterMind* const m = master_mind();
    for (int32_t i = 0; i < m->things->count; ++i)
        if (const KnownVehicle* const v = m->vehicle(i); v && v->parked_in) ++vehicle_count.get()[v->parked_in->number()];
}
void Situation::compute_trouble() {
    if (is_borrowed(trouble, &Situation::trouble)) {
        set(trouble, allocate<float>(uint32_t(sector_count()) * 4));
        flags &= ~kTrouble;
        changed |= kTroubleChanged;
    }
    for (int32_t i = 0; const KnownSector* const s = master_mind()->sector(i); ++i) trouble.get()[i] = s->trouble;
}
void Situation::copy_objective_scores(const NodeList* objectives) {
    set(objective_scores, allocate<float>(uint32_t(objectives->count) * 4));
    copy(objective_scores, parent()->objective_scores, objectives->count);
    flags &= ~kObjectiveScores;
}
// Only objectives with something new are asked again.
void Situation::compute_scores(NodeList* objectives) {
    if (is_borrowed(scores, &Situation::scores)) {
        set(scores, allocate<float>(4 * sizeof(float)));
        flags &= ~kScores;
    }
    best_scores = scores;
    if (!objective_scores) {
        set(objective_scores, allocate<float>(uint32_t(objectives->count) * 4));
        std::memset(objective_scores.get(), 0, size_t(objectives->count) * 4);
        flags &= ~kObjectiveScores;
    }
    std::memset(scores.get(), 0, 4 * sizeof(float));
    int32_t i = 0;
    for (Objective* o = first_of<Objective>(objectives); o; o = next_of(o), ++i) {
        if (!(o->priority >= 0)) continue;
        if (!(objective_scores.get()[i] > kNever) || uint32_t(o->depends_on) & changed) {
            if (is_borrowed(objective_scores, &Situation::objective_scores)) copy_objective_scores(objectives);
            const float priority = o->priority;
            const float value = o->value(this);
            objective_scores.get()[i] = float((o->effort(this) + value) * priority);
        }
        float& sum = scores.get()[o->player()];
        sum = objective_scores.get()[i] + sum;
    }
}
} // namespace hgn::opponents
