// Maps the user's own modules (HGN_GAME_DIR) and never starts them.
#include "compare/crash_guards.h"
#include "compare/patch_set.h"
#include "compare/patches.h"
#include <cstdlib>
#include <gtest/gtest.h>
#include <utility>

using namespace hgn;
using namespace hgn::game;

namespace {
constexpr const char* kNeeds = "needs HGN_GAME_DIR and a process of its own (ctest)";
class Original : public testing::Test {
protected:
    // Maps the engine and the program once per process: ctest starts every test in its own, a direct run gets the first only.
    static bool load(bool relocated) {
        static bool used = false;
        const char* dir = std::getenv("HGN_GAME_DIR");
        if (!dir || !*dir || std::exchange(used, true) ) return false;
        guest::use_machine_code();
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
    EXPECT_TRUE(patch_viewport(s));
    EXPECT_TRUE(patch_camera(s));
    EXPECT_TRUE(patch_cursor(s));
    EXPECT_TRUE(patch_scenery(s));
    EXPECT_TRUE(install_crash_guards());
    EXPECT_EQ(jump_target("hooligans", 0x40efc5), 0x40f960u); // both still call the original's own function
    EXPECT_EQ(jump_target("hooligans", 0x40f025), 0x40f960u);
    EXPECT_EQ(jump_target("hooligans", 0x40c5af), 0x45aed0u); // also the original's own volume and play
    EXPECT_EQ(jump_target("hooligans", 0x40c5be), 0x45a970u);
    EXPECT_EQ(bytes("hooligans", 0x441402, 1), std::vector<uint8_t>{0xe9});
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
    EXPECT_TRUE(patch_viewport(s) && patch_camera(s) && patch_cursor(s) && patch_scenery(s));
    EXPECT_EQ(bytes("xiiigame", 0x10001000, 0x2f000), engine);
    EXPECT_EQ(bytes("hooligans", 0x401000, 0xb8000), program);
}

TEST_F(Original, AnUnknownBuildIsLeftAlone) {
    if (!load(false)) GTEST_SKIP() << kNeeds;
    guest::ref<uint8_t>(0x424dba) ^= 1;                // the last place the picture size looks at
    guest::ref<uint8_t>(0x409910) ^= 1;
    guest::ref<uint8_t>(0x43fd30) ^= 1;
    guest::ref<uint8_t>(0x40f040) ^= 1;
    guest::ref<uint8_t>(mapped("xiiigame", 0x1000dd1d)) ^= 1;
    const auto engine = bytes("xiiigame", 0x10001000, 0x2f000), program = bytes("hooligans", 0x401000, 0xb8000);
    Settings s = enhanced();
    s.edge_scroll = true;
    EXPECT_FALSE(patch_viewport(s));
    EXPECT_FALSE(patch_camera(s));
    EXPECT_FALSE(patch_cursor(s));
    EXPECT_FALSE(patch_scenery(s));
    EXPECT_FALSE(install_crash_guards());
    EXPECT_EQ(bytes("xiiigame", 0x10001000, 0x2f000), engine);
    EXPECT_EQ(bytes("hooligans", 0x401000, 0xb8000), program);
}
