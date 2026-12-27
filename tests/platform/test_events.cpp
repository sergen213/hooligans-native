// The queue of events and the check of saved games, without a program around them.
#include "game/saves.h"
#include "platform/drive.h"
#include "platform/events.h"
#include "saves/synthetic.h"
#include <fstream>
#include <gtest/gtest.h>
#include <unistd.h>

namespace fs = std::filesystem;
namespace hgn::platform {
TEST(EventQueue, ARepetitionStaysOneWhenTheKeyIsUpAlready) {
    constexpr uint32_t kF5 = 0x74;
    post_key(kF5, 0x3f, false, true, false);
    post_key(kF5, 0x3f, false, true, true);
    post_key(kF5, 0x3f, false, false, false);     // the game has not yet seen the repetition
    post_key(kF5, 0x3f, false, true, false);
    std::vector<bool> repeats;
    for (Event e; next_event(e);) if (e.type == Event::Type::KeyDown) repeats.push_back(key_repeats());
    EXPECT_EQ(repeats, (std::vector{false, true, false}));
    post_key(kF5, 0x3f, false, false, false);
    for (Event e; next_event(e);) {}
}
TEST(Drive, OnlySoundSavesAreRead) {
    const fs::path root = fs::temp_directory_path() / ("hgn-drive-" + std::to_string(::getpid()));
    fs::create_directories(root / "save");
    fs::create_directories(root / "game");
    const auto put = [&](const char* name, const std::string& data) { std::ofstream(root / name, std::ios::binary) << data; };
    put("save/Save000000.x13", game::test::save());
    put("save/Save000001.x13", game::test::save(std::string(260, 'a')));
    put("save/Save000002.x13", "");
    put("Profiles", "nonsense");
    put("save/Save000000.x13.bak", game::test::save());
    put("save/Save000003.txt", "no save");
    set_folders({root / "game", root});
    set_commit_check(&game::check_commit);
    EXPECT_TRUE(DriveFile::open("save\\Save000000.x13", Access::Read, false));
    EXPECT_FALSE(DriveFile::open("SAVE\\SAVE000001.X13", Access::Read, false));
    EXPECT_FALSE(DriveFile::open("save\\Save000002.x13", Access::Read, false));
    EXPECT_TRUE(DriveFile::open("Profiles", Access::Read, false)); // else the game would begin a new list of players and lose the old one
    EXPECT_EQ(list_folder("Save\\*.*"), (std::vector<std::string>{".", "..", "Save000000.x13", "Save000001.x13", "Save000002.x13"}));
    set_commit_check(nullptr);
    set_folders({});
    fs::remove_all(root);
}
} // namespace hgn::platform
