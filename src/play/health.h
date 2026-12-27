#pragma once
// Health bars above people and vehicles, and an outline around the one that a click would take (docs/plans/health-bars.md). Only extras.h
// calls these.
#include "play/space.h"

namespace hgn::play::health {
void after_sprite(const XIIISprite*, int32_t left, int32_t top); // its picture has just been drawn at this place of the screen
void after_things();                              // all things have been drawn, projectiles and panels come next
} // namespace hgn::play::health
