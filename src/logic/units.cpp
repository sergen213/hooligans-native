#include "logic/units.h"

namespace hgn::logic {
MoveStep* fill_step(MoveStep& s, const Thing* t, Move* m) {
    const int32_t direction = t->info->direction & 7;
    s.x = t->info->x + m->step_x(direction);
    s.y = t->info->y + m->step_y(direction);
    s.direction = direction + m->turn;
    while (s.direction < 0) s.direction += 8;
    while (s.direction > 7) s.direction -= 8;
    s.move = {guest::to_guest(m)};
    return &s;
}
} // namespace hgn::logic
