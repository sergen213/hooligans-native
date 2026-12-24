#pragma once
// Scrolling the city view. The game moves the view once per simulation tick, never per presented picture.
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
bool install_camera(const Settings&);
} // namespace hgn::game
