#include "app/session.h"
#include "base/bindings.h"
#include "base/library.h"
#include "base/schema.h"
#include "base/text.h"
#include "game/camera.h"
#include "game/cursor.h"
#include "game/game.h"
#include "game/saves.h"
#include "game/scenery.h"
#include "game/state.h"
#include "game/zoom.h"
#include "image/bindings.h"
#include "image/image.h"
#include "logic/bindings.h"
#include "match/bindings.h"
#include "match/session.h"
#include "net/bindings.h"
#include "opponents/bindings.h"
#include "platform/drive.h"
#include "platform/events.h"
#include "platform/program.h"
#include "platform/screen.h"
#include "platform/settings.h"
#include "platform/sound.h"
#include "play/bindings.h"
#include "play/extras.h"
#include "play/pace_keys.h"
#include "play/picking.h"
#include "runtime/guest.h"
#include "screens/bindings.h"
#include "screens/quick_save.h"
#include "screens/tutorial.h"
#include "triggers/bindings.h"
#include "ui/bindings.h"
#include <chrono>
#include <cstdlib>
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
            platform::post_key(27, 1, false, true, false);
            std::this_thread::sleep_for(50ms);
            platform::post_key(27, 1, false, false, false);
        }
        std::this_thread::sleep_for(50ms);
    }
}
uint32_t start_simulation(uint32_t, uint32_t, uint32_t) { // module, reason, reserved
    base::register_all(base::kLogic);
    triggers::open_editor_lists();
    return 1;
}
// What the C library, the constructors of the global objects and WinMain of the original do.
uint32_t start_program(uint32_t) {
    base::register_all(base::kProgram);
    for (const guest::addr set_up : {0x423f60u, 0x424010u, 0x450eb0u, 0x47c800u}) guest::call(set_up); // colours of the players, what the platform is told
    platform::inform(guest::ptr<platform::Information>(0x535830));
    const guest::addr title = guest::ref<guest::addr>(0x52a014), settings_file = guest::ref<guest::addr>(0x52a018);
    auto* const program = guest::ptr<platform::Program>(guest::alloc(sizeof(platform::Program))); // the platform keeps it
    program->window_class.value = program->title.value = title;
    program->settings.value = settings_file;
    if (platform::initialize(program, 0x409980, 0x409a20) == platform::Result::Success) platform::run(); // creates and destroys the engine
    match::finish_host_receiver();
    guest::request_exit(0);
    return 0;
}
} // namespace

std::vector<std::span<const port::Binding>> all_functions() {
    return {image::bindings(), base::bindings(), ui::bindings(), screens::bindings(), logic::bindings(), triggers::bindings(), opponents::bindings(), match::bindings(), play::bindings(), play::message_bindings()};
}
bool prepare(const SessionOptions& o, platform::Host& host, std::string& error) {
    if (!guest::init_memory()) { error = "The memory below 4 GiB that the game needs is not available."; return false; }
    std::error_code ec;
    const fs::path folder = game::ensure_save_folder(o.save_dir, ec);
    if (ec) { error = "cannot create " + folder.string() + ": " + ec.message(); return false; }
    platform::connect({.game_dir = o.settings.game_dir, .overlay_dir = o.save_dir, .screen_width = o.screen_width, .screen_height = o.screen_height,
                       .master_volume = o.settings.master_volume, .music_volume = o.settings.music_volume, .effects_volume = o.settings.effects_volume,
                       .audio_device = o.settings.audio_device}, host);
    platform::set_commit_check(&game::check_commit);
    platform::remove_partial_saves();
    game::write_configuration(o.settings.game_dir, o.save_dir, o.settings, o.screen_width, o.screen_height);
    return true;
}
void provide_platform(const Settings& s) {
    platform::set_mixer(&platform::sound_output());
    platform::set_show([](const platform::Shown& p) { platform::host().present({reinterpret_cast<const uint8_t*>(p.pixels), p.width, p.height, p.width * 2, 16}); });
    platform::set_pace(&game::pace);
    platform::provide_exports();
    net::provide_exports(&platform::post_task);
    game::install_camera(s);
    game::install_cursor(s);
    game::install_scenery(s);
}
bool begin(const Settings& s, const guest::Module& program, std::string& error) {
    if (!guest::start_main(program, 0x100000, error)) return false;
    if (s.skip_intro) std::thread(skip_start).detach();
    return true;
}

bool start_game(const SessionOptions& o, platform::Host& host, std::string& error) {
#ifdef HGN_COMPARE
    if (original_wanted()) return start_with_original(o, host, error);
#else // else a comparison would compare the game with itself
    if (const char* const mode = std::getenv("HGN_PORT"); mode && *mode && std::string_view(mode) != "native") {
        error = "HGN_PORT=" + std::string(mode) + " needs a developer build (cmake -DHGN_COMPARE=ON).";
        return false;
    }
#endif
    if (!prepare(o, host, error)) return false;
    provide_platform(o.settings);
    if (o.settings.smooth_scroll) game::install_smooth_scroll(); // not beside the original: it has no pictures between two steps
    if (o.settings.wheel_zoom && o.settings.cursor == Cursor::Native) game::zoom::install();
    play::extras::install({.shadows = o.settings.cast_shadows, .health = o.settings.health_bars, .motion = o.settings.smooth_movement, .names = o.settings.action_names});
    if (o.settings.easy_selection) play::picking::install();
    if (o.settings.speed_keys) play::pace_keys::install();
    if (o.settings.smooth_movement) game::install_smooth_movement();
    screens::quick_save::install(o.settings.quick_save, o.settings.autosave_minutes);
    screens::tutorial::shows_hint = o.settings.tutorial_hint;
    if (!image::build(image::kLogix, guest::stdcall_thunk<start_simulation>("start of the simulation"), error)
        || !image::build(image::kHooligans, guest::stdcall_thunk<start_program>("start of the program"), error)) return false;
    image::read_player_texts(image::kHooligans, o.settings.game_dir);
    base::reserve_texts();
    for (const auto table : all_functions()) port::install(table);
    return begin(o.settings, *guest::find_module("hooligans"), error);
}
} // namespace hgn::app
