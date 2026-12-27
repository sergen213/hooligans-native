#include "screens/quick_save.h"
#include "core/log.h"
#include "game/saves.h"
#include "match/session.h"
#include "platform/drive.h"
#include "platform/events.h"
#include "platform/input.h"
#include "platform/text.h"
#include "play/running.h"
#include "screens/files.h"
#include "screens/level.h"
#include "screens/statistics.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <sys/stat.h>
#include <tuple>

namespace hgn::screens::quick_save {
namespace {
using play::RunningMission;
constexpr uint32_t kF3 = 0x72, kF5 = 0x74, kF9 = 0x78;
constexpr int32_t kQuickSave = 990, kAutosaves[] = {991, 992, 993}; // numbers of files; the page SAVE counts from 0
constexpr int32_t kStepsPerMinute = 12 * 60;      // at the usual speed
constexpr port::Original<addr(addr, const char*, int32_t)> show_text{"hooligans", 0x41a730, port::Convention::Thiscall}; // play::show_message

int32_t g_autosave_steps = 0;
int32_t g_last_step = 0;                          // a mission that waits for something calls again with the same step

void tell(const char* text) {
    constexpr int32_t kSteps = 4 * 12;            // four seconds at the usual speed
    if (const addr window = guest::ref<addr>(kProgram.at(0x5451ec))) show_text(window, GuestText(text), kSteps);
}

// ---- files
using FileName = std::array<char, 16>;
FileName file_name(int32_t number) {              // without the extension, as on the page SAVE
    FileName name;
    std::snprintf(name.data(), name.size(), "Save%03d%03d", profile_list::index(the_menu()->profiles.get()), number);
    return name;
}
void write_path(int32_t number, files::Path& path) {
    const GuestText folder("save"), file(std::string(file_name(number).data()) + ".x13");
    files::get_folder_name(files::kGame, path.data());
    files::append_to_path(path.data(), folder, path.data());
    files::append_to_path(path.data(), file, path.data());
}
game::SaveInfo read(int32_t number) {
    const port::Temporary<files::Path> path;
    write_path(number, *path);
    return game::read_save(hgn::platform::host_path(path->data(), false));
}
ino_t file_identity(int32_t number) {             // 0: there is none. Each save that succeeds is a new file (platform/drive.cpp)
    const port::Temporary<files::Path> path;
    write_path(number, *path);
    struct stat info;
    return ::stat(hgn::platform::host_path(path->data(), false).c_str(), &info) == 0 ? info.st_ino : 0;
}

// ---- saving
bool save(int32_t number, const char* name) {
    const auto begin = std::chrono::steady_clock::now();
    const ino_t before = file_identity(number);
    session::save(the_menu()->level_number, GuestText(name), GuestText(file_name(number).data()));
    const ino_t after = file_identity(number);
    const std::chrono::duration<double, std::milli> time = std::chrono::steady_clock::now() - begin;
    log::debug(log::Cat::Saves, "{} {} in {:.1f} ms", file_name(number).data(), after && after != before ? "written" : "NOT written", time.count());
    return after && after != before;
}
int32_t oldest_autosave() {                       // or one that is missing or damaged
    return *std::ranges::min_element(kAutosaves, {}, [](int32_t number) {
        const game::SaveInfo info = read(number);
        const game::SaveTime& t = info.saved;
        return std::tuple(info.complete, t.year, t.month, t.day, t.hour, t.minute, t.second);
    });
}
void after_step(RunningMission* m) {
    const bool is_due = autosave_is_due(m->step, g_last_step, g_autosave_steps);
    g_last_step = m->step;
    const int32_t page = the_menu()->page;        // this step may have opened that of the statistics
    if (!is_due || page == HGMenuLevel::kWon || page == HGMenuLevel::kLost || !session::game()->alone) return;
    tell(save(oldest_autosave(), "Autosave") ? "Game saved automatically." : "The game could not be saved automatically!");
}

// ---- loading, as on the page LOAD
void begin_loading();
void stop_sounds(HGMenuLevel* m) {
    m->sounds->prevent_animation();
    sounds::stop_ambient();
}
// What a mission needs of the menu and the session while its files are read.
struct Chosen {
    int32_t mission;
    std::string level, level_path, save_path;
};
Chosen chosen_now() {
    const session::Multiplayer* const game = session::game();
    return {the_menu()->level_number, game->level_name, game->level_path, game->unknown_text};
}
void choose(HGMenuLevel* m, const Chosen& c) {
    session::Multiplayer* const game = session::game();
    session::keep(game->level_name, c.level.c_str());
    session::keep(game->level_path, c.level_path.c_str());
    session::keep(game->unknown_text, c.save_path.c_str());
    level::choose_level(m, c.mission);
}
Chosen chosen_by(const game::SaveInfo& save) {
    const std::string level = hgn::platform::to_cp1252(save.level);
    const port::Temporary<files::Path> path, folder;
    write_path(kQuickSave, *path);
    files::get_folder_name(files::kGame, folder->data());
    files::append_to_path(folder->data(), GuestText("level"), folder->data());
    files::append_to_path(folder->data(), GuestText(level), folder->data());
    return {save.mission, level, folder->data(), path->data()};
}
void load() {
    HGMenuLevel* const m = the_menu();
    if (the_engine()->level.get() != m) {         // Escape was quicker and has left the menu again
        begin_loading();
        return;
    }
    hgn::platform::stop_input();                  // until the next level begins: Escape would leave the menu in the middle of this
    stop_sounds(m);
    level::go_to_page(m, HGMenuLevel::kPlaying);
    m->curtain->force_animation();
    the_engine()->timer();
    the_engine()->timer();
    if (const game::SaveInfo save = read(kQuickSave); save.complete) {
        const Chosen before = chosen_now();
        choose(m, chosen_by(save));
        session::load(GuestText(session::game()->unknown_text));
        if (the_engine()->next_level) {
            if (const int32_t count = match::forget_orders()) log::debug(log::Cat::Saves, "{} orders of the old mission dropped", count);
            session::choose_team_pictures(save.mission);
            stop_sounds(m);
            objectives::reset(m);
            return;
        }
        choose(m, before);                        // the old mission goes on
        level::choose_crowd_colors(m);
    }
    stop_sounds(m);
    level::resume(m);
    tell("The quick save could not be loaded!");
}
// The running mission cannot be destroyed while it handles a key. So the menu comes first, as with Escape, and the task finds it there.
void begin_loading() {
    if (the_engine()->level.get() != session::level().get()) return;
    HGMenuLevel* const m = the_menu();
    session::open_page(1, 2, 49, HGMenuLevel::kObjectives);
    level::enable_bar(m, HGMenuLevel::kMissionBar, false); // until then a click has no meaning
    hgn::platform::post_task(&load);
}

// ---- keys
bool own_key(uint32_t key, bool down) {
    if (key != kF3 && key != kF5 && key != kF9) return false;
    if (!session::game()->alone) return false;
    if (!down || hgn::platform::key_repeats()) return true;
    if (key == kF5) tell(save(kQuickSave, "Quick save") ? "Game saved. (Press F9 to load it.)" : "The game could not be saved!");
    else if (read(kQuickSave).complete) begin_loading();
    else tell(file_identity(kQuickSave) ? "The quick save is damaged!" : "There is no quick save.");
    return true;
}
} // namespace

void install(bool keys, int autosave_minutes) {
    g_autosave_steps = std::max(autosave_minutes, 0) * kStepsPerMinute;
    play::running::own_key = keys ? &own_key : nullptr;
    play::running::after_step = g_autosave_steps ? &after_step : nullptr;
}
} // namespace hgn::screens::quick_save
