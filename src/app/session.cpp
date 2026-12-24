#include "app/session.h"
#include "core/log.h"
#include "base/bindings.h"
#include "game/camera.h"
#include "game/cursor.h"
#include "game/game.h"
#include "game/crash_guards.h"
#include "game/saves.h"
#include "game/scenery.h"
#include "game/state.h"
#include "game/viewport.h"
#include "logic/bindings.h"
#include "net/bindings.h"
#include "port/port.h"
#include "runtime/guest.h"
#include "triggers/bindings.h"
#include "ui/bindings.h"
#include "win32/files.h"
#include <chrono>
#include <thread>

namespace fs = std::filesystem;
namespace hgn::app {
namespace {
// Presses Escape, as a player would, until the logos and the first film are over.
void skip_start() {
    using namespace std::chrono_literals;
    const auto end = std::chrono::steady_clock::now() + 60s;
    while (!guest::has_exited() && std::chrono::steady_clock::now() < end) {
        const game::GameState s = game::read_state();
        if (s.known && int(s.page) >= int(game::Page::Main)) return;
        if (s.known && s.page != game::Page::None) {
            win32::post_key(27, 1, false, true, false);
            std::this_thread::sleep_for(50ms);
            win32::post_key(27, 1, false, false, false);
        }
        std::this_thread::sleep_for(50ms);
    }
}
} // namespace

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
    game::write_configuration(o.settings.game_dir, o.save_dir, o.settings, o.screen_width, o.screen_height);

    const auto load = [&](const char* name, bool dll) -> std::optional<guest::Module> {
        const auto file = resolve_nocase(o.settings.game_dir, name);
        if (!file) { error = std::string(name) + " was not found in " + o.settings.game_dir.string(); return std::nullopt; }
        return guest::load_module(*file, dll, error);
    };
    // Dependencies first. XIIIGame.dll keeps its preferred address, the others are relocated.
    for (const char* dll : {"XIIIGame.dll", "Logix.dll"}) if (!load(dll, true)) return false;
    // Network games are completely rewritten. Only the program without any of our functions still takes the file.
    if (port::mode_from_environment() != port::Mode::Original) net::provide_exports(&win32::post_task);
    else if (!load("XIIIConnection.dll", true)) return false;
    const auto game = load("Hooligans.exe", false);
    if (!game) return false;
    game::install_timing(o.settings);
    game::install_viewport(o.settings);
    game::install_camera(o.settings);
    game::install_cursor(o.settings);
    game::install_scenery(o.settings);
    game::install_crash_guards();
    for (const auto table : {base::bindings(), ui::bindings(), logic::bindings(), triggers::bindings()}) port::install(table, port::mode_from_environment());
    if (!guest::start_main(*game, 0x100000, error)) return false;
    if (o.settings.skip_intro) std::thread(skip_start).detach();
    return true;
}
} // namespace hgn::app
