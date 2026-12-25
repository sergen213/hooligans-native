#pragma once
// Matches between players, and the end of a player's game.
#include "logic/model.h"

namespace hgn::logic {
// values: groups of six men for each player, money, minutes and score that end the match (0 = never). places: x and y for each player, then for the cup.
void set_up_match(Logic*, int32_t type, int32_t players, const Numbers* values, const Numbers* places);
void spawn_team(Logic*, int32_t groups, int32_t x, int32_t y, int32_t player); // a square full of men, a leader first in each group
void stop_traffic(Logic*, int32_t direction);
void set_param_by_cheat(int32_t player, int32_t which, int32_t value); // 1 also wins, 0 loses the mission
void announce_result(Logic*, int32_t player, bool won, const Numbers* params);
} // namespace hgn::logic
