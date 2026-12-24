#include "app/session.h"
#include "core/log.h"
#include "game/camera.h"
#include "game/cursor.h"
#include "game/game.h"
#include "game/saves.h"
#include "game/viewport.h"
#include "runtime/guest.h"
#include "win32/files.h"

namespace fs = std::filesystem;
namespace hgn::app {
bool start_game(const SessionOptions& o, win32::Host& host, std::string& error) {
    if (!guest::init_memory()) { error = "The memory below 4 GiB that the game needs is not available."; return false; }
    std::error_code ec;
    fs::create_directories(o.save_dir / "save", ec);
    if (ec) { error = "cannot create " + o.save_dir.string() + ": " + ec.message(); return false; }

    win32::Options w;
    w.game_dir = o.settings.game_dir;
    w.overlay_dir = o.save_dir;
    w.screen_width = o.screen_width; w.screen_height = o.screen_height;
    w.master_volume = o.settings.master_volume; w.music_volume = o.settings.music_volume; w.effects_volume = o.settings.effects_volume;
    w.audio_device = o.settings.audio_device;
    win32::set_commit_check(&game::check_commit);
    win32::install(w, host);
    win32::remove_partial_saves();
    game::write_configuration(o.save_dir, o.settings, o.screen_width, o.screen_height);

    const auto load = [&](const char* name, bool dll) -> std::optional<guest::Module> {
        const auto file = resolve_nocase(o.settings.game_dir, name);
        if (!file) { error = std::string(name) + " was not found in " + o.settings.game_dir.string(); return std::nullopt; }
        return guest::load_module(*file, dll, error);
    };
    // Dependencies first. XIIIGame.dll keeps its preferred address, the others are relocated.
    for (const char* dll : {"XIIIGame.dll", "Logix.dll", "XIIIConnection.dll"}) if (!load(dll, true)) return false;
    const auto game = load("Hooligans.exe", false);
    if (!game) return false;
    game::install_timing(o.settings);
    game::install_viewport(o.settings);
    game::install_camera(o.settings);
    game::install_cursor(o.settings);
    return guest::start_main(*game, 0x100000, error);
}
} // namespace hgn::app
