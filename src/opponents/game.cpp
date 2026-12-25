#include "opponents/game.h"
#include "opponents/original.h"

namespace hgn::opponents::game {
namespace {
// Exports of Logix.dll, by their place in it.
template <class Signature, class... A> auto simulation(port::addr at, A... args) { return port::Original<Signature>{"logix", at, port::Convention::Cdecl}(args...); }
} // namespace
const logic::Plan* current_plan(int32_t unit) { return simulation<logic::Plan*(int32_t)>(0x1005d920, unit); }
float weapon_health_damage(int32_t kind, int32_t weapon) { return simulation<float(int32_t, int32_t)>(0x1005da80, kind, weapon); }
float weapon_consciousness_damage(int32_t kind, int32_t weapon) { return simulation<float(int32_t, int32_t)>(0x1005dac0, kind, weapon); }
int32_t player_param(int32_t player, logic::Param p) { return simulation<int32_t(int32_t, int32_t)>(0x1005dcd0, player, int32_t(p)); }
} // namespace hgn::opponents::game
