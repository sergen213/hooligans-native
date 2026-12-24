#include "triggers/conditions.h"
#include <cstdio>

namespace hgn::triggers {
namespace {
bool is_hard_core(Thing* t) { return logic::cast(t, logic::Class::HardCore); }
} // namespace

// ---- several things or sectors ----
void ConditionWithNumbers::construct_numbers(addr table) {
    begin(this, table);
    logic::initialize(numbers);
}
void ConditionWithNumbers::on_delete() {
    numbers.clear();
    end_base(this);
}
bool ConditionWithNumbers::read_sectors(Stream* s) {
    if (find_name(s, "secs:")) return read(s, numbers);
    numbers.set_count(1);
    return s->read_integer(&numbers[0]);
}
bool ConditionWithNumbers::write_sectors(Stream* s) const {
    write_name(s, "secs:");
    return write(s, numbers);
}

void InBuildingCondition::construct() {
    begin(this, kTable);
    logic::initialize(units);
    building = 0;
}
void InBuildingCondition::on_delete() {
    units.clear();
    end_base(this);
}
bool InBuildingCondition::holds(Logic* l) {
    const ContainerThing* const b = find_container(l, building);
    if (!b) return false;
    for (int32_t i = 0; i < units.count; ++i) {
        Thing* const u = l->thing(units[i]);
        if (!u) units.erase(i--);                 // forgotten when he is dead and gone
        else if (u->container() != b) return false;
    }
    return true;
}
void InBuildingCondition::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  building", building);
    list.add("  unit ids", units, "   %d");
}

void InSectorCondition::construct() {
    begin(this, kTable);
    logic::initialize(units);
    sector = 0;
}
void InSectorCondition::on_delete() {
    units.clear();
    end_base(this);
}
bool InSectorCondition::holds(Logic* l) {
    for (int32_t i = 0; i < units.count; ++i) {
        const Thing* const u = l->thing(units[i]);
        if (!u || !is_alive(u)) units.erase(i--);
        else if (sector_at(l, u->info->x, u->info->y) != sector) return false;
    }
    return true;
}
void InSectorCondition::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  sector", sector);
    list.add("  unit ids", units, "   %d");
}

void TeamInSectorCondition::construct() {
    construct_numbers(kTable);
    team = 0;
    least = 1;
}
bool TeamInSectorCondition::holds(Logic* l) {
    const LocalNumbers inside;
    int32_t found = 0;
    for (int32_t s = 0; s < numbers.count; ++s) {
        if (!list_sector(l, numbers[s], *inside)) return false;
        for (int32_t i = 0; i < inside->count; ++i) {
            Thing* const t = l->thing((*inside)[i]);
            if (!t) inside->erase(i--);
            else if (t->owner() == team && ++found >= least) return true;
        }
    }
    return false;
}
void TeamInSectorCondition::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  team", team);
    list.add("  sector#", numbers, "   %d:");
}
int32_t TeamInSectorCondition::set_property(int32_t place, const char* text) {
    if (place == 0) team = to_number(text);
    else if (place == 1) {
        numbers.set_count(to_number(text));
        return -1;
    }
    place -= 2;
    if (place >= 0 && place < numbers.count) numbers[place] = to_number(text);
    return place - numbers.count;
}

void FightingCondition::construct() {
    construct_numbers(kTable);
    least = 1;
    perceive = 0;
    with_police = with_own = with_innocents = true;
}
bool FightingCondition::counts(Unit* attacker, Unit* victim) const {
    const int32_t owner = victim->owner();
    if (owner == kNobody) return with_innocents;
    if (owner == attacker->owner()) return with_own;
    return owner != kPolice || with_police;
}
bool FightingCondition::holds(Logic* l) {
    constexpr int32_t kStepX[8] = {0, 1, 1, 1, 0, -1, -1, -1}, kStepY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};
    const auto hits = [](int32_t action) { return action == 11 || action == 12 || action == 13 || action == 27; };
    const LocalNumbers inside;
    int32_t fights = 0;
    for (int32_t s = 0; s < numbers.count; ++s) {
        list_sector_or_none(l, numbers[s], *inside);
        for (int32_t i = 0; i < inside->count; ++i) {
            Thing* const t = l->thing((*inside)[i]);
            if (!t || t->owner() == kPolice || !hits(kind_of_action(t))) continue; // the original crashes when the thing is gone
            const int32_t direction = t->info->direction & 7;
            Unit* const victim = find_unit(l, number_at(l, t->info->x + kStepX[direction], t->info->y + kStepY[direction]));
            if (!victim) continue;
            fights += counts(static_cast<Unit*>(t), victim);
            if (fights >= least) return true;
        }
    }
    return false;
}
void FightingCondition::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  fightsize", least);
    list.add("  #sector", numbers, "   %d");
    list.add("  police", with_police);
    list.add("  FF=", with_own);
    list.add("  innocents", with_innocents);
}
int32_t FightingCondition::set_property(int32_t place, const char* text) {
    if (place == 0) least = to_number(text);
    else if (place == 1) {
        numbers.set_count(to_number(text));
        return -1;
    }
    place -= 2;
    // A fault of the original: the first two places also write in front of the numbers, in the heap. We leave that memory alone.
    if (place >= 0 && place < numbers.count) numbers[place] = to_number(text);
    place -= numbers.count;
    if (place == 0) with_police = to_bool(text);
    else if (place == 1) with_own = to_bool(text);
    else if (place == 2) with_innocents = to_bool(text);
    return place - 3;
}
bool FightingCondition::read_victims(Stream* s) {
    if (find_name(s, "xtra:")) for (bool* const b : {&with_police, &with_own, &with_innocents}) s->read_bool(b);
    return true;
}
bool FightingCondition::write_victims(Stream* s) const {
    write_name(s, "xtra:");
    for (const bool b : {with_police, with_own, with_innocents}) s->write_byte(b);
    return true;
}

void BuildingLootedCondition::construct() { construct_numbers(kTable); } // "least" keeps what was in the memory, as in the original
bool BuildingLootedCondition::holds(Logic* l) {
    for (int32_t i = 0; i < numbers.count; ++i)
        if (const ContainerThing* const b = find_building(l, numbers[i]); b && (kind_of_action(b) != 0 || money_in(b) == 0)) return true;
    return false;
}
void BuildingLootedCondition::list_properties(base::Array* names, base::Array* values) const {
    PropertyList(names, values).add("  #buildings", numbers, "   ID%d");
}
int32_t BuildingLootedCondition::set_property(int32_t place, const char* text) {
    if (place == 0) {
        numbers.set_count(to_number(text));
        return -1;
    }
    --place;
    if (place >= 0 && place < numbers.count) numbers[place] = to_number(text);
    return place - numbers.count;
}

void AliveCondition::construct() {
    construct_numbers(kTable);
    threshold = 0;
}
// forget: things that will never count again are taken off the list
template <class Forget, class Count> bool AliveCondition::more_than_threshold(const Logic* l, Forget forget, Count counts) {
    int32_t found = 0;
    for (int32_t i = 0; i < numbers.count; ++i) {
        const Thing* const t = l->thing(numbers[i]);
        if (forget(t)) numbers.erase(i--);
        else if (counts(t) && ++found > threshold) return true;
    }
    return false;
}
bool AliveCondition::holds(Logic* l) {
    return more_than_threshold(l, [](const Thing* t) { return !t || !is_alive(t); }, [](const Thing*) { return true; });
}
void AliveCondition::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  treshold", threshold);
    list.add("  #things", numbers, "   id[%d]");
}
int32_t AliveCondition::set_property(int32_t place, const char* text) {
    if (place == 0) threshold = to_number(text);
    if (place == 1) {
        numbers.set_count(to_number(text));
        return -1;
    }
    place -= 2;
    if (place >= 0 && place < numbers.count) numbers[place] = to_number(text);
    return place - numbers.count;
}
void DeadCondition::construct() {
    AliveCondition::construct();
    begin(this, kTable);
}
// Dead things that are removed do not count any more.
bool DeadCondition::holds(Logic* l) {
    return more_than_threshold(l, [](const Thing* t) { return !t; }, [](const Thing* t) { return !is_alive(t); });
}

// ---- one value ----
void PlayerParamCondition::construct() {
    begin(this, kTable);
    player = param = 0;
    comparison = Comparison::Greater;
    value = 0;
}
bool PlayerParamCondition::holds(Logic* l) {
    const Player* const p = l->player(player);
    return p && triggers::holds(p->param(param), comparison, value);
}
void PlayerParamCondition::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  PID", player);
    char text[64];
    std::snprintf(text, sizeof text, "%d-%s", param, name_of_param(param));
    list.add("  param", text);
    list.add("  operator", sign_of(comparison));
    list.add("  value", value);
}
int32_t PlayerParamCondition::set_property(int32_t place, const char* text) {
    switch (place) {
    case 0: player = to_number(text); break;
    case 1: param = to_number(text) % int32_t(Param::Count); break;
    case 2: comparison = to_comparison(text); break;
    case 3: value = to_number(text); break;
    }
    return place - 4;
}

void ThingCondition::construct_as(addr table) {
    begin(this, table);
    thing = 0;
    what = Health;
    comparison = Comparison::Equal;
    value = 0;
}
void ThingCondition::construct() { construct_as(kTable); }
bool ThingCondition::compare_unit(Unit* u) const {
    const logic::UnitInfo& i = u->unit();
    switch (what) {
    case Ammunition: return compare(i.ammo);
    case Anger: return compare(i.anger);
    case Beer: return compare(i.beer);
    case Consciousness: return compare(i.consciousness);
    case Dope: return compare(i.dope);
    case Fear: return compare(i.fear);
    case Flirt: return compare(i.flirt);
    case LeaderNumber: return compare(i.leader);
    case Loyalty: return compare(i.loyalty);
    case Stamina: return compare(i.stamina);
    case Weapon: return compare(i.weapon);
    case ContainerNumber: {
        const Thing* const c = u->container();
        return compare(c ? number_of(c) : 0);
    }
    default: return false;
    }
}
bool ThingCondition::holds(Logic* l) {
    Thing* const t = l->thing(thing);
    if (!t) return false;
    const logic::ThingInfo& info = *t->info;
    switch (what) {
    case Health: return compare(info.health);
    case ActionKind: return compare(kind_of_action(t));
    case Owner: return compare(t->owner());
    case Direction: return compare(int32_t(info.direction & 7));
    case X: return compare(info.x);
    case Y: return compare(info.y);
    case Z: return compare(info.z);
    case PeopleInside: {
        const ContainerThing* const c = find_container(l, thing);
        return c && compare(people_in(c));
    }
    case Money: {
        const ContainerThing* const b = find_building(l, thing);
        return b && compare(money_in(b));
    }
    case Bikers: case Bulches: case Ravers: case Hooligans: case Rats: {
        static constexpr UnitKind kKinds[] = {UnitKind::Biker, UnitKind::Bulch, UnitKind::Raver, UnitKind::Hooligan, UnitKind::Rat};
        ContainerThing* const pub = find_pub(l, thing);
        return pub && compare(offered_in_pub(pub, kKinds[what - Bikers]));
    }
    case CarDriver: {
        Car* const car = find_car(l, thing);
        return car && car->driver && compare(car->driver->number()); // the original crashes without a driver
    }
    default: {
        Unit* const u = what >= Ammunition && what <= ContainerNumber ? find_unit(l, thing) : nullptr;
        return u && compare_unit(u);
    }
    }
}
void ThingCondition::list_properties(base::Array* names, base::Array* values) const {
    static constexpr const char* kNames[] = {"health", "action", "owner", "ori", "x", "y", "z", "cont count", "money", "p bikers", "p bulchs", "p ravers", "p hoolies", "p rats", "ammo", "anger",
        "beer", "cons", "dope", "fear", "flirt", "leader", "loyalty", "stamina", "weapon", "container", "c driver"};
    PropertyList list(names, values);
    list.add("  thing", thing);
    char text[64];
    std::snprintf(text, sizeof text, "%d-%s", int32_t(what), uint32_t(what) < std::size(kNames) ? kNames[what] : "?"); // the original reads behind its table
    list.add("  param", text);
    list.add("  operator", sign_of(comparison));
    list.add("  value", value);
}
int32_t ThingCondition::set_property(int32_t place, const char* text) {
    switch (place) {
    case 0: thing = to_number(text); break;
    case 1: what = Value(to_number(text)); break;
    case 2: comparison = to_comparison(text); break;
    case 3: value = to_float(text); break;
    }
    return place - 4;
}

void WholeTeamInSectorCondition::construct() {
    construct_as(kTable);
    sector = 0;
    team = 1;
}
bool WholeTeamInSectorCondition::holds(Logic* l) {
    const LocalNumbers inside;
    const Player* const p = l->player(team);
    if (!p || !list_sector(l, sector, *inside)) return false;
    int32_t found = 0;
    for (int32_t i = 0; i < inside->count; ++i) {
        Thing* const t = l->thing((*inside)[i]);
        if (!t) inside->erase(i--);
        else if (t->owner() == team) found += is_hard_core(t);
    }
    return found == p->param(Param::HardCore);
}
void WholeTeamInSectorCondition::list_properties(base::Array* names, base::Array* values) const {
    PropertyList list(names, values);
    list.add("  team", team);
    list.add("  sector", sector);
}
int32_t WholeTeamInSectorCondition::set_property(int32_t place, const char* text) {
    if (place == 0) team = to_number(text);
    else if (place == 1) sector = to_number(text);
    return place - 2;
}

bool CupOwnerCondition::holds(Logic* l) {
    if (!l->cup) return false;
    thing = l->cup->owner();                      // the number of the man
    return thing && ThingCondition::holds(l);
}
bool LootCarrierCondition::holds(Logic* l) {
    for (int32_t i = 0; !thing && i < l->thing_count; ++i)
        if (const Unit* const u = find_unit(l, i); u && has(u, status::kHasLoot)) thing = i;
    if (!thing) return false;
    const Unit* const u = find_unit(l, thing);
    if (u && has(u, status::kHasLoot)) return ThingCondition::holds(l);
    thing = 0;                                    // looks for a new one the next time
    return false;
}
} // namespace hgn::triggers
