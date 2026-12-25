#pragma once
// Things that are neither people nor houses nor cars, and what spreads over the map: fire, tear gas, traffic.
#include "logic/parts.h"

namespace hgn::logic {
// ---- the cup --------------------------------------------------------------------------------------------
Cup* construct_cup(Cup*, int32_t x, int32_t y);
void give_cup(Cup*, int32_t unit);                // number of the unit; takes it from the one who holds it
bool step(Cup*);                                  // somebody picks it up, holds it or loses it

// ---- objects --------------------------------------------------------------------------------------------
void cover_ground(FlowerBed*);
bool step(FlowerBed*);                            // whoever walks over it destroys it
bool trample(FlowerBed*, float);
void make_info(Baricade*, int32_t move);
bool step(Baricade*);
bool save_border(Baricade*, base::XIIIStream*);
bool load_border(Baricade*, base::XIIIStream*);
void connect(Baricade*, int32_t border);          // the border that it blocks
void connect(Fence*, int32_t border);
void open_or_close(Baricade*, Unit*);             // it falls away from the unit
void die(Fence*);                                 // opens the border

// Something that people and trams push away.
bool step(Pushable*);
bool push(Pushable*, Unit*);                      // false: it is moving already, or cannot
bool push(Pushable*, Car* tram);
bool save(Pushable*, base::XIIIStream*);
bool load(Pushable*, base::XIIIStream*);
void make_info(PushableThing*, int32_t move);
bool step(PushableThing*);

// ---- what spreads; step: false when it is over ----------------------------------------------------------
bool step(Fire*, Logic*);
void mark_fire(Fire*, Map*, bool on);
void set_radius(Fire*, int32_t cells);
void set_radius(TearGas*, int32_t cells);
bool step(TearGas*, Logic*);
void mark_gas(TearGas*, Map*, bool on);
void place(TearGas*, int32_t x, int32_t y);
void set_gas(KnowledgeMap*, int32_t x, int32_t y, bool on);
void set_fire(KnowledgeMap*, int32_t x, int32_t y, bool on);

bool step(Traffic*, Logic*);
void add_lane(Traffic*, int32_t x, int32_t y, int32_t direction, int32_t end_x, int32_t end_y, int32_t length);
void send_car(Traffic*, Lane*, Logic*);
void stop_traffic(Traffic*, int32_t direction);
bool save_lanes(Traffic*, base::XIIIStream*);
bool load_lanes(Traffic*, base::XIIIStream*);
bool save_waiting(Traffic*, base::XIIIStream*);
bool load_waiting(Traffic*, base::XIIIStream*);
} // namespace hgn::logic
