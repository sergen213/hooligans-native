#pragma once
// Weapons and prices.
#include "logic/model.h"

namespace hgn::logic {
Weapon* construct(Weapon*, float health, float consciousness, int32_t execution, int32_t impact, float splash, int32_t range, bool uses_ammo, int32_t price, int32_t projectile, int32_t splash_kind);
Weapon* make_weapon(float health, float consciousness, int32_t execution, int32_t impact, float splash, int32_t range, bool uses_ammo, int32_t price, int32_t projectile, int32_t splash_kind);
Weapon* make_default_weapon();
WeaponTable* construct(WeaponTable*);
void end(WeaponTable*);                           // gives back the weapons, not the table
PriceList* construct(PriceList*);
void fill(PriceList*, const char* unused);     // the original passes the name of a file that it never reads
PriceList* end(PriceList*, uint8_t flags);        // flags: 1 = give back the object as well

// Exported for the interface. kind: UnitKind, anything else counts as None.
int32_t unit_cost(int32_t kind);
double unit_armour(int32_t kind);
double weapon_health_damage(int32_t kind, int32_t grade);
double weapon_consciousness_damage(int32_t kind, int32_t grade);
int32_t weapon_cost(int32_t kind, int32_t owned, int32_t wanted); // all grades above owned up to wanted
int32_t beer_price();
int32_t dope_cost(int32_t doses);
int32_t full_ammo_cost();
int32_t ammo_cost(int32_t thing);                 // to fill up a leader's pistol or a hooligan's bombs
} // namespace hgn::logic
