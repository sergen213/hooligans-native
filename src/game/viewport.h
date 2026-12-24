#pragma once
// Size of the game's picture. The city view fills the whole picture, so a larger picture shows more of the city.
#include "core/config.h"

namespace hgn::game {
struct Size { int width = 0, height = 0; };
// The smallest level (level 11) measures 2120x960. A view larger than the level is not something the game handles.
inline constexpr Size kSmallestPicture{640, 480}, kLargestPicture{2120, 960};

// What to write into XIIIHooligans.ini for a window of this size.
Size picture_size(const Settings&, int window_width, int window_height);
// Lets the engine keep any size and centres the menus and the background. Call after the modules are mapped.
// False when the modules are not the verified build; the engine then rounds the size down to one of its own.
bool install_viewport(const Settings&);
} // namespace hgn::game
