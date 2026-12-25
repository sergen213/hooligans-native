#pragma once
// HGMenuSound: the sounds of the menu. One loop plays all the time, and now and then one of ten others.
#include "base/cell.h"
#include "ui/calls.h"

namespace hgn::screens {
using namespace hgn::ui;
struct HGMenuSound : XIIISprite {};
static_assert(sizeof(HGMenuSound) == 0xbc);

namespace sounds {
HGMenuSound* construct(HGMenuSound*);             // loads all sounds
void destruct(HGMenuSound*);
void on_populate(HGMenuSound*);
void on_force(HGMenuSound*);
void on_prevent(HGMenuSound*);
void on_ambient(XIIICommandNode*);                // HGMenuAmbient: a random sound, and the command for the next one
addr get(int32_t number);                         // from 1 on; 0: there is none
void set_volume(int32_t index, int32_t volume);   // from 0 on
void stop_ambient();                              // no more random sounds
} // namespace sounds
} // namespace hgn::screens
