#pragma once
// Cars, buses, trains and who drives them. The functions of the thing inside of a car take the thing, see car_of().
#include "logic/parts.h"

namespace hgn::logic {
inline constexpr uint32_t kDriving = 1u << 28;    // ThingInfo::status of a car: the doors are closed
inline Car* car_of(ContainerThing* t) { return reinterpret_cast<Car*>(reinterpret_cast<uint8_t*>(t) - offsetof(Car, thing)); }

void take(DriverPart*, Vehicle*);                 // instead of the present one
void set_driver(Car*, DriverPart*);
void cover_ground(Car*, CarKind);                 // none for trains and trams
void set_kind(Car*, CarKind);                     // and what ground it covers. Trucks count as team buses afterwards
int32_t drive(Car*, int32_t move);                // returns how long that takes
int32_t drive(Train*, int32_t move);
bool step(ContainerThing* car);
bool step_train(ContainerThing* train);
void begin_car_move(ContainerThing* car, Move*);
void make_vehicle_record(ContainerThing* car, int32_t move);
void after_loading_car(ContainerThing* car);
bool load_car(ContainerThing* car, base::XIIIStream*);
bool load_police_bus(ContainerThing* car, base::XIIIStream*);
bool load_train(ContainerThing* car, base::XIIIStream*);
bool may_leave_car(ContainerThing* car, Unit*);
bool car_admits(ContainerThing* car, Thing*);
bool police_bus_admits(ContainerThing* car, Thing*);
void enter_car(ContainerThing* car, Unit*);
void enter_police_bus(ContainerThing* car, Unit*);
void leave_car(ContainerThing* car, Unit*);
bool push_car(Pushable*, Unit*);

void depart(Train*);

void step(BusDriver*);
void set_mode(BusDriver*, int32_t mode);          // which way it takes over the map
void take(BusDriver*, Vehicle*);
bool way_is_free(BusDriver*, int32_t move);
void after_loading_driver(Thing* bus_driver);
void step(TrainConductor*);
void step(InnocentDriver*);
} // namespace hgn::logic
