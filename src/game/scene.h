#pragma once
// What the window has to know about a picture of the game besides its pixels.
#include <array>
#include <cstdint>

namespace hgn::game {
struct Area { int left = 0, top = 0, width = 0, height = 0; bool operator==(const Area&) const = default; };
struct Scene {
    bool page = false;                            // a menu, film or loading picture: 640x480 in the middle of the picture
    // The rectangle that the player is drawing around people. The game steps 12 times a second, so the window draws it.
    uint32_t box = 0;                             // its number; 0 = none
    int box_x = 0, box_y = 0;                     // pixel of the picture where it began; moves when the view scrolls
    std::array<Area, 4> panels{};                 // lie over the rectangle; only filled while there is one
    bool operator==(const Scene&) const = default;
};
void take_over_box();                             // from now on the game does not draw the rectangle itself
Scene scene();                                    // of the picture that the game has just finished; game thread
} // namespace hgn::game
