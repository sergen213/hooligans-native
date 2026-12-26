// Starts the user's own original program, with or without our functions in it. Developer builds only.
#include "app/session.h"
#include "base/text.h"
#include "compare/check.h"
#include "compare/leftover.h"
#include "compare/machine.h"
#include "compare/patches.h"
#include "compare/win32/host.h"
#include "compare/win32/pacing.h"
#include <cstdlib>

namespace hgn::app {
bool original_wanted() { return port::mode_from_environment() != port::Mode::Native || std::getenv("HGN_KEEP_FILES"); }
bool start_with_original(const SessionOptions& o, platform::Host& host, std::string& error) {
    guest::use_machine_code();
    if (!prepare(o, host, error)) return false;
    win32::install(platform::host_options(), host);
    const auto load = [&](const char* name, bool dll) -> std::optional<guest::Module> {
        const auto file = resolve_nocase(o.settings.game_dir, name);
        if (!file) { error = std::string(name) + " was not found in " + o.settings.game_dir.string(); return std::nullopt; }
        return guest::load_module(*file, dll, error);
    };
    const port::Mode mode = port::mode_from_environment();
    // Only the program without any of our functions still takes these two. XIIIGame.dll keeps its preferred address, the others are relocated.
    if (mode == port::Mode::Original) { if (!load("XIIIGame.dll", true) || !load("XIIIConnection.dll", true)) return false; }
    else provide_platform(o.settings);
    if (!load("Logix.dll", true)) return false;
    const auto program = load("Hooligans.exe", false);
    if (!program) return false;
    win32::set_time_hook(&game::pace_original);
    game::patch_all(o.settings);
    if (mode != port::Mode::Original) base::reserve_texts();
    for (const auto table : all_functions()) port::install(table, mode);
    port::watch_leftovers();
    return begin(o.settings, *program, error);
}
} // namespace hgn::app
