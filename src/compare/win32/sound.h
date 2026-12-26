#pragma once
#include "audio/mixer.h"

namespace hgn::win32 {
audio::Mixer& sound_mixer();               // opened on first use; without a device it stays silent
void set_cd_gain(float);
struct CdStatus { int tracks = 0, playing = 0; }; // playing: 0 = none
CdStatus cd_status();
} // namespace hgn::win32
