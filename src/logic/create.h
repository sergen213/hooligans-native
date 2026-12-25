#pragma once
// New objects of the simulation. The memory comes from the heap of the game and is not cleared: a constructor sets what the original sets.
#include "base/objects.h"
#include "logic/units.h"
#include "logic/ways.h"

namespace hgn::logic {
template <class T> T* construct_thing(T*);        // for every class of things, and for the other parts of the simulation
template <class T> T* make() { return construct_thing(allocate<T>()); }

Lane* construct_lane(Lane*, int32_t x, int32_t y, int32_t direction, int32_t end_x, int32_t end_y, int32_t length);
VehicleInfo* make_vehicle_info();
template <class T> Ptr<Objects<T>> make_objects(bool owns) { // owns: destroys what it loses
    return {guest::to_guest(base::construct_objects(base::kLogic, allocate<base::XIIIObjects>(), owns))};
}
} // namespace hgn::logic
