#pragma once
// Records of things: the part of a thing that is saved and that the display reads.
#include "logic/model.h"

namespace hgn::logic {
ThingInfo* construct(ThingInfo*, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner);
UnitInfo* construct(UnitInfo*, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner);
ContainerInfo* construct(ContainerInfo*, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner);
ContainerInfo* construct(ContainerInfo*);
BuildingInfo* construct(BuildingInfo*);
PubInfo* construct(PubInfo*);
GroundMap* construct(GroundMap*);
// For records that are read from a file.
ThingInfo* make_thing_info();
UnitInfo* make_unit_info();
LeaderInfo* make_leader_info();
ContainerInfo* make_container_info();
ShackInfo* make_shack_info();
GroundMap* make_ground_map();
void set_store_defaults(ShackInfo*);

void release_parts(ThingInfo*);                   // what the object holds, before it goes away
void release_parts(LeaderInfo*);
void release_parts(PubInfo*);
void absolute_exit(const ContainerInfo*, int32_t* x, int32_t* y);
void remove_content(ContainerInfo*, int32_t number);
bool take_waiting(PubInfo*, int32_t kind);        // one man leaves with the player; false when there is none
void add_waiting(PubInfo*, int32_t kind);
uint8_t count_waiting(const PubInfo*, int32_t kind);
} // namespace hgn::logic
