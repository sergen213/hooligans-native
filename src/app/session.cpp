#include "app/session.h"
#include "core/log.h"
#include "base/bindings.h"
#include "base/text.h"
#include "game/camera.h"
#include "game/cursor.h"
#include "game/game.h"
#include "game/crash_guards.h"
#include "game/saves.h"
#include "game/scenery.h"
#include "game/state.h"
#include "game/viewport.h"
#include "logic/bindings.h"
#include "match/bindings.h"
#include "net/bindings.h"
#include "opponents/bindings.h"
#include "port/leftover.h"
#include "port/port.h"
#include "runtime/guest.h"
#include "screens/bindings.h"
#include "triggers/bindings.h"
#include "play/bindings.h"
#include "ui/bindings.h"
#include "platform/drive.h"
#include "platform/program.h"
#include "platform/screen.h"
#include "platform/sound.h"
#include "win32/sound.h"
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
    platform::set_commit_check(&game::check_commit);
    win32::install(w, host);
    platform::remove_partial_saves();
    game::write_configuration(o.settings.game_dir, o.save_dir, o.settings, o.screen_width, o.screen_height);

    const auto load = [&](const char* name, bool dll) -> std::optional<guest::Module> {
        const auto file = resolve_nocase(o.settings.game_dir, name);
        if (!file) { error = std::string(name) + " was not found in " + o.settings.game_dir.string(); return std::nullopt; }
        return guest::load_module(*file, dll, error);
    };
    // The layer to the operating system and network games are completely rewritten. Only the program without any of our functions still
    // takes the files. XIIIGame.dll keeps its preferred address, the others are relocated.
    const bool original = port::mode_from_environment() == port::Mode::Original;
    if (original && !(load("XIIIGame.dll", true) && load("XIIIConnection.dll", true))) return false;
    if (!original) {
        platform::set_mixer(&win32::sound_mixer());
        platform::set_show([&host](const platform::Shown& s) { host.present({reinterpret_cast<const uint8_t*>(s.pixels), s.width, s.height, s.width * 2, 16}); });
        platform::provide_exports();
        net::provide_exports(&platform::post_task);
    }
    if (!load("Logix.dll", true)) return false;
    const auto game = load("Hooligans.exe", false);
    if (!game) return false;
    game::read_state(); // recognises the program by its code, so before anything is changed there
    game::install_timing(o.settings);
    game::install_viewport(o.settings);
    game::install_camera(o.settings);
    game::install_cursor(o.settings);
    game::install_scenery(o.settings);
    game::install_crash_guards();
    if (!original) base::reserve_texts();
    for (const auto table : {base::bindings(), ui::bindings(), screens::bindings(), logic::bindings(), triggers::bindings(), opponents::bindings(), match::bindings(), play::bindings()}) port::install(table, port::mode_from_environment());
    port::watch_leftovers();
    if (!guest::start_main(*game, 0x100000, error)) return false;
    if (o.settings.skip_intro) std::thread(skip_start).detach();
    return true;
}
} // namespace hgn::app
