#pragma once
// Things (HLThing) and things with people inside (HLTContainerThing).
#include "logic/units.h"
#include <string_view>

namespace hgn::logic {
bool begins_with(std::string_view name, std::string_view text); // capital letters count as small ones: the levels write "manta", the program "Manta"
Move* begin(Thing*, int32_t move);                // looks the move up in the table of the class
void announce(Thing*, Move*);                     // tells the listeners about the move that began
void begin_action(Thing*, Move*);
void make_info(Thing*, int32_t move);
void release(Thing*);
void after_loading(Thing*);
bool step(Thing*);                                // false: it is dead
bool hurt(Thing*, float health);                  // true: it is dead now
void die(Thing*);

void release(ContainerThing*);
void after_loading(ContainerThing*);
void make_info(ContainerThing*, int32_t move);
void take_in(ContainerThing*, Unit*);
void let_out(ContainerThing*, Unit*);
Thing* occupant(const ContainerThing*, int32_t i);
int32_t occupant_number(const ContainerThing*, int32_t i);
} // namespace hgn::logic
