// See docs/rendering-analysis.md, "Picture size".
#include "game/viewport.h"
#include <algorithm>
#include <cmath>

namespace hgn::game {
Size picture_size(const Settings& s, int window_width, int window_height) {
    const int height = std::clamp(s.game_height, kSmallestPicture.height, kLargestPicture.height) & ~1;
    double shape = 4.0 / 3.0;
    if (s.aspect == Aspect::Wide && window_width > 0 && window_height > 0) shape = std::max(shape, double(window_width) / window_height);
    // Whole groups of eight pixels keep the rows aligned for the engine's 16-bit copy loops.
    const int width = int(std::lround(height * shape / 8)) * 8;
    return {std::clamp(width, kSmallestPicture.width, kLargestPicture.width), height};
}
} // namespace hgn::game
