#pragma once
// The music of the game: the audio tracks of its disc, as files music\trackNN.wav. The program numbers them from 1; on the disc a track
// with data lies before them.
#include <cstdint>

namespace hgn::platform {
bool play_cd_audio(uint32_t from, uint32_t to);   // one track after the other. From 0: go on; to 0 or too high: up to the last one
bool stop_cd_audio();
bool pause_cd_audio();                            // these return false before the first track
bool resume_cd_audio();
uint32_t playing_cd_audio();                      // where the disc is, also when it stands still; 0: there is none

int32_t get_cd_audio_volume();                    // -100 to 0
int32_t set_cd_audio_volume(int32_t);             // returns 0 to 65535, as Windows counts
int32_t get_master_volume();                      // of everything that this program plays
int32_t set_master_volume(int32_t);
void load_volumes();                              // they are kept from one start to the next
void save_volumes();

struct CdStatus { int tracks = 0, playing = 0; }; // on the disc; playing: 0 none
CdStatus cd_status();                             // from any thread
} // namespace hgn::platform
