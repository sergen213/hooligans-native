// Weapons and prices (HLWeapon and HLConfig).
#include "logic/weapons.h"
#include "logic/classes.h"
#include <iterator>

namespace hgn::logic {
namespace {
struct Values {
    uint8_t place;                                // in WeaponTable, counted in pointers
    float health, consciousness;
    int32_t execution, impact;
    float splash;
    int32_t range;
    bool uses_ammo;
    int32_t price, projectile, splash_kind;
    const char* name;                             // also written into saved games
    uint8_t same_as = 0;                          // no weapon of its own
};
constexpr uint8_t place_of(size_t offset) { return uint8_t(offset / 4); }
#define SPECIAL(member) place_of(offsetof(WeaponTable, member))
constexpr uint8_t hit(UnitKind kind, int32_t grade) { return uint8_t(place_of(offsetof(WeaponTable, hit)) + int32_t(kind) * WeaponTable::kGrades + grade); }
constexpr Values blow(uint8_t place, float health, float consciousness, const char* name, int32_t price = 0) {
    return {place, health, consciousness, 2, 0, 0, 1, false, price, 0, 0, name};
}
constexpr Values pistol(int32_t grade, float health, int32_t price, const char* name) {
    return {hit(UnitKind::Leader, grade), health, 0, 0, 0, 0, 15, true, price, Weapon::kGun, 0, name};
}
constexpr Values same(UnitKind kind, int32_t grade, uint8_t other, const char* rename = nullptr) {
    return {hit(kind, grade), 0, 0, 0, 0, 0, 0, false, 0, 0, 0, rename, other};
}
constexpr Values kick(UnitKind kind, const char* name) { return blow(uint8_t(kind), 0.1f, 0.2f, name); }

using enum UnitKind;
constexpr Values kSpecial[] = {
    {SPECIAL(bomb), 5, 5, 3, 200, 20, 0, true, 5000, 7, 6, "the BOMB!!!"},
    {SPECIAL(firework), 0.6f, 1.5f, 8, 8, 3, 15, true, 250, 5, 3, "FireWork"},
    {SPECIAL(molotov), 1, 1, 8, 8, 4, 15, true, 750, 2, 4, "Molotov"},
    {SPECIAL(grenade), 1.5f, 2, 8, 8, 3, 15, true, 1500, 4, 5, "Grenade"},
    {SPECIAL(brick), 0.18f, 0.4f, 7, 8, 0, 15, false, 0, 1, 0, "Brick"},
    {SPECIAL(gun), 1.3f, 0, 0, 0, 0, 15, true, 850, Weapon::kGun, 0, "Gun"},
    {SPECIAL(safecracker), 0, 0, 18, 60, 0, 0, true, 10000, 0, 8, "SafeCracker"},
    {SPECIAL(tear_gas), 0, 0, 7, 8, 5, 15, false, 0, 8, 1, nullptr},
    {SPECIAL(explosion), 1.5f, 0.5f, 0, 0, 7, 1, false, 0, 0, 9, nullptr},
};
constexpr Values kKicks[] = {
    kick(None, "KickDef"), kick(Rat, "KickRatje"), kick(Raver, "KickRaver"), kick(Supporter, "KickSupp"), kick(Suit, "KickSuit"), kick(Police, "KickPol"), kick(RiotSquad, "KickRiot"),
    kick(Biker, "KickBiker"), kick(Skin, "KickSkin"), kick(Bulch, "KickBulch"), kick(UnitKind::Leader, "KickLeader"), kick(Chick, "KickChick"), kick(Hooligan, "KickHool"),
};
constexpr Values kBareHands[] = {
    blow(hit(None, 0), 0, 0.01f, "HitDef"),
    blow(hit(Rat, 0), 0.025f, 0.01f, "HitRat"),
    blow(hit(Raver, 0), 0.05f, 0.1f, "HitRaver"),
    blow(hit(Supporter, 0), 0.03f, 0.01f, "HitSupp"),
    blow(hit(Suit, 0), 0.025f, 0.01f, "HitSuit"),
    blow(hit(Police, 0), 0.05f, 0.3f, "HitPolice"),
    blow(hit(RiotSquad, 0), 0.05f, 0.33f, "HitRiot"),
    blow(hit(Biker, 0), 0.07f, 0.17f, "HitBiker"),
    blow(hit(Skin, 0), 0.07f, 0.2f, "HitSkin"),
    blow(hit(Bulch, 0), 0.1f, 0.3f, "HitBulch"),
    blow(hit(UnitKind::Leader, 0), 0.08f, 0.2f, "HitLeader"),
    blow(hit(Chick, 0), 0.02f, 0.01f, "HitChick"),
    blow(hit(Hooligan, 0), 0.06f, 0.13f, "HitHool"),
};
constexpr Values kGrade1[] = {
    blow(hit(None, 1), 0, 0.01f, "Def1"),
    blow(hit(Rat, 1), 0.1f, 0.1f, "Rat1", 25),
    blow(hit(Raver, 1), 0.1f, 0.1f, "Raver1", 25),
    blow(hit(Supporter, 1), 0.1f, 0.1f, "Supp1"),
    blow(hit(Suit, 1), 0.025f, 0.01f, "Suit1"),
    blow(hit(Police, 1), 0.05f, 0.3f, "Police1"),
    same(RiotSquad, 1, SPECIAL(tear_gas), "Riot1"),
    blow(hit(Biker, 1), 0.15f, 0.3f, "Biker1", 50),
    blow(hit(Skin, 1), 0.1f, 0.3f, "Skin1"),
    blow(hit(Bulch, 1), 0.2f, 0.4f, "Bulch1", 50),
    pistol(1, 1, 700, "Leader1"),
    same(Hooligan, 1, SPECIAL(firework)),
    blow(hit(Chick, 1), 0.02f, 0.01f, "Chick1"),
};
constexpr Values kGrade2[] = {
    blow(hit(None, 2), 0, 0.01f, "Def2", 20),
    blow(hit(Rat, 2), 0.15f, 0.35f, "Rat2", 50),
    blow(hit(Raver, 2), 0.15f, 0.35f, "Raver2", 50),
    blow(hit(Supporter, 2), 0.15f, 0.35f, "Supp2"),
    blow(hit(Suit, 2), 0.025f, 0.01f, "Suit2"),
    blow(hit(Police, 2), 0.05f, 0.3f, "Police2"),
    blow(hit(RiotSquad, 2), 0.05f, 0.33f, "Riot2"),
    blow(hit(Biker, 2), 0.25f, 0.45f, "Biker2", 100),
    blow(hit(Skin, 2), 0.2f, 0.4f, "Skin2"),
    blow(hit(Bulch, 2), 0.3f, 0.5f, "Bulch", 100),
    pistol(2, 1.7f, 1000, "Leader2"),
    blow(hit(Chick, 2), 0.02f, 0.01f, "Chick2"),
    same(Hooligan, 2, SPECIAL(molotov)),
};
constexpr Values kGrade3[] = {
    blow(hit(None, 3), 0, 0.01f, "Def3", 40),
    blow(hit(Rat, 3), 0.2f, 0.4f, "Rat3", 100),
    blow(hit(Raver, 3), 0.2f, 0.4f, "Raver3", 100),
    blow(hit(Supporter, 3), 0.2f, 0.4f, "Supp3"),
    blow(hit(Suit, 3), 0.025f, 0.01f, "Suit3"),
    blow(hit(Police, 3), 0.05f, 0.3f, "Police3"),
    blow(hit(RiotSquad, 3), 0.05f, 0.33f, "Riot3"),
    blow(hit(Biker, 3), 0.3f, 0.5f, "Biker3", 150),
    blow(hit(Skin, 3), 0.25f, 0.4f, "Suit3"),     // the original's name
    blow(hit(Bulch, 3), 0.42f, 0.7f, "Bulch3", 150),
    pistol(3, 4, 1500, "Leader3"),
    blow(hit(Chick, 3), 0.02f, 0.01f, "Chick3"),
    same(Hooligan, 3, SPECIAL(grenade)),
};

void make(WeaponTable& t, std::span<const Values> group) {
    Ptr<Weapon>* const places = t.kick;
    for (const Values& v : group) places[v.place] = v.same_as ? places[v.same_as] : Ptr<Weapon>{guest::to_guest(make_weapon(v.health, v.consciousness, v.execution, v.impact, v.splash, v.range, v.uses_ammo, v.price, v.projectile, v.splash_kind))};
    for (const Values& v : group)
        if (v.name) places[v.place]->rename(v.name);
}

// Numbers of weapons in records: 1 to 12 kicks, 14 to 61 grades 0 to 3 of the 12 kinds, then the special ones.
enum Number : int32_t { kFirstHit = 14, kEndOfHits = 62, kGun = 63, kBrick = 64, kBomb = 66, kTearGas = 67, kSafecracker = 69 };
constexpr int32_t kArmed = kUnitKinds - 1;
} // namespace

Weapon* construct(Weapon* w, float health, float consciousness, int32_t execution, int32_t impact, float splash, int32_t range, bool uses_ammo, int32_t price, int32_t projectile, int32_t splash_kind) {
    w->table = table(Table::Weapon);
    w->references = {};
    w->health_damage = health;
    w->consciousness_damage = consciousness;
    w->splash_range = splash;
    w->execution_time = execution;
    w->impact_time = impact;
    w->attack_range = range;
    w->price = price;
    w->uses_ammo = uses_ammo;
    w->splash_kind = splash_kind;
    w->projectile = projectile;
    w->name = {};
    return w;
}
Weapon* make_weapon(float health, float consciousness, int32_t execution, int32_t impact, float splash, int32_t range, bool uses_ammo, int32_t price, int32_t projectile, int32_t splash_kind) {
    return construct(allocate<Weapon>(), health, consciousness, execution, impact, splash, range, uses_ammo, price, projectile, splash_kind);
}
Weapon* make_default_weapon() { return make_weapon(0.2f, 0.3f, 0, 4, 0, 1, false, 0, 0, 0); }
void Weapon::rename(const char* text) { base::set_text(&name, text); }

WeaponTable* construct(WeaponTable* t) {
    for (const std::span<const Values> group : {std::span<const Values>(kSpecial), std::span<const Values>(kKicks), std::span<const Values>(kBareHands), std::span<const Values>(kGrade1), std::span<const Values>(kGrade2), std::span<const Values>(kGrade3)})
        make(*t, group);
    return t;
}
// The original forgets the firework, molotov, grenade, gun and tear gas; the first three and the last one go as grades of a kind.
void end(WeaponTable* t) {
    const auto give_back = [](Ptr<Weapon> w) { if (w) w->delete_this(); };
    for (const Ptr<Weapon> w : t->kick) give_back(w);
    for (const auto& kind : t->hit)
        for (const Ptr<Weapon> w : kind) give_back(w);
    for (const Ptr<Weapon> w : {t->safecracker, t->bomb, t->brick, t->explosion}) give_back(w);
}
Weapon* WeaponTable::find(int32_t number) const {
    if (number <= 0) return nullptr;
    if (number < kUnitKinds) return kick[number].get();
    if (number < kEndOfHits) return hit[(number - kFirstHit) % kArmed + 1][(number - kFirstHit) / kArmed].get();
    switch (number) {
    case kGun: return gun.get();
    case kBrick: return brick.get();
    case kBomb: return bomb.get();
    case kTearGas: return tear_gas.get();
    case kSafecracker: return safecracker.get();
    }
    return nullptr;
}
uint32_t WeaponTable::number_of(const Weapon* w) const {
    const addr wanted = guest::to_guest(w);
    if (wanted == safecracker.value) return kSafecracker;
    if (wanted == brick.value) return kBrick;
    if (wanted == bomb.value) return kBomb;
    for (int32_t i = 0; i < kUnitKinds; ++i)
        if (kick[i].value == wanted) return uint32_t(i);
    for (int32_t kind = 0; kind < kUnitKinds; ++kind)
        for (int32_t grade = 0; grade < kGrades; ++grade)
            if (hit[kind][grade].value == wanted) return uint32_t(kFirstHit - 1 + kind + grade * kArmed);
    if (wanted == gun.value) return kGun;
    return wanted == tear_gas.value ? uint32_t(kTearGas) : 0;
}

// ---- prices ---------------------------------------------------------------------------------------------
PriceList* construct(PriceList* p) {
    p->table = table(Table::PriceList);
    p->units = {};
    p->unit_count = 0;
    p->buildings = {};
    p->building_count = 0;
    p->beer = 500;
    return p;
}
void fill(PriceList* p, const char*) {
    static constexpr int32_t kPrices[kUnitKinds] = {100, 200, 250, 100, 5000, 100, 100, 350, 100, 500, 100, 500, 300};
    static constexpr float kArmours[kUnitKinds] = {0, 0, 0, 0, 0, 0.25f, 0.4f, 0.15f, 0, 0.3f, 0.15f, 0, 0};
    p->unit_count = kUnitKinds;
    p->units = {base::allocate(sizeof(PriceList::Unit) * kUnitKinds)};
    for (int32_t i = 0; i < kUnitKinds; ++i) p->units.get()[i] = {i, kArmours[i], 0, kPrices[i]};
}
PriceList* end(PriceList* p, uint8_t flags) {
    p->table = table(Table::PriceList);
    for (const addr block : {p->units.value, p->buildings.value})
        if (block) guest::free(block);
    if (flags & 1) guest::free(guest::to_guest(p));
    return p;
}
int32_t PriceList::unit_price(int32_t kind) const { return kind < unit_count ? units.get()[kind].price : 100; }
int32_t PriceList::building_value(int32_t kind) const {
    for (int32_t i = 0; i < building_count; ++i)
        if (buildings.get()[i].kind == kind) return buildings.get()[i].value;
    return 1;
}
double PriceList::building_factor(int32_t kind) const {
    for (int32_t i = 0; i < building_count; ++i)
        if (buildings.get()[i].kind == kind) return buildings.get()[i].factor;
    return 0.5;
}

// ---- what the interface asks ----------------------------------------------------------------------------
namespace {
int32_t known_kind(int32_t kind) { return kind >= 1 && kind < kUnitKinds ? kind : 0; }
bool is_grade(int32_t grade) { return grade >= 0 && grade < WeaponTable::kGrades; }
} // namespace
int32_t unit_cost(int32_t kind) { return world()->prices->unit_price(known_kind(kind)); }
double unit_armour(int32_t kind) { // not the values of PriceList, which nothing uses
    static constexpr float kArmours[kUnitKinds] = {0, 0, 0.05f, 0, 0, 0.3f, 0.35f, 0.15f, 0, 0.25f, 0.2f, 0, 0.1f};
    return kArmours[known_kind(kind)];
}
double weapon_health_damage(int32_t kind, int32_t grade) { return is_grade(grade) ? world()->weapons->hit[known_kind(kind)][grade]->health_damage : 0.0; }
double weapon_consciousness_damage(int32_t kind, int32_t grade) { return is_grade(grade) ? world()->weapons->hit[known_kind(kind)][grade]->consciousness_damage : 0.0; }
int32_t weapon_cost(int32_t kind, int32_t owned, int32_t wanted) {
    if (!is_grade(owned) || !is_grade(wanted)) return 0;
    if (kind < 1 || kind > kUnitKinds) kind = 0;  // the original lets 13 through and reads the special weapons then
    const Ptr<Weapon>* const grades = &world()->weapons->hit[0][0] + kind * WeaponTable::kGrades;
    int32_t sum = 0;
    for (int32_t grade = owned + 1; grade <= wanted; ++grade) sum += grades[grade]->price;
    return sum;
}
int32_t beer_price() { return world()->prices->beer; }
int32_t dope_cost(int32_t doses) { return doses * 100; }
int32_t full_ammo_cost() { return 666; }
int32_t ammo_cost(int32_t number) {
    Thing* const t = world()->thing(number);
    const UnitInfo* const u = t ? as<UnitInfo>(t->info.get()) : nullptr;
    if (!u) return 0;
    if (UnitKind(u->picture) == UnitKind::Leader) return (6 - u->ammo) * 15;
    if (UnitKind(u->picture) == UnitKind::Hooligan && u->weapon != 0) {
        const int32_t missing = 3 - u->ammo;
        const Ptr<Weapon>* const grades = world()->weapons->hit[int32_t(UnitKind::Hooligan)];
        if (missing > 0) return grades[u->weapon]->price / 3 * missing;
    }
    return 0;
}
} // namespace hgn::logic
