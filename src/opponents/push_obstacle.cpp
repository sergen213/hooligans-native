#include "logic/map.h"
#include "opponents/tasks.h"
#include <cstdlib>

namespace hgn::opponents {
// What stops a thing on its next step in this direction: 0 nothing, -1 a wall, otherwise the number of another thing.
uint32_t what_blocks(KnownThing* t, int32_t direction, const logic::GroundMap* ground, const KnowledgeMap* map) {
    constexpr uint32_t kWall = uint32_t(-1);
    const int32_t dx = logic::kStepX[direction], dy = logic::kStepY[direction];
    int32_t x, y;
    for (int32_t i = 0; ground->point(t->info->direction, i, x, y); ++i) {
        x += t->x() + dx;
        y += t->y() + dy;
        const int32_t there = map->thing(x, y);
        if (there == t->number()) continue;
        // A fault of the original: at the edge of the map it reads what lies beside the cells.
        if (map->cells.get()[map->width * y + x] & KnowledgeMap::kBlocked) return kWall;
        if (there) return uint32_t(there);
    }
    return 0;
}

void PushObstacleTask::construct() {
    construct_as(kTable);
    obstacle = to_x = to_y = 0;
    direction = -1;
    push = {};
}
void PushObstacleTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Obstacle ID", obstacle);
    add_property(names, values, "Target X", to_x);
    add_property(names, values, "Target Y", to_y);
}
int32_t PushObstacleTask::set_property(int32_t place, const char* text) {
    if (place < 1 || place > 3) return Own::set_property(this, place, text);
    (place == 1 ? obstacle : place == 2 ? to_x : to_y) = std::atoi(text);
    Task::stop();
    return place - 1;
}
void PushObstacleTask::forget_push() {
    if (!push) return;
    push->release_all();
    remove_first_command();
    push = {};
}
bool PushObstacleTask::step() {
    constexpr int32_t kBulch = int32_t(logic::UnitKind::Bulch), kEast = 2, kSouth = 4, kWest = 6;
    if (!Own::step(this)) return false;
    KnownThing* const t = master_mind()->thing(obstacle);
    if (!t || !t->info->ground) return true;
    const logic::GroundMap* const ground = t->info->ground.get();
    const int32_t dx = to_x - t->x(), dy = to_y - t->y();
    if (!dx && !dy) {
        forget_push();
        direction = -1;
        return true;
    }
    int32_t ways[3];                              // the best one and its neighbours
    if (dx && dy) {
        const int32_t sideways = dx < 0 ? kWest : kEast, along = dy < 0 ? 0 : kSouth;
        const bool steep = std::abs(dx) < std::abs(dy);
        const bool sideways_first = dx < 0 ? steep : !steep; // a fault of the original: to the west it is the wrong way round
        ways[0] = dx < 0 ? (dy < 0 ? 7 : 5) : (dy < 0 ? 1 : 3);
        ways[1] = sideways_first ? sideways : along;
        ways[2] = sideways_first ? along : sideways;
    } else {
        ways[0] = dx < 0 ? kWest : dx > 0 ? kEast : dy < 0 ? 0 : kSouth;
        ways[1] = (ways[0] + 7) % 8;
        ways[2] = ways[0] + 1;
        if (ways[0] == kSouth) std::swap(ways[1], ways[2]);
    }
    if (direction == ways[0] && !what_blocks(t, direction, ground, bot->map())) return true;
    const int32_t* const way = std::ranges::find_if(ways, [&](int32_t d) { return !what_blocks(t, d, ground, bot->map()); });
    if (way == std::end(ways) || *way == direction) return true;
    direction = *way;
    forget_push();
    set(push, static_cast<Command*>(command<construct_push>(t, int32_t(direction))));
    for_each_person([&](KnownUnit* u) { if (u->kind() == kBulch && !u->command) push->add(u, true); });
    return true;
}
bool PushObstacleTask::is_done() {
    KnownThing* const t = master_mind()->thing(obstacle);
    return !t || (t->x() == to_x && t->y() == to_y); // the original crashes without it
}
} // namespace hgn::opponents
