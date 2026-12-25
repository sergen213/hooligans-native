#pragma once
// New units and things in the world.
#include "logic/units.h"
#include "logic/world.h"

namespace hgn::logic {
// The result is nullptr when the world is full. Picture: a UnitKind or, from 13 on, one of the bystanders.
Unit* spawn_unit(Logic*, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, int32_t owner, int32_t group); // group: place of the leader, 0 = none
Unit* spawn_unit_inside(Logic*, int32_t picture, int32_t owner, ContainerThing*);
Unit* spawn_leader(Logic*, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, int32_t owner, const char* name);
Unit* spawn_leader_inside(Logic*, const char* name, int32_t owner, ContainerThing*);

int32_t picture_number(Logic*, const char* name); // of a new picture when there is none with that name
// The name of the picture says what it is, for example "Pub..." or "Vehicle023-Tram".
Thing* create_building(Logic*, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, const char* name);
Thing* create_store(Logic*, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, const char* name);
Thing* create_car(Logic*, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, const char* name); // buses and trains come with a driver
Thing* create_object(Logic*, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t picture, const char* name);
Thing* create_cup(Logic*, int32_t x, int32_t y, const char* name);
ThingInfo* create(Logic*, const char* name, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner);  // of any kind
ThingInfo* new_record(int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner, const char* name);
} // namespace hgn::logic
