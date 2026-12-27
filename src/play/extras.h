#pragma once
// What our settings add to the picture of a mission. The original has none of this, and it changes nothing but the picture. This is the only
// place that hangs into the drawing of the game; the parts themselves are in shadows.h, health.h, motion.h and action_names.h.
#include "play/space.h"

namespace hgn::play::extras {
struct Wanted {
    bool shadows = false, health = false, motion = false, names = false;
};
inline void (*layer_begins)(const base::XIIIAnimator*) = nullptr; // set before install(): hears of each layer before anything of it is drawn
inline void (*mission_ends)() = nullptr;           // set before install()
void install(const Wanted&);
void begin_with_picking();                        // after install(): picking hears of each picture, also without health bars
void forget();                                    // the things of a mission are destroyed
// How far from its place a sprite is drawn in this picture. {0, 0} without smooth movement.
Point shift_of(const base::XIIISprite*);
} // namespace hgn::play::extras
