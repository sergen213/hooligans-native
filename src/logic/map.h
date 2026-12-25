#pragma once
// The map: which thing covers which cell, and a list of all things sorted by their place.
#include "logic/parts.h"

namespace hgn::logic {
inline constexpr int32_t kStepX[] = {0, 1, 1, 1, 0, -1, -1, -1}, kStepY[] = {-1, -1, 0, 1, 1, 1, 0, -1}; // for each direction
inline constexpr int32_t kNoThing = 0xfff0;       // stands for a wall instead of the number of a thing; the last digit is the direction

int32_t distance(int32_t ax, int32_t ay, int32_t bx, int32_t by); // rounded down
int32_t direction_to(int32_t x, int32_t y, uint8_t direction, int32_t to_x, int32_t to_y); // relative to the direction, -3 to 4
inline int32_t turn_between(int32_t from, int32_t to) { // -3 to 4 eighths of a circle
    const int32_t t = (to - from + 8) % 8;
    return t > 4 ? t - 8 : t;
}

int32_t number_at(const Map*, int32_t x, int32_t y);
int32_t neighbour(const Map*, Thing*, int32_t dx, int32_t dy);     // number of the thing next to it, 0 = free, kNoThing = nobody can go there
int32_t neighbour_of_vehicle(const Map*, ContainerThing*, int32_t dx, int32_t dy); // the same, only walls count
bool is_open(const Map*, int32_t x, int32_t y);                    // no wall, building or entrance
void things_around(const Map*, Thing*, int32_t range, int32_t, Numbers*);
void things_within(const Map*, int32_t x, int32_t y, int32_t range, int32_t, Numbers*);
void things_in_sector(const Map*, int32_t sector, Numbers*);
Unit* nearest_unit(const Map*, int32_t x, int32_t y);

void add_thing(Map*, Thing*);
void remove_thing(Map*, Thing*);
void clear_place(Map*, Thing*);                   // like remove_thing, but the thing's sector keeps it
bool move_on_map(Map*, Thing*, int32_t x, int32_t y, uint8_t direction); // false when something is in the way
void create_cells(Map*, int32_t width, int32_t height);
void take_over_cells(Map*, KnowledgeMap*);        // the other cells keep their sectors and get the contents of the present ones, which are destroyed

// Things of a list, sorted by x and y.
void place(ThingSector*, Thing*, int32_t x, int32_t y);
void things_within(const ThingSector*, int32_t x, int32_t y, int32_t range, int32_t, Numbers*); // adds the living ones
void things_around(const ThingSector*, Thing*, int32_t range, int32_t, Numbers*);
Unit* nearest_unit(const ThingSector*, int32_t x, int32_t y);
bool move_in_sector(ThingSector*, Thing*, int32_t x, int32_t y); // false when another thing is there
} // namespace hgn::logic
