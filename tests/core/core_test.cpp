#include <clocale>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <gtest/gtest.h>
#include <iterator>
#include <stdexcept>
#include <tuple>
#include "core/atomic_file.h"
#include "core/config.h"
#include "core/log.h"
#include "core/paths.h"

namespace fs = std::filesystem;
using namespace hgn;

namespace {
class Core : public testing::Test {
protected:
    void SetUp() override {
        std::string t = (fs::temp_directory_path() / "hgn-core-ğüß XXXXXX").string();
        ASSERT_NE(::mkdtemp(t.data()), nullptr);
        dir = t;
    }
    void TearDown() override { fs::remove_all(dir); }
    static void put(const fs::path& p, std::string_view s) { fs::create_directories(p.parent_path()); std::ofstream(p, std::ios::binary) << s; }
    static std::string get(const fs::path& p) { std::ifstream in(p, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }
    fs::path dir;
};
} // namespace

TEST(Unwind, OnlyTheOperationLeftByAnExceptionIsLogged) {
    testing::internal::CaptureStderr();
    {
        const LogOnUnwind outer("running the session");
        try {
            const LogOnUnwind inner("reading the save", "season.x13");
            throw std::runtime_error("read failed");
        } catch (const std::runtime_error& error) {
            EXPECT_STREQ(error.what(), "read failed");
        }
    }
    const auto text = testing::internal::GetCapturedStderr();
    EXPECT_NE(text.find("reading the save: season.x13"), std::string::npos);
    EXPECT_EQ(text.find("running the session"), std::string::npos);
}

TEST_F(Core, ResolveIgnoresAsciiCaseAndSlashStyle) {
    put(dir / "Levels/Level1.x13", "x");
    EXPECT_EQ(resolve_nocase(dir, "levels\\LEVEL1.X13"), dir / "Levels/Level1.x13");
    EXPECT_EQ(resolve_nocase(dir, "./LEVELS//level1.x13"), dir / "Levels/Level1.x13");
    EXPECT_EQ(resolve_nocase(dir, "levels\\new.x13"), std::nullopt);
    EXPECT_EQ(resolve_nocase(dir, "levels\\New.x13", true), dir / "Levels/New.x13");
    EXPECT_EQ(resolve_nocase(dir, "nowhere\\new.x13", true), std::nullopt);
}
TEST_F(Core, ResolveRejectsEscapes) {
    put(dir / "in/a", "x");
    put(dir / "b", "x");
    for (const char* p : {"..\\b", "a\\..\\..\\b", "/etc/passwd", "\\b", "C:\\b", "C:b", "a:stream"}) EXPECT_EQ(resolve_nocase(dir / "in", p, true), std::nullopt) << p;
}
// strcasecmp() treats 'I' and 'i' as different letters once an application called setlocale() in Turkey.
TEST_F(Core, ResolveIsIndependentOfTurkishLocale) {
    put(dir / "MPlevels/MPLEVEL1.X13", "x");
    if (!std::setlocale(LC_ALL, "tr_TR.UTF-8")) GTEST_SKIP() << "tr_TR.UTF-8 is not installed";
    const auto found = resolve_nocase(dir, "mplevels\\mplevel1.x13");
    std::setlocale(LC_ALL, "C");
    EXPECT_EQ(found, dir / "MPlevels/MPLEVEL1.X13");
}
TEST_F(Core, PathsIgnoreRelativeXdgVariables) {
    ::setenv("HOME", "/home/someone", 1);
    ::setenv("XDG_DATA_HOME", "relative", 1);
    ::setenv("XDG_CONFIG_HOME", "/etc/xdg-test", 1);
    const Paths p = Paths::from_environment();
    EXPECT_EQ(p.data, "/home/someone/.local/share/hooligans-native");
    EXPECT_EQ(p.config_file(), "/etc/xdg-test/hooligans-native/config.ini");
}
TEST_F(Core, SettingsRoundTripKeepsUnknownKeys) {
    const fs::path file = dir / "sub/config.ini";
    put(file, "[future]\noption = 7\nbroken line\n[launcher]\nlanguage = de\n");
    Settings s = Settings::load(file);
    EXPECT_EQ(s.launcher_language, "de");
    s.game_dir = "/oyunlar/Türkçe klasör/Größe = 1";
    s.mouse_sensitivity = 1.25;
    s.window_mode = WindowMode::Fullscreen;
    ASSERT_TRUE(s.save(file));
    const Settings again = Settings::load(file);
    EXPECT_EQ(again.game_dir, s.game_dir);
    EXPECT_EQ(again.mouse_sensitivity, 1.25);
    EXPECT_EQ(again.window_mode, WindowMode::Fullscreen);
    IniFile ini;
    ini.load(file);
    EXPECT_EQ(ini.get("future.option"), "7");
    EXPECT_EQ(std::distance(fs::directory_iterator(file.parent_path()), {}), 1);
}
// Profiles change how the game is shown and nothing else, and Classic is what a new user gets.
TEST_F(Core, ProfilesLeaveOtherSettingsAlone) {
    Settings s;
    s.game_dir = "/game"; s.save_dir = "/saves"; s.music_volume = 40; s.fps_limit = 90; s.window_mode = WindowMode::Windowed; s.confine_cursor = false;
    const auto others = [](const Settings& v) { return std::tuple(v.game_dir, v.save_dir, v.music_volume, v.fps_limit, v.window_mode, v.confine_cursor, v.edge_scroll, v.scroll_speed); };
    const auto before = others(s);
    s.apply_enhanced();
    EXPECT_EQ(others(s), before);
    EXPECT_EQ(s.aspect, Aspect::Wide);
    s.apply_classic();
    EXPECT_EQ(others(s), before);
    const Settings fresh;
    const auto look = [](const Settings& v) { return std::tuple(v.aspect, v.game_height, v.filter, v.cursor, v.repair_scenery, v.smooth_scroll, v.cast_shadows, v.tutorial_hint, v.smooth_movement, v.health_bars, v.action_names, v.quick_save, v.autosave_minutes, v.speed_keys, v.wheel_zoom, v.easy_selection); };
    EXPECT_EQ(look(s), look(fresh));
}
// Older files do not have these settings: whoever chose the hardware pointer gets them, Classic stays as it was, and a choice counts.
TEST_F(Core, ImprovementsForOlderFiles) {
    const auto of = [&](const char* text) {
        put(dir / "s.ini", text);
        const Settings s = Settings::load(dir / "s.ini");
        EXPECT_EQ(std::tuple(s.smooth_movement, s.action_names, s.speed_keys, s.wheel_zoom, s.easy_selection), std::tuple(s.health_bars, s.health_bars, s.health_bars, s.health_bars, s.health_bars));
        return std::tuple(s.smooth_scroll, s.cast_shadows, s.tutorial_hint, s.quick_save, s.health_bars, s.autosave_minutes);
    };
    EXPECT_EQ(of("[input]\ncursor = native\n"), std::tuple(true, true, true, true, true, 5));
    EXPECT_EQ(of("[input]\ncursor = original\n"), std::tuple(false, false, false, false, false, 0));
    EXPECT_EQ(of(""), std::tuple(false, false, false, false, false, 0));
    EXPECT_EQ(of("[input]\ncursor = native\nsmooth_scroll = false\n[display]\ncast_shadows = false\n[gameplay]\nautosave_minutes = 0\n"), std::tuple(false, false, true, true, true, 0));
    EXPECT_EQ(of("[gameplay]\ntutorial_hint = true\n"), std::tuple(false, false, true, false, false, 0));
}
TEST_F(Core, SettingsKeepDefaultsForGarbage) {
    put(dir / "c.ini", "[input]\nmouse_sensitivity = nan\n[display]\nvsync = maybe\nfps_limit = 99999\ngame_height = 1\nwidth = 12x\nrenderer = metal\n");
    const Settings s = Settings::load(dir / "c.ini");
    EXPECT_EQ(s.mouse_sensitivity, 1.0);
    EXPECT_TRUE(s.vsync);
    EXPECT_EQ(s.fps_limit, 1000);
    EXPECT_EQ(s.game_height, 480);
    EXPECT_EQ(s.width, 0);
    EXPECT_EQ(s.renderer, Backend::Auto);
}
TEST_F(Core, AtomicWriteFollowsSymlinkAndKeepsOldFileOnFailure) {
    put(dir / "dotfiles/config.ini", "old");
    fs::create_symlink("dotfiles/config.ini", dir / "link.ini");
    ASSERT_TRUE(write_file_atomic(dir / "link.ini", "new"));
    EXPECT_TRUE(fs::is_symlink(dir / "link.ini"));
    EXPECT_EQ(get(dir / "dotfiles/config.ini"), "new");
    fs::create_directories(dir / "occupied/x");
    EXPECT_FALSE(write_file_atomic(dir / "occupied", "data"));
    EXPECT_TRUE(fs::exists(dir / "occupied/x"));
    EXPECT_EQ(std::distance(fs::directory_iterator(dir), {}), 3);
}
