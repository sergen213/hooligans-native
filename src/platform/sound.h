#pragma once
// Sounds of the game, played by the mixer. Volume -100 to 0 and balance -100 (left) to 100 are in decibels.
#include "platform/heap.h"

namespace hgn::audio { class Mixer; }
namespace hgn::platform {
struct Sound {
    addr unused1[4];                              // the original kept its sounds in a list
    Ptr<char> name;
    uint32_t playback;                            // number of the object that plays it
    addr samples;                                 // only while it is loaded
    uint32_t bytes, unused2;
    addr format;                                  // as in the file
    int32_t loops;                                // of the last PlaySound: below 0 for ever, 0 not at all
};
static_assert(sizeof(Sound) == 0x2c);
inline bool g_sound_enabled = true;
void set_mixer(audio::Mixer*);
audio::Mixer* mixer();

void close_sounds();                              // ends all of them
Sound* load_sound(const char* name);              // nullptr when sound is off, and every function below then does nothing
Sound* duplicate_sound(const Sound*);             // with the same samples in memory
void destroy_sound(Sound*);
bool play_sound(Sound*, int32_t loops);
bool stop_sound(Sound*);
bool pause_sound(Sound*);
bool resume_sound(Sound*);
bool playing_sound(const Sound*);
uint32_t get_sound_size(const Sound*);
int32_t get_sound_position(const Sound*);         // in bytes; -1: no sound
int32_t set_sound_position(Sound*, int32_t byte);
int32_t get_sound_volume(const Sound*);
int32_t set_sound_volume(Sound*, int32_t);
int32_t get_sound_pan(const Sound*);
int32_t set_sound_pan(Sound*, int32_t);
} // namespace hgn::platform
