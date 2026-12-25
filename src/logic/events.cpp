#include "logic/events.h"
#include "triggers/plan.h"
#include <bit>

namespace hgn::logic::event {
using triggers::create;
using triggers::insert;

void enter(Logic* l, int32_t unit, int32_t container, uint32_t steps) { insert(l, create<triggers::EnterEvent>(unit, container), steps); }
void pick_lock(Logic* l, int32_t unit, int32_t building, uint32_t steps) { insert(l, create<triggers::PickLockEvent>(unit, building), steps); }
void set_height(Logic* l, int32_t thing, int32_t height, uint32_t steps) { insert(l, create<triggers::SetHeightEvent>(thing, height), steps); }
void gore(Logic* l, int32_t x, int32_t y, float size, int32_t kind, uint32_t steps) { insert(l, create<triggers::GoreEvent>(x, y, std::bit_cast<int32_t>(size), kind), steps); }
void use_weapon(Logic* l, Weapon* w, int32_t unit, int32_t x, int32_t y, uint32_t steps) { insert(l, create<triggers::WeaponUseEvent>(w, unit, x, y), steps); }
void impact(Logic* l, Weapon* w, int32_t unit, int32_t x, int32_t y, uint32_t steps) { insert(l, create<triggers::ImpactEvent>(w, unit, x, y, int32_t(l->time)), steps); }
void hurt(Logic* l, int32_t thing, float health, float consciousness, int32_t from_x, int32_t from_y, int32_t attacker, uint32_t steps) {
    insert(l, create<triggers::HurtEvent>(thing, health, consciousness, from_x, from_y, attacker), steps);
}
} // namespace hgn::logic::event
