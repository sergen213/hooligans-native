#pragma once
// Sprites glide from the place of the last step to that of this one, while the window gets several pictures of one step. The game itself has
// the new places at once.
#include "play/space.h"

namespace hgn::play::motion {
bool begin_step();                                // the sprites have their new places; true: something in the view moves
bool set_part(double part);                       // of the step that has passed, 0 to 1; true: something in the view is now drawn elsewhere
Point shift_of(const XIIISprite*);
void forget();

constexpr int32_t kFarthest = 100;                // pixels in one step; farther is a jump, such as out of a house
struct Known {                                    // of a sprite in one step
    Point place;
    uint32_t steps;                               // that it has been shown
    addr table;                                   // its class
};
// Where it comes from, relative to its new place. {0, 0}: it stands still, jumps, or is another sprite at the same address.
constexpr Point way_from(const Known& before, const Known& now) {
    const Point from{before.place.x - now.place.x, before.place.y - now.place.y};
    const auto is_far = [](int32_t v) { return v < -kFarthest || v > kFarthest; };
    return before.steps + 1 != now.steps || before.table != now.table || is_far(from.x) || is_far(from.y) ? Point{} : from;
}
// How much of it is left at this part of the step.
constexpr Point rest_of_way(Point from, double part) {
    const auto rest = [part](int32_t way) {
        const double v = way * (1 - part);
        return int32_t(v < 0 ? v - 0.5 : v + 0.5);
    };
    return {rest(from.x), rest(from.y)};
}
} // namespace hgn::play::motion
