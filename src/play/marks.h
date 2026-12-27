#pragma once
// Marks over the picture of a mission: the outline around somebody, and the bar with the health. Knows nothing of the game: health.cpp says
// who gets them.
#include "play/shade.h"

namespace hgn::play {
struct Canvas {                                   // rows without a gap; 5 bits red, 6 green, 5 blue. Nothing is drawn beside it
    uint16_t* pixels;
    int width, height;
};
inline constexpr int kBarWidth = 16, kBarHeight = 3; // without the dark rim of one pixel

// One pixel wide, on the pixels beside those that are seen. x, y: the place of the thing.
void draw_outline(const Canvas&, const Outline&, int x, int y, uint16_t color);
// middle: the column to the right of the middle; bottom: the lowest row of the rim. Health is 0 to 1.
void draw_bar(const Canvas&, int middle, int bottom, float health);
uint16_t health_color(float health);              // green over yellow to red
} // namespace hgn::play
