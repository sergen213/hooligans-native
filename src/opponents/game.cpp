#include "opponents/game.h"
#include "logic/classes.h"
#include "logic/player.h"
#include "logic/weapons.h"
#include "logic/world.h"

namespace hgn::opponents::game {
const logic::Plan* current_plan(int32_t unit) {
    const logic::Unit* const u = logic::as<logic::Unit>(logic::world()->thing(unit));
    return u ? u->move.get() : nullptr;
}
float weapon_health_damage(int32_t kind, int32_t weapon) { return float(logic::weapon_health_damage(kind, weapon)); }
float weapon_consciousness_damage(int32_t kind, int32_t weapon) { return float(logic::weapon_consciousness_damage(kind, weapon)); }
int32_t player_param(int32_t player, logic::Param p) {
    const logic::Player* const one = logic::world()->player(player);
    return one ? one->param(p) : 0;
}
} // namespace hgn::opponents::game
