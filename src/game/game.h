#pragma once
// Changes to the original program, applied after its modules are mapped and before they start. Addresses are those of
// the verified files (docs/executable-versions.md); guest::patch and the hooks check the code before touching it.
#include <filesystem>
#include "core/config.h"

namespace hgn::game {
// config_file.cpp: the engine reads its settings from XIIIHooligans.ini. Writes a copy of the user's file with our values into the save folder.
void write_configuration(const std::filesystem::path& game_dir, const std::filesystem::path& save_dir, const Settings&, int width, int height);

// timing.cpp
void install_timing(const Settings&);
struct Rates { double ticks = 0, tick_ms = 0; };           // measured over the last second
Rates rates();                                             // any thread
void set_paused(bool);                                     // the game waits before its next step, for example while there is no picture
// For scripts, from any thread but the game's own. A stopped game waits before its next step; false = not reached in time.
bool stop_at(int frame, int seconds);                      // when the mission's step counter is exactly this
bool advance(int steps, int seconds);                      // from a stop, then stopped again
void run_free();                                           // ends a stop
void set_fast(bool);                                       // steps follow each other without waiting
} // namespace hgn::game
