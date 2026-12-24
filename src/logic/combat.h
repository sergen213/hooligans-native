#pragma once
// Weapons at work, collisions, and what people do at doors.
#include "logic/map.h"
#include "logic/world.h"

namespace hgn::logic {
// A shot goes through three steps: the unit begins, the weapon goes off, something arrives at the target.
bool use_weapon(Logic*, Unit*, Weapon*, int32_t x, int32_t y); // false: too far away or no ammunition
void weapon_goes_off(Logic*, Weapon*, int32_t unit, int32_t x, int32_t y);
void weapon_arrives(Logic*, Weapon*, int32_t unit, int32_t x, int32_t y);
void damage(Logic*, int32_t thing, float health, float consciousness, int32_t from_x, int32_t from_y, int32_t attacker);

bool hear_flirt(Logic*, Unit* chick);
bool hear_chant(Logic*, Unit* leader);

bool can_move(Logic*, Thing*, int32_t x, int32_t y, uint8_t direction); // and does it, for things that are not inside of others
bool collide(Logic*, Thing* moving, int32_t other, int32_t x, int32_t y); // true: the thing may go on

bool leave_container(Logic*, Unit*, int32_t x, int32_t y);
bool kick_door(Logic*, Unit*, Building*);
bool enter_door(Logic*, Unit*, int32_t x, int32_t y);
bool burgle_door(Logic*, Unit*, int32_t x, int32_t y);
void open_door(Logic*, int32_t building, int32_t burglar); // when the lock is open
} // namespace hgn::logic
