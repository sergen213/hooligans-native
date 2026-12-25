#include "opponents/crew.h"
#include "opponents/master_mind.h"
#include "opponents/objective.h"
#include "opponents/proposition.h"
#include "opponents/task.h"
#include "opponents/game.h"
#include <cstdio>
#include <string>

namespace hgn::opponents {
void CrewAssignment::construct() {
    base::construct_objects(base::kProgram, reinterpret_cast<base::XIIIObjects*>(this), false);
    opponents::begin(this, kTable);
    sector = destination = -1;
    estimate = {};
    task = {};
    objective = {};
}
int32_t CrewAssignment::team() const { return estimate ? estimate->team : 0; }
void CrewAssignment::add(KnownUnit* u) {
    list_of(this).append(u);
    set(u->crew, this);
}
void CrewAssignment::add_all(const CrewAssignment* other) {
    for (int32_t i = 0; KnownUnit* const u = other->man(i); ++i) add(u);
}
void CrewAssignment::remove(KnownUnit* u) {
    if (u->crew.get() == this) forget(u);
}
void CrewAssignment::forget(KnownUnit* u) {
    list_of(this).erase_all(u);
    u->crew = {};
}
namespace {
// Plans that lead to a place on the map; the others lead to a thing.
enum class Aim { None, Place, Thing, Here };
Aim aim_of(int32_t action) {
    switch (action) {
    case 5: case 22: case 27: case 50: case 54: return Aim::Place;
    case 7: case 8: case 9: case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 19: case 20: case 21: case 23: case 24: case 25: case 28: case 48: case 49: case 52: case 53:
    case 55: case 56: return Aim::Thing;
    case 18: case 26: return Aim::Here;
    default: return Aim::None;
    }
}
} // namespace
bool CrewAssignment::update() {
    Pointers<KnownUnit>& men = list_of(this);
    int32_t count = 0, sum_x = 0, sum_y = 0;      // of everybody who is there
    int32_t going = 0, to_x = 0, to_y = 0;        // of those who go to a place
    for (int32_t i = 0; i < men.count; ++i) {
        KnownUnit* const u = men[i];
        if (!u) continue;
        if (u->is_gone() || u->info->status & status::kArrested) {
            if (u->crew.get() != this) continue;  // the original looks at the same man for ever
            forget(u);
            --i;
            continue;
        }
        sum_x += u->x();
        sum_y += u->y();
        ++count;
        const logic::Plan* const plan = game::current_plan(u->number());
        if (!plan) continue;
        // A fault of the original: only a place counts for the average, but things and the own place are added as well.
        switch (aim_of(plan->action)) {
        case Aim::Place:
            to_x += plan->target;
            to_y += plan->detail;
            ++going;
            break;
        case Aim::Thing:
            if (KnownThing* const t = master_mind()->thing(plan->target)) {
                to_x += t->x();
                to_y += t->y();
            } else base::debug("HBCrewAssignment::Update found a plan of type {} with no Thing (ID={}) attached\n", plan->action, plan->target);
            break;
        case Aim::Here:
            to_x += sum_x;
            to_y += sum_y;
            break;
        case Aim::None: break;
        }
    }
    if (count > 0) {
        const int32_t x = sum_x / count, y = sum_y / count;
        const KnownSector* here = master_mind()->nearest_sector(x, y);
        if (!here) if (KnownUnit* const u = nearest_to(x, y)) here = u->sector();
        if (here) sector = here->number();
        if (!objective && (!task || task->leaves_stragglers())) forget_distant(50 - 35 / count);
    }
    const KnownSector* const there = going > 0 ? master_mind()->nearest_sector(to_x / going, to_y / going) : nullptr;
    destination = there ? there->number() : sector;
    return true;
}
KnownUnit* CrewAssignment::nearest_to(int32_t x, int32_t y) const {
    KnownUnit* nearest = nullptr;
    int32_t least = 0x7fffffff;
    for (int32_t i = 0; i < size(); ++i) {
        KnownUnit* const u = (*this)[i];
        if (u->is_gone()) continue;
        const int32_t dy = y - u->y(), distance = distance_squared(x - u->x(), dy);
        if (nearest && distance >= least) continue;
        nearest = u;
        least = distance;
    }
    return nearest;
}
void CrewAssignment::forget_distant(int32_t most) {
    for (int32_t i = 0; i < size(); ++i) {        // a fault of the original: the man behind one who goes is not looked at
        KnownUnit* const u = (*this)[i];
        if (u->sector()) {
            if (u->sector_number() == sector) continue;
            if (master_mind()->distance(u->sector_number(), sector) <= most) continue;
        }
        remove(u);
    }
}

void Crew::construct() {
    base::construct_xiii_object(base::kProgram, this);
    begin(this, kTable);
    id = ++variable<int32_t>(original::kCrewNumber);
    team = 0;
    sector = destination = final_destination = x = y = -1;
    proposition = {};
    objective = {};
    health = consciousness = stamina = damage = anger = fear = intoxication = dope = speed = support = loyalty = crime = 0;
    specials = owned = fixed = 0;
    path = {};
    situation = {};
    ++variable<int32_t>(original::kCrewsMade);
}
// The copy borrows the path, see Situation::replace_crew.
void Crew::construct_copy(const Crew* from) {
    base::construct_xiii_object(base::kProgram, this);
    begin(this, kTable);
    constexpr size_t kFirst = offsetof(Crew, team);
    std::memcpy(reinterpret_cast<char*>(this) + kFirst, reinterpret_cast<const char*>(from) + kFirst, sizeof(Crew) - kFirst);
    owned = 0;
    ++variable<int32_t>(original::kCrewsMade);
}
void Crew::on_free() {
    if (owned & kPath) base::destroy_object(path.get());
    if (owned & kProposition) base::destroy_object(proposition.get());
    path = {};
    proposition = {};
    ++variable<int32_t>(original::kCrewsEnded);
}
namespace {
float speed_of(int32_t kind) {
    static constexpr float kSpeeds[] = {0.125f, 0.11764706f, 0.11111111f, 0.125f, 0.10526316f, 0.09523810f, 0.11764706f, 0.11764706f, 0.125f, 0.11111111f, 0.11764706f, 0.09090909f, 0.11764706f, 0.125f};
    return kind >= 0 && kind < int32_t(std::size(kSpeeds)) ? kSpeeds[kind] : 0; // the original reads behind its table
}
double damage_of(const UnitInfo& u) {
    const int32_t kind = u.picture;
    const bool shoots = kind == 12 || kind == 10 || kind == 5 || kind == 6; // these only shoot while they have ammunition: counted with bare hands
    const int32_t weapon = shoots ? 0 : u.weapon;
    return double(game::weapon_health_damage(kind, weapon)) + game::weapon_consciousness_damage(kind, weapon);
}
} // namespace
void Crew::estimate(const CrewAssignment* men) {
    health = consciousness = stamina = anger = fear = intoxication = dope = speed = damage = support = loyalty = crime = 0;
    specials = 0;
    team = -1;
    float count = 0, others = 0;
    int32_t sum_x = 0, sum_y = 0;
    for (int32_t i = 0; KnownUnit* const man = men->man(i); ++i) {
        const UnitInfo& u = man->unit();
        if (u.picture >= 15) {
            speed += 0.1f;
            continue;
        }
        sum_x += man->x();
        sum_y += man->y();
        if (team == -1) team = u.owner;
        else if (team != u.owner) base::debug("Crew with members from different teams\n");
        health += u.health;
        consciousness += u.consciousness;
        stamina += u.stamina;
        anger += u.anger;
        fear += u.fear;
        intoxication += u.beer;
        dope += u.dope;
        specials |= 1 << (u.picture & 31);
        const Criminal* const c = master_mind()->criminal(u.number);
        if (c) crime += c->crime;
        if (!is_fighter(u.picture)) {
            others += 1;
            loyalty += u.loyalty;
        }
        speed += speed_of(u.picture);
        damage = float(damage_of(u) + damage);
        if (c) crime += c->crime;                 // counted twice in the original
        count += 1;
    }
    if (count != 0) {
        support = others / count;
        for (float* const average : {&stamina, &anger, &fear, &intoxication, &dope, &damage, &speed}) *average /= count;
        loyalty = others == 0 ? 1.0f : loyalty / others;
        x = int16_t(int32_t(sum_x / double(count)));
        y = int16_t(int32_t(sum_y / double(count)));
    }
    sector = men->sector;
    destination = final_destination = men->destination;
    objective = men->objective;
}
void Crew::take_path(Objects<KnownSector>* p) {
    if (owned & kPath) base::destroy_object(path.get());
    set(path, p);
    owned = p ? owned | kPath : owned & ~kPath;
}
void Crew::take_proposition(Proposition* p) {
    if (owned & kProposition) base::destroy_object(proposition.get());
    set(proposition, p);
    owned = p ? owned | kProposition : owned & ~kProposition;
}
bool Crew::can_reach(uint32_t to) const {
    if (to == uint32_t(int32_t(sector))) return true;
    const auto distance = double(float(master_mind()->distance(uint32_t(int32_t(sector)), to)));
    return distance < (double(consciousness) + health) * damage * 10.0;
}
void Crew::set_sector(int16_t to) {
    sector = to;
    const KnownSector* const s = master_mind()->sector(to);
    if (!s) return;                               // the original crashes
    x = int16_t(s->x);
    y = int16_t(s->y);
}
void Crew::describe(char* text) const {
    const port::Temporary<std::array<char, 272>> doing, aim;
    if (proposition) {
        proposition->describe(doing->data());
        const std::string what = doing->data();
        std::snprintf(doing->data(), doing->size(), "%s (%f)", what.c_str(), double(proposition->priority));
    } else std::strcpy(doing->data(), "idle");
    if (objective) objective->describe(aim->data());
    else std::strcpy(aim->data(), "free");
    std::sprintf(text, "ID %d P:%d S:%d->%d(%d) M:%f T=%s O=%s", id, team, sector, destination, final_destination, exact_strength(), doing->data(), aim->data());
}
} // namespace hgn::opponents
