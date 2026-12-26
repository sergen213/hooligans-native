// The texts of the program: the file, a program as the source, and words of ours.
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <gtest/gtest.h>
#include <set>
#include <unistd.h>
#include "fixtures.h"

using namespace fixture;
using namespace hgn::image;

namespace {
const Description& game_texts() { return kHooligans; }

class TextsFolder : public testing::Test {
protected:
    void SetUp() override { std::string t = (fs::temp_directory_path() / "hgn-texts-XXXXXX").string(); ASSERT_NE(::mkdtemp(t.data()), nullptr); dir = t; }
    void TearDown() override { fs::remove_all(dir); }
    fs::path dir;
};
} // namespace

TEST(Texts, FileRoundTrip) {
    const PlayerWords words = program_words();
    const std::string file = to_file(words);
    EXPECT_TRUE(std::ranges::all_of(file, [](char c) { return c == '\n' || (c >= ' ' && c <= '~'); })) << "every editor and encoding keeps it";
    EXPECT_TRUE(file.contains("\\xe4\\x5c ")) << file.substr(0, 200);
    EXPECT_EQ(words_of_file(game_texts(), file), words);
    std::string windows;
    for (const char c : file) windows += c == '\n' ? "\r\n" : std::string(1, c);
    EXPECT_EQ(words_of_file(game_texts(), windows), words);
}

TEST(Texts, DamagedFileIsRefusedAsAWhole) {
    const std::string file = to_file(program_words());
    for (size_t n = 0; n < file.size(); n += n + 40 < file.size() ? 37 : 1) EXPECT_FALSE(words_of_file(game_texts(), file.substr(0, n))) << n;
    const auto changed = [&](std::string_view from, std::string_view to) { std::string s = file; s.replace(s.find(from), from.size(), to); return s; };
    const size_t line = file.find('\n', 200) + 1, next = file.find('\n', line) + 1;
    EXPECT_FALSE(words_of_file(game_texts(), changed("texts 1", "texts 2"))) << "another version";
    EXPECT_FALSE(words_of_file(game_texts(), changed("\\xe4", "\\xg4")));
    EXPECT_FALSE(words_of_file(game_texts(), changed("\\xe4", "\\x00")));
    EXPECT_FALSE(words_of_file(game_texts(), changed("\\xe4", "\xe4\xe4\xe4\xe4"))) << "not ASCII";
    EXPECT_FALSE(words_of_file(game_texts(), changed("\\xe4", std::string(300, 'x')))) << "longer than its place in memory";
    EXPECT_FALSE(words_of_file(game_texts(), file.substr(0, line) + file.substr(next))) << "a line is missing";
    EXPECT_FALSE(words_of_file(game_texts(), file + "more\n"));
    EXPECT_FALSE(words_of_file(game_texts(), ""));
}

TEST(Texts, ProgramIsReadThroughItsSections) {
    EXPECT_EQ(words_of_program(game_texts(), bytes(program_file())), program_words());
    EXPECT_FALSE(words_of_program(game_texts(), bytes(program_file().substr(0, 0x8000))));
    EXPECT_FALSE(words_of_program(game_texts(), bytes("MZ")));
    std::string wild = program_file();
    patch(wild, 0x3c, 0xfffffff0, 4);
    EXPECT_FALSE(words_of_program(game_texts(), bytes(wild)));
}

TEST(Texts, OwnWordsFitAndNoCheatCanBeTyped) {
    const PlayerWords own = own_words(game_texts());
    EXPECT_EQ(words_of_file(game_texts(), to_file(own)), own) << "each fits into its place";
    std::set<std::string> teams;
    for (const PlayerTexts& t : game_texts().player_texts) {
        const std::string_view use = t.use;
        for (const auto at : t.places) {
            const std::string& text = own.at(at);
            const bool credits = use == "lines of the credits";
            EXPECT_TRUE(credits || use == "weapons" /* shown as pictures */ || !text.empty()) << use << std::hex << " " << at;
            EXPECT_TRUE(!credits || std::ranges::none_of(text, [](char c) { return c >= 'a' && c <= 'z'; })) << text << ": the font has capitals only";
            EXPECT_TRUE(use != "words of the cheats" || std::ranges::none_of(text, [](char c) { return std::isalpha(uint8_t(c)); }));
            if (use == "names of the teams") teams.insert(text);
        }
    }
    EXPECT_EQ(teams.size(), 22u);
    EXPECT_EQ(own.at(0x52f260), "TEAM 1") << "the first in the table of the program";
    EXPECT_EQ(own.at(0x52f15c), "TEAM 22");
}

TEST_F(TextsFolder, FileThenWordsOfOurs) {
    EXPECT_EQ(find_player_words(game_texts(), dir), own_words(game_texts()));
    put(dir / "Hooligans.exe", program_file());
    EXPECT_EQ(find_player_words(game_texts(), dir), own_words(game_texts())) << "only the known program is read";
    put(dir / "Program-Texts.TXT", texts_file());
    EXPECT_EQ(find_player_words(game_texts(), dir), program_words());
    put(dir / "Program-Texts.TXT", texts_file().substr(0, 1000));
    EXPECT_EQ(find_player_words(game_texts(), dir), own_words(game_texts()));
}

// Needs the user's own USA files: HGN_GAME_DIR is a folder with the program.
TEST_F(TextsFolder, RealProgram) {
    const char* const game_dir = std::getenv("HGN_GAME_DIR");
    if (!game_dir) GTEST_SKIP() << "HGN_GAME_DIR is not set";
    const std::string file = get(fs::path(game_dir) / "Hooligans.exe");
    if (hgn::installer::detail::sha256_text(file) != kReadableProgram) GTEST_SKIP() << "no program of the USA disc in HGN_GAME_DIR";
    fs::create_symlink(fs::path(game_dir) / "Hooligans.exe", dir / "Hooligans.exe");
    const auto words = words_of_program(game_texts(), bytes(file));
    ASSERT_TRUE(words);
    EXPECT_EQ(find_player_words(game_texts(), dir), *words);
    const std::string texts = to_file(*words);
    EXPECT_EQ(words_of_file(game_texts(), texts), *words);
    EXPECT_EQ(hgn::installer::detail::compare_with_known(kTextsFile, texts.size(), hgn::installer::detail::sha256_text(texts)), hgn::installer::detail::Match::Same) << "a new format needs a new digest";
}
