#pragma once
// The page after a mission or a match, and the objectives on the page during it.
#include "screens/menu.h"

namespace hgn::screens {
namespace statistics {
void create(HGMenuLevel*);
void scroll(HGMenuLevel*, int32_t by);            // to another player
void show_picture(HGMenuLevel*, int32_t player);
void show_name(HGMenuLevel*, int32_t player);
void show_numbers(HGMenuLevel*, int32_t player);
void leave(HGMenuLevel*, bool again);
} // namespace statistics
namespace objectives {
void show(HGMenuLevel*);
void hide(HGMenuLevel*);
void set(HGMenuLevel*, int32_t index, int32_t state);
void reset(HGMenuLevel*);                         // none is shown
} // namespace objectives
} // namespace hgn::screens
