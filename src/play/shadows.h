#pragma once
// Shadows of houses, vehicles and people, which the original does not have; it only knows a dark spot under people. Trees, lamps, benches and
// fences keep the shadows that are painted on the ground. Only extras.h calls these.
#include "play/space.h"

namespace hgn::play::shadows {
void before_things();                             // the ground has been drawn, the things come next
bool is_dark_spot(const XIIISprite*);             // that of the original, which is not drawn then
void darken_person(const XIIISprite*, int32_t left, int32_t top); // who stands in a shadow; just drawn at this place of the screen
void forget();                                    // the things of a mission are destroyed
} // namespace hgn::play::shadows
