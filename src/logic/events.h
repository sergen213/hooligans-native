#pragma once
// Things that happen some steps later. The events belong to src/triggers, which has the plan of the mission.
#include "logic/model.h"

namespace hgn::logic::event {
void enter(Logic*, int32_t unit, int32_t container, uint32_t steps);    // tells the listeners
void pick_lock(Logic*, int32_t unit, int32_t building, uint32_t steps);
void gore(Logic*, int32_t x, int32_t y, float size, int32_t kind, uint32_t steps);
void use_weapon(Logic*, Weapon*, int32_t unit, int32_t x, int32_t y, uint32_t steps);
void impact(Logic*, Weapon*, int32_t unit, int32_t x, int32_t y, uint32_t steps);
void hurt(Logic*, int32_t thing, float health, float consciousness, int32_t from_x, int32_t from_y, int32_t attacker, uint32_t steps);
void set_height(Logic*, int32_t thing, int32_t height, uint32_t steps);
} // namespace hgn::logic::event
