#pragma once
// Pace of the game and its settings.
#include <filesystem>
#include "core/config.h"

namespace hgn::game {
// config_file.cpp: the engine reads its settings from XIIIHooligans.ini. Writes a copy of the user's file with our values into the save folder.
void write_configuration(const std::filesystem::path& game_dir, const std::filesystem::path& save_dir, const Settings&, int width, int height);

// timing.cpp
uint32_t pace(uint32_t now, uint32_t due, uint32_t step);   // for platform::set_pace
struct Rates { double ticks = 0, tick_ms = 0; };           // measured over the last second
Rates rates();                                             // any thread
void set_paused(bool);                                     // the game waits before its next step, for example while there is no picture
// For scripts, from any thread but the game's own. A stopped game waits before its next step; false = not reached in time.
bool stop_at(int frame, int seconds);                      // when the mission's step counter is exactly this
bool advance(int steps, int seconds);                      // from a stop, then stopped again
void run_free();                                           // ends a stop
void set_fast(bool);                                       // steps follow each other without waiting
bool plays_freely();                                       // neither: the steps follow the clock
} // namespace hgn::game
