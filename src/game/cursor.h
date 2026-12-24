#pragma once
// The game's own pointer pictures, shown by the desktop instead of being drawn into the game's picture. The original
// draws its pointer once per simulation tick; the desktop moves it at the rate of the screen.
#include "core/config.h"
#include <cstdint>
#include <vector>

namespace hgn::game {
struct Pointer {
    std::vector<uint32_t> rgba;                       // R in the lowest byte, straight alpha; empty = hidden
    int width = 0, height = 0, hot_x = 0, hot_y = 0;
};
bool install_cursor(const Settings&);
// Main thread: true when the pointer changed since `serial`, which is updated. Always false when not installed.
bool take_pointer(uint64_t& serial, Pointer&);
// Copies of whole pixels for the current picture scale.
Pointer enlarge(const Pointer&, double scale);
} // namespace hgn::game
