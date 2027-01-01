// Synthetic saves and profiles; nothing here comes from the game. HGN_GAME_DIR adds a check of the real level files,
// HGN_SAVE_DIR (a save root) one of real saves.
#include "saves/synthetic.h"
#include <cstdlib>
#include <fstream>
#include <gtest/gtest.h>
#include <map>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace hgn::game;
using namespace hgn::game::test;
namespace {
std::string read(const fs::path& p) { std::ifstream in(p, std::ios::binary); return {std::istreambuf_iterator<char>(in), {}}; }

struct Saves : testing::Test {
    fs::path dir = fs::temp_directory_path() / ("hgn-saves-" + std::to_string(::getpid()));
    void SetUp() override { fs::remove_all(dir); fs::create_directories(dir); }
    void TearDown() override { fs::remove_all(dir); }
    fs::path put(const fs::path& rel, const std::string& data) {
        fs::create_directories((dir / rel).parent_path());
        std::ofstream(dir / rel, std::ios::binary) << data;
        return dir / rel;
    }
    std::map<std::string, std::string> tree(const fs::path& rel) {
        std::map<std::string, std::string> out;
        for (const auto& e : fs::recursive_directory_iterator(dir / rel)) if (e.is_regular_file()) out[fs::relative(e.path(), dir / rel)] = read(e.path());
        return out;
    }
};

TEST_F(Saves, ReadsTheHeading) {
    const SaveInfo s = read_save(put("save/Save002017.x13", save()));
    EXPECT_TRUE(s.complete) << s.problem;
    EXPECT_EQ(s.profile, 2);
    EXPECT_EQ(s.number, 17);
    EXPECT_EQ(s.level, "Level4");
    EXPECT_EQ(s.title, "Test \xc3\xa9");
    EXPECT_EQ(s.mission, 3);
    EXPECT_EQ(s.camera_x, 1200);
    EXPECT_EQ(s.camera_y, -35);
    EXPECT_EQ(s.saved.year, 2002);
    EXPECT_EQ(s.saved.hour, 21);
    EXPECT_EQ(s.saved.second, 59);
    EXPECT_EQ(s.version, (std::array{1, 6, 0, 6}));
}

TEST_F(Saves, AcceptsTheNamesOfTheGameOnly) {
    EXPECT_EQ(read_save(put("save0.x13", save())).profile, -1);
    EXPECT_EQ(read_save(put("Save00a001.x13", save())).number, -1);
    EXPECT_EQ(read_save(put("SAVE001002.X13", save())).number, 2);
}

TEST_F(Saves, EveryCutIsNoticed) {
    const std::string whole = save();
    for (size_t n = 0; n < whole.size(); ++n) {
        std::string why;
        ASSERT_FALSE(save_complete(put("cut.x13", whole.substr(0, n)), why)) << n;
        ASSERT_FALSE(why.empty()) << n;
    }
}

// In a match for several players the game writes no level name.
TEST_F(Saves, AcceptsAnEmptyLevelName) {
    const auto head = heading();
    const auto s = read_save(put("m.x13", pack({{"logix", object("CLogic")}, {"MasterMind", object("HBMasterMind")}, {"save", head.substr(6)}})));
    EXPECT_TRUE(s.complete) << s.problem;
    EXPECT_TRUE(s.level.empty());
}

TEST_F(Saves, FindsDamage) {
    std::string why;
    EXPECT_FALSE(save_complete(dir / "missing.x13", why));
    // The state of a file whose writer was killed before the directory was written.
    EXPECT_FALSE(save_complete(put("a.x13", "PACK" + le32(12) + le32(0) + std::string(500, 'x')), why));
    EXPECT_NE(why.find("unfinished"), why.npos);
    EXPECT_FALSE(save_complete(put("b.x13", pack({{"save", heading()}, {"logix", object("CLogic")}})), why));
    EXPECT_NE(why.find("MasterMind"), why.npos);
    std::string overlap = save();
    overlap.replace(overlap.size() - 64 * 2 + 56, 4, le32(13)); // the second entry starts inside the first
    EXPECT_FALSE(save_complete(put("c.x13", overlap), why));
    EXPECT_FALSE(save_complete(put("d.x13", pack({{"logix", "zeros"}, {"MasterMind", object("HBMasterMind")}, {"save", heading()}})), why));
    std::string date = heading();
    date[date.size() - 8] = 13;
    EXPECT_FALSE(save_complete(put("e.x13", pack({{"logix", object("CLogic")}, {"MasterMind", object("HBMasterMind")}, {"save", date}})), why));
    EXPECT_NE(why.find("date"), why.npos);
}

// The game reads each text into 260 bytes.
TEST_F(Saves, RefusesTextsWithoutRoom) {
    const auto complete = [&](const std::string& level, const std::string& title, const std::string& place = "1 2", uint32_t mission = 3) {
        const std::string head = level + "\r\n" + be32(mission) + title + "\r\n" + place + "\r\n" + heading().substr(heading().size() - 10);
        std::string why;
        const bool good = save_complete(put("x.x13", pack({{"logix", object("CLogic")}, {"MasterMind", object("HBMasterMind")}, {"save", head}})), why);
        EXPECT_EQ(good, why.empty());
        return good;
    };
    EXPECT_TRUE(complete("Level4", ""));
    EXPECT_TRUE(complete("Level4", std::string(259, 'a')));
    EXPECT_FALSE(complete("Level4", std::string(260, 'a')));
    EXPECT_FALSE(complete("Level4", std::string(100000, 'a')));
    EXPECT_TRUE(complete(std::string(259, 'a'), "t"));
    EXPECT_FALSE(complete(std::string(260, 'a'), "t"));
    EXPECT_FALSE(complete("Level4", "t", "1 " + std::string(260, '2')));
    EXPECT_FALSE(complete("Level4", "a\nb"));     // the game would read the rest as the place, and what follows as a text without an end
    EXPECT_FALSE(complete("Level4", std::string("a\0b", 3)));
    EXPECT_FALSE(complete("Lev\rel4", "t"));
    EXPECT_TRUE(complete("Level11", "t", "1 2", 10));
    EXPECT_FALSE(complete("Level12", "t", "1 2", 11));
    EXPECT_FALSE(complete("Level4", "t", "1 2", 0xffffffff));
}
TEST_F(Saves, RefusesHeadingsWithoutAnEnd) {
    std::string why;
    for (const std::string& head : {std::string(), std::string("Level4"), std::string("Level4\r\n"), "Level4\r\n" + be32(3) + "title", "Level4\r\n" + be32(3) + std::string(5000, 'a')})
        EXPECT_FALSE(save_complete(put("x.x13", pack({{"logix", object("CLogic")}, {"MasterMind", object("HBMasterMind")}, {"save", head}})), why)) << head.size();
    EXPECT_FALSE(save_complete(put("empty.x13", ""), why));
}

TEST_F(Saves, CommitCheckLooksAtSavesAndProfilesOnly) {
    std::string why;
    const auto good = put("t", save()), bad = put("u", "PACK"), players = put("v", profiles({profile("ONE", 0)}));
    EXPECT_TRUE(check_commit("Save\\Save000000.x13", good, why));
    EXPECT_FALSE(check_commit("save\\save0.X13", bad, why));
    EXPECT_TRUE(check_commit("save\\notes.txt", bad, why));
    EXPECT_TRUE(check_commit("XIIIHooligans.ini", bad, why));
    EXPECT_TRUE(check_commit("Profiles", players, why));
    EXPECT_FALSE(check_commit("profiles", bad, why));
}

TEST_F(Saves, ReadsProfiles) {
    std::string why;
    const auto p = read_profiles(put("Profiles", profiles({profile("ONE", 0), profile("TWO", 10, le32(0x0100007f) + le32(5))}, 1)), why);
    ASSERT_TRUE(p) << why;
    ASSERT_EQ(p->players.size(), 2u);
    EXPECT_EQ(p->players[1].name, "TWO");
    EXPECT_EQ(p->players[1].club, "Club");
    EXPECT_EQ(p->players[1].unlocked_mission, 10);
    EXPECT_EQ(p->current, 1);
    const std::string whole = profiles({profile("ONE", 0)});
    for (size_t n = 0; n < whole.size(); ++n) ASSERT_FALSE(read_profiles(put("cut", whole.substr(0, n)), why)) << n;
    EXPECT_FALSE(read_profiles(put("huge", object("XIIIList", 4, 0) + kBase + be32(0xffffffff)), why));
}

TEST_F(Saves, ListsNewestFirstWithDamagedOnes) {
    put("root/SAVE/Save000000.x13", save("first"));
    put("root/SAVE/Save000001.x13", save("later", 0, {2003, 1, 2, 3, 4, 5}));
    put("root/SAVE/Save000002.x13", "PACK");
    put("root/SAVE/Save000001.x13.bak", save());
    const auto list = list_saves(dir / "root");
    ASSERT_EQ(list.size(), 3u);
    EXPECT_EQ(list[0].title, "later");
    EXPECT_FALSE(list[2].complete);
    EXPECT_TRUE(list_saves(dir / "nowhere").empty());
}

TEST_F(Saves, StartingWithWindowsSaveFoldersKeepsSavesVisibleAndBackedUp) {
    for (const char* spelling : {"SAVE", "Save", "save"}) {
        const fs::path root = dir / spelling;
        put(root / "Profiles", profiles({profile("ONE", 1)}));
        const auto original = put(root / spelling / "Save000000.x13", save("before startup"));
        std::error_code ec;
        EXPECT_EQ(ensure_save_folder(root, ec), original.parent_path());
        ASSERT_FALSE(ec) << ec.message();
        const auto saves = list_saves(root);
        ASSERT_EQ(saves.size(), 1u);
        EXPECT_EQ(saves.front().title, "before startup");
        const auto backup = backup_saves(root, dir / "backups", spelling);
        ASSERT_TRUE(backup.ok) << backup.detail;
        EXPECT_EQ(read(backup.folder / "save" / original.filename()), read(original));
    }
}

TEST_F(Saves, SaveFolderIsCreatedOnlyIfAbsent) {
    std::error_code ec;
    EXPECT_TRUE(fs::is_directory(ensure_save_folder(dir / "fresh", ec)));
    ASSERT_FALSE(ec);
    put("other/Save", "not a directory");
    ensure_save_folder(dir / "other", ec);
    EXPECT_TRUE(ec);
    EXPECT_FALSE(fs::exists(dir / "other/save"));
    EXPECT_EQ(read(dir / "other/Save"), "not a directory");
}

TEST_F(Saves, BackupCopiesTheSet) {
    EXPECT_TRUE(backup_saves(dir / "none", dir / "b").nothing);
    put("root/Profiles", profiles({profile("ONE", 1)}));
    put("root/save/Save000000.x13", save());
    put("root/XIIIHooligans.ini", "settings");
    const auto before = tree("root");
    const auto r = backup_saves(dir / "root", dir / "b", "-x");
    ASSERT_TRUE(r.ok) << r.detail;
    EXPECT_EQ(r.saves, 1);
    EXPECT_EQ(tree("root"), before);
    EXPECT_EQ(read(r.folder / "Profiles"), before.at("Profiles"));
    EXPECT_EQ(read(r.folder / "save/Save000000.x13"), save());
    EXPECT_FALSE(fs::exists(r.folder / "XIIIHooligans.ini"));
}

TEST_F(Saves, ImportReplacesTheSetAndNothingElse) {
    put("old/PROFILES", profiles({profile("OLD", 7), profile("SON", 2)}));
    put("old/Save/Save000000.x13", save("imported"));
    put("old/Save/Save001000.x13", save("son"));
    put("old/Save/Save000001.x13", "PACK damaged");
    put("root/Profiles", profiles({profile("NEW", 0)}));
    put("root/save/Save000000.x13", save("mine"));
    put("root/save/Save000005.x13", save("mine too"));
    put("root/XIIIHooligans.ini", "settings");
    put("root/.lock", "");
    const auto source = tree("old"), present = tree("root");
    const auto r = import_saves(dir / "old", dir / "root", dir / "backups");
    ASSERT_TRUE(r.ok) << r.detail;
    EXPECT_EQ(r.saves, 2);
    EXPECT_EQ(r.profiles, 2);
    ASSERT_EQ(r.damaged.size(), 1u);
    EXPECT_EQ(tree("old"), source);
    const auto now = tree("root");
    EXPECT_EQ(now.size(), 5u);
    EXPECT_EQ(now.at("save/Save000000.x13"), save("imported"));
    EXPECT_EQ(now.at("save/Save001000.x13"), save("son"));
    EXPECT_EQ(now.at("XIIIHooligans.ini"), "settings");
    // The backup restores the former state through the same function.
    ASSERT_FALSE(r.backup.empty());
    ASSERT_TRUE(import_saves(r.backup, dir / "root", dir / "backups2").ok);
    EXPECT_EQ(tree("root"), present);
}

TEST_F(Saves, ImportRefusesWithoutChange) {
    put("root/Profiles", profiles({profile("NEW", 0)}));
    put("root/save/Save000000.x13", save("mine"));
    put("a/save/Save000000.x13", save());
    put("b/Profiles", "XIII nonsense");
    put("root/save/inner/Profiles", profiles({profile("X", 0)}));
    const auto before = tree("root");
    for (const fs::path& from : {dir / "a", dir / "b", dir / "empty", dir / "root", dir / "root/save/inner"}) {
        const auto r = import_saves(from, dir / "root", dir / "backups");
        EXPECT_FALSE(r.ok) << from;
        EXPECT_FALSE(r.detail.empty()) << from;
        EXPECT_EQ(tree("root"), before) << from;
    }
    EXPECT_FALSE(fs::exists(dir / "backups"));
}

TEST_F(Saves, ImportIntoAnEmptyRoot) {
    put("old/Profiles", profiles({profile("OLD", 7)}));
    const auto r = import_saves(dir / "old", dir / "fresh", dir / "backups");
    ASSERT_TRUE(r.ok) << r.detail;
    EXPECT_TRUE(r.backup.empty());
    EXPECT_EQ(tree("fresh").size(), 1u);
}

// A level file has the same container but is not a save.
TEST(SavesWithGame, LevelFilesAreNotSaves) {
    const char* game = std::getenv("HGN_GAME_DIR");
    if (!game) GTEST_SKIP() << "HGN_GAME_DIR is not set";
    int seen = 0;
    for (const auto& e : fs::recursive_directory_iterator(game)) {
        std::string ext = e.path().extension().string();
        for (char& c : ext) c = char(std::tolower(c));
        if (!e.is_regular_file() || ext != ".x13") continue;
        std::string why;
        EXPECT_FALSE(save_complete(e.path(), why)) << e.path();
        EXPECT_EQ(why, "the part \"save\" is missing") << e.path();
        ++seen;
    }
    EXPECT_GE(seen, 13);
}

TEST(SavesWithGame, RealSavesAreComplete) {
    const char* root = std::getenv("HGN_SAVE_DIR");
    if (!root) GTEST_SKIP() << "HGN_SAVE_DIR is not set";
    const auto list = list_saves(root);
    if (list.empty()) GTEST_SKIP() << "no saves there";
    for (const auto& s : list) EXPECT_TRUE(s.complete) << s.file << ": " << s.problem;
    std::string why;
    if (const auto p = profiles_file(root)) { EXPECT_TRUE(read_profiles(*p, why)) << why; }
}
} // namespace
