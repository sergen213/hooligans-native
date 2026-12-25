#pragma once
// The picture of the debug mode.
#include "opponents/tools.h"
#include "base/graphic.h"

namespace hgn::opponents {
using base::XIIIGraphicNode;
void set_player_colors();                         // once, when the program starts
void draw_text(XIIIGraphicNode* picture, int32_t x, int32_t y, const char* text, const base::platform::Color*);
} // namespace hgn::opponents
