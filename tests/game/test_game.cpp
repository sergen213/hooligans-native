// The first part needs no game data. The second maps the user's own modules (HGN_GAME_DIR) and never starts them.
#include "game/camera.h"
#include "game/crash_guards.h"
#include "game/cursor.h"
#include "game/patch_set.h"
#include "game/scenery.h"
#include "game/viewport.h"
#include <array>
#include <cstdlib>
#include <gtest/gtest.h>
#include <utility>

using namespace hgn;
using namespace hgn::game;

TEST(PictureSize, FollowsTheShapeOfTheWindow) {
    struct Window { int w, h; };
    for (const Window w : {Window{1280, 720}, {1280, 800}, {1920, 1080}, {1920, 1200}, {2560, 1440}, {2560, 1600}, {2560, 1080}, {3440, 1440}, {3840, 1600}, {3840, 2160}, {5120, 1440}})
        for (const int height : {480, 540, 600, 720, 768, 800, 960}) {
            SCOPED_TRACE(testing::Message() << w.w << "x" << w.h << " at " << height);
            Settings s;
            s.aspect = Aspect::Wide; s.game_height = height;
            const Size p = picture_size(s, w.w, w.h);
            EXPECT_EQ(p.height, height);
            EXPECT_EQ(p.width % 8, 0);
            EXPECT_LE(p.width, kLargestPicture.width);
            const double exact = double(height) * w.w / w.h;
            EXPECT_NEAR(p.width, std::min(exact, double(kLargestPicture.width)), 4.01);
            s.aspect = Aspect::Original;
            EXPECT_NEAR(picture_size(s, w.w, w.h).width, height * 4.0 / 3.0, 4.01);
        }
}

TEST(PictureSize, NeverLeavesTheLimitsOfMenusAndLevels) {
    Settings s;
    for (const Aspect a : {Aspect::Original, Aspect::Wide}) for (const int h : {-1, 0, 479, 481, 961, 100000}) for (const int w : {0, 1, 600, 100000}) {
        s.aspect = a; s.game_height = h;
        const Size p = picture_size(s, w, 900);
        EXPECT_GE(p.width, 640); EXPECT_GE(p.height, 480); EXPECT_LE(p.width, 2120); EXPECT_LE(p.height, 960);
        EXPECT_GE(p.width * 3, p.height * 4 - 16);    // the menus are 4:3: a tall window gets bars, not a narrow picture
    }
}

TEST(PictureSize, ClassicIsTheSizeTheGameWasShippedWith) {
    Settings s;
    s.apply_classic();
    const Size p = picture_size(s, 3440, 1440);
    EXPECT_EQ(p.width, 800); EXPECT_EQ(p.height, 600);
}

TEST(Camera, ScrollSpeedScalesTheChosenSpeedAndNeverStops) {
    EXPECT_EQ(scaled_scroll(13, 100), 13);
    EXPECT_EQ(scaled_scroll(10, 250), 25);
    EXPECT_EQ(scaled_scroll(1, 10), 1);
    EXPECT_EQ(scaled_scroll(0, 300), 0);
}

TEST(Pointer, EnlargingRepeatsWholePixelsAndMovesTheHotSpotWithThem) {
    const Pointer p{{0xff0000ffu, 0, 0, 0xff00ff00u}, 2, 2, 1, 1};
    const Pointer q = enlarge(p, 3);
    ASSERT_EQ(q.width, 6); ASSERT_EQ(q.height, 6);
    for (int y = 0; y < 6; ++y) for (int x = 0; x < 6; ++x) EXPECT_EQ(q.rgba[size_t(y * 6 + x)], p.rgba[size_t(y / 3 * 2 + x / 3)]);
    EXPECT_EQ(q.hot_x / 3, 1); EXPECT_EQ(q.hot_y / 3, 1);
    const Pointer hidden = enlarge(Pointer{}, 2);
    EXPECT_TRUE(hidden.rgba.empty());
    const Pointer small = enlarge(p, 0.1);
    EXPECT_EQ(small.width, 1); EXPECT_EQ(small.hot_x, 0);
}

// ---- the user's own files ----------------------------------------------------------------------------------------
namespace {
constexpr const char* kNeeds = "needs HGN_GAME_DIR and a process of its own (ctest)";
class Original : public testing::Test {
protected:
    // Maps the engine and the program once per process: ctest starts every test in its own, a direct run gets the first only.
    static bool load(bool relocated) {
        static bool used = false;
        const char* dir = std::getenv("HGN_GAME_DIR");
        if (!dir || !*dir || std::exchange(used, true) || !guest::init_memory()) return false;
        if (relocated && !guest::alloc_pages(0x1000, false, 0x10000000)) return false;
        std::string error;
        for (const char* f : {"XIIIGame.dll", "Hooligans.exe"})
            if (!guest::load_module(std::filesystem::path(dir) / f, std::string_view(f).ends_with("dll"), error)) { ADD_FAILURE() << error; return false; }
        return true;
    }
    static std::vector<uint8_t> bytes(std::string_view module, guest::addr at, size_t n) {
        const auto* p = guest::ptr<uint8_t>(mapped(module, at));
        return {p, p + n};
    }
    static guest::addr jump_target(std::string_view module, guest::addr at) { // of an E8 or E9, in preferred addresses
        const guest::addr a = mapped(module, at);
        return at + 5 + guest::ref<uint32_t>(a + 1);
    }
    static Settings enhanced() { Settings s; s.apply_enhanced(); s.edge_scroll = false; s.scroll_speed = 200; return s; }
};
} // namespace

TEST_F(Original, EverythingInstallsWithARelocatedEngine) {
    if (!load(true)) GTEST_SKIP() << kNeeds;
    ASSERT_NE(mapped("xiiigame", 0x10000000), 0x10000000u);
    const Settings s = enhanced();
    EXPECT_TRUE(install_viewport(s));
    EXPECT_TRUE(install_camera(s));
    EXPECT_TRUE(install_cursor(s));
    EXPECT_TRUE(install_scenery(s));
    EXPECT_TRUE(install_crash_guards());
    EXPECT_EQ(jump_target("hooligans", 0x40efc5), 0x40f960u); // both still call the original's own function
    EXPECT_EQ(jump_target("hooligans", 0x40f025), 0x40f960u);
    EXPECT_EQ(bytes("hooligans", 0x480ad9, 1), std::vector<uint8_t>{0xe8});
    EXPECT_EQ(bytes("hooligans", 0x441402, 1), std::vector<uint8_t>{0xe9});
    EXPECT_EQ(bytes("hooligans", 0x498878, 1), std::vector<uint8_t>{0xe9});
    EXPECT_EQ(bytes("hooligans", 0x499410, 1), std::vector<uint8_t>{0xe9});
    EXPECT_EQ(bytes("hooligans", 0x41b946, 1), std::vector<uint8_t>{0xe8});
    EXPECT_EQ(jump_target("hooligans", 0x43fd0c), 0x446520u); // still asks the original's own picture list
    EXPECT_EQ(jump_target("xiiigame", 0x100055bc), 0x100056deu);
    EXPECT_EQ(bytes("xiiigame", 0x1000dd1d, 4), (std::vector<uint8_t>{0x85, 0xc0, 0xeb, 0x5f}));
}

TEST_F(Original, ClassicChangesNothing) {
    if (!load(false)) GTEST_SKIP() << kNeeds;
    const auto engine = bytes("xiiigame", 0x10001000, 0x2f000), program = bytes("hooligans", 0x401000, 0xb8000);
    Settings s;
    s.apply_classic();
    EXPECT_TRUE(install_viewport(s) && install_camera(s) && install_cursor(s) && install_scenery(s));
    EXPECT_EQ(bytes("xiiigame", 0x10001000, 0x2f000), engine);
    EXPECT_EQ(bytes("hooligans", 0x401000, 0xb8000), program);
}

TEST_F(Original, AnUnknownBuildIsLeftAlone) {
    if (!load(false)) GTEST_SKIP() << kNeeds;
    guest::ref<uint8_t>(0x424dba) ^= 1;                // the last place the picture size looks at
    guest::ref<uint8_t>(0x409910) ^= 1;
    guest::ref<uint8_t>(0x43fd30) ^= 1;
    guest::ref<uint8_t>(0x40f040) ^= 1;
    guest::ref<uint8_t>(mapped("xiiigame", 0x10015015)) ^= 1;
    const auto engine = bytes("xiiigame", 0x10001000, 0x2f000), program = bytes("hooligans", 0x401000, 0xb8000);
    Settings s = enhanced();
    s.edge_scroll = true;
    EXPECT_FALSE(install_viewport(s));
    EXPECT_FALSE(install_camera(s));
    EXPECT_FALSE(install_cursor(s));
    EXPECT_FALSE(install_scenery(s));
    EXPECT_FALSE(install_crash_guards());
    EXPECT_EQ(bytes("xiiigame", 0x10001000, 0x2f000), engine);
    EXPECT_EQ(bytes("hooligans", 0x401000, 0xb8000), program);
}
