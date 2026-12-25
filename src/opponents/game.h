#pragma once
// What the opponents ask of the simulation (Logix.dll). They give orders in the same way as a player.
#include "logic/orders.h"
#include "logic/plans.h"

namespace hgn::opponents::game {
const logic::Plan* current_plan(int32_t unit);
float weapon_health_damage(int32_t kind, int32_t weapon);
float weapon_consciousness_damage(int32_t kind, int32_t weapon);
int32_t player_param(int32_t player, logic::Param);
} // namespace hgn::opponents::game
