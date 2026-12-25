#include "logic/events.h"
#include "logic/classes.h"

namespace hgn::logic::event {
namespace {
using Event = EventItem;
constexpr port::Original<void(Logic*, Event*, uint32_t)> insert{"logix", 0x10055200};
constexpr port::Original<Event*(void*, int32_t, int32_t)> construct_enter{"logix", 0x1004bc40}, construct_pick_lock{"logix", 0x1004bce0}, construct_height{"logix", 0x1004c0b0};
constexpr port::Original<Event*(void*, int32_t, int32_t, float, int32_t)> construct_gore{"logix", 0x1004bb90};
constexpr port::Original<Event*(void*, Weapon*, int32_t, int32_t, int32_t)> construct_use{"logix", 0x1004bd50};
constexpr port::Original<Event*(void*, Weapon*, int32_t, int32_t, int32_t, uint32_t)> construct_impact{"logix", 0x1004be20};
constexpr port::Original<Event*(void*, int32_t, float, float, int32_t, int32_t, int32_t)> construct_hurt{"logix", 0x1004bef0};
void* block(uint32_t bytes) { return allocate<uint8_t>(bytes); }
} // namespace

void enter(Logic* l, int32_t unit, int32_t container, uint32_t steps) { insert(l, construct_enter(block(0x18), unit, container), steps); }
void pick_lock(Logic* l, int32_t unit, int32_t building, uint32_t steps) { insert(l, construct_pick_lock(block(0x18), unit, building), steps); }
void set_height(Logic* l, int32_t thing, int32_t height, uint32_t steps) { insert(l, construct_height(block(0x18), thing, height), steps); }
void gore(Logic* l, int32_t x, int32_t y, float size, int32_t kind, uint32_t steps) { insert(l, construct_gore(block(0x20), x, y, size, kind), steps); }
void use_weapon(Logic* l, Weapon* w, int32_t unit, int32_t x, int32_t y, uint32_t steps) { insert(l, construct_use(block(0x20), w, unit, x, y), steps); }
void impact(Logic* l, Weapon* w, int32_t unit, int32_t x, int32_t y, uint32_t steps) { insert(l, construct_impact(block(0x24), w, unit, x, y, l->time), steps); }
void hurt(Logic* l, int32_t thing, float health, float consciousness, int32_t from_x, int32_t from_y, int32_t attacker, uint32_t steps) {
    insert(l, construct_hurt(block(0x28), thing, health, consciousness, from_x, from_y, attacker), steps);
}
} // namespace hgn::logic::event
