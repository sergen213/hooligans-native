#pragma once
// Scrolling the city view. The original moves the view once per step, 12 times a second.
#include "core/config.h"

namespace hgn::game {
// The original sensor strips at the four edges of the picture are this wide, in game pixels.
inline constexpr int kScrollEdge = 4;
// Step per tick for the speed chosen in the game's own options; at least one pixel, so slow settings still move.
constexpr int scaled_scroll(int original, int percent) {
    if (original <= 0 || percent == 100) return original;
    const int v = (original * percent + 50) / 100;
    return v > 0 ? v : 1;
}
void install_camera(const Settings&);
// How far the view is after this part of a step, 0 to 1.
constexpr int part_of_way(int whole, double part) { const double v = whole * part; return int(v < 0 ? v - 0.5 : v + 0.5); }
void install_smooth_scroll(); // from now on the view glides to where the original jumps, with more pictures in between
void install_smooth_movement(); // the same for people, vehicles and missiles, see play/motion.h
} // namespace hgn::game
