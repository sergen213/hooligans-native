#pragma once
// Changes to the original program, applied after its modules are mapped and before they start. Addresses are those of
// the verified files (docs/executable-versions.md); guest::patch and the hooks check the code before touching it.
#include <filesystem>
#include "core/config.h"

namespace hgn::game {
// config_file.cpp: the engine reads resolution and sound from XIIIHooligans.ini in the save folder.
void write_configuration(const std::filesystem::path& save_dir, const Settings&, int width, int height);

// timing.cpp
void install_timing(const Settings&);
struct Rates { double ticks = 0, tick_ms = 0; };           // measured over the last second
Rates rates();                                             // any thread
} // namespace hgn::game
