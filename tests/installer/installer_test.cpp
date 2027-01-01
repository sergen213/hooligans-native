// Import, supplement, repair and management, on synthetic media.
#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <gtest/gtest.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
#include "core/config.h"
#include "fixtures.h"
#include "installer/cli.h"

using namespace fixture;

namespace {
bool lacks(const std::vector<MissingResource>& all, Resource r, bool placeholder = false) {
    return std::ranges::any_of(all, [&](const MissingResource& m) { return m.resource == r && m.placeholder == placeholder; });
}

class Installer : public testing::Test {
protected:
    void SetUp() override {
        // Spaces and every alphabet the specification names.
        std::string t = (fs::temp_directory_path() / "hgn Żółć ěšč ığşİ Straße Игра XXXXXX").string();
        ASSERT_NE(::mkdtemp(t.data()), nullptr);
        dir = t;
        ::setenv("HOME", (dir / "home").c_str(), 1);
        ::setenv("XDG_DATA_HOME", (dir / "home/data").c_str(), 1);
        ::setenv("XDG_CONFIG_HOME", (dir / "home/config").c_str(), 1);
        ::setenv("XDG_STATE_HOME", (dir / "home/state").c_str(), 1);
        paths = Paths::from_environment();
    }
    void TearDown() override {
        detail::free_bytes_override = {};
        std::error_code ec;
        for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
            if (it->is_directory() && !it->is_symlink()) fs::permissions(it->path(), fs::perms::owner_all, fs::perm_options::add, ec);
        fs::remove_all(dir);
    }

    static Files installed(Kind k) {
        Files f = game(k);
        if (k == Kind::Eu) f.erase("Manual/Images/logo.gif");
        return f;
    }
    static Files with_music(Files f, Kind k) {
        for (const auto& [n, pcm] : music(k)) f["music/track0" + std::to_string(n) + ".wav"] = wav(pcm);
        return f;
    }
    static std::string iso(Kind k) { return make_iso(disc(installed(k)), k == Kind::Usa ? kUsaDate : kEuDate); }
    // One file per track like the real dumps, with the pregap of track 2 in its file.
    fs::path write_disc(const fs::path& at, Kind k = Kind::Usa) {
        put(at / "Game (Track 1).bin", raw_sectors(iso(k)));
        put(at / "Game (Track 2).bin", std::string(150 * kFrame, '\0') + music(k).at(2));
        put(at / "Game (Track 3).bin", music(k).at(3));
        put(at / "Game.cue", "FILE \"Game (Track 1).bin\" BINARY\r\n  TRACK 01 MODE1/2352\r\n    INDEX 01 00:00:00\r\n"
                             "FILE \"Game (Track 2).bin\" BINARY\r\n  TRACK 02 AUDIO\r\n    INDEX 00 00:00:00\r\n    INDEX 01 00:02:00\r\n"
                             "FILE \"Game (Track 3).bin\" BINARY\r\n  TRACK 03 AUDIO\r\n    INDEX 01 00:00:00\r\n");
        return at / "Game.cue";
    }
    // What the RIP version looks like: cracked program, emptied films, data with parts blanked out, foreign tools.
    static Files rip() {
        Files f = game(Kind::Eu);
        f.erase("Manual/Images/logo.gif");
        f["Hooligans.exe"] = kCracked;
        f["introlvl1.m13"] = "stand-in";
        f["hooligans.x13"].replace(1000, 50'000, std::string(50'000, '\0'));
        f["inject.exe"] = "tool";
        f["Setup.bat"] = "tool";
        f["save/save0.x13"] = "somebody's save";
        return f;
    }
    // An installation as version 0.1.0 made it: all program files, no file with texts.
    fs::path old_import(const std::string& name = "usa") {
        const Files files = game(Kind::Usa);
        const fs::path at = paths.installs() / name;
        write_folder(at, files);
        detail::Manifest m{name, "2026-12-24T00:00:00Z", "0.1.0", {"usa", "old label", "ISO image", detail::sha256_text(program_file()), true, Program::Readable, false}, {{"ISO image", (dir / "usa.iso").string(), "usa", 1}}, {}};
        for (const auto& [path, data] : files) m.files.push_back({path, data.size(), detail::sha256_text(data)});
        put(at / "manifest.json", detail::to_json(m));
        return at;
    }
    static void write_folder(const fs::path& at, const Files& files) { for (const auto& [name, content] : files) put(at / name, content); }

    Result import(const fs::path& media, std::vector<fs::path> supplements = {}, bool replace = false, const ProgressFn& progress = {}) {
        return import_media(paths, {media, {}, std::move(supplements), replace}, progress, cancel);
    }
    static Files content(const fs::path& at) {
        Files out;
        for (const auto& e : fs::recursive_directory_iterator(at))
            if (e.is_regular_file() && e.path().filename() != "manifest.json") out[e.path().lexically_relative(at).string()] = get(e.path());
        return out;
    }
    static size_t count(const fs::path& p) { std::error_code ec; return size_t(std::distance(fs::directory_iterator(p, ec), {})); }
    static int cli(std::vector<std::string> args) {
        testing::internal::CaptureStdout();
        testing::internal::CaptureStderr();
        const int code = run_cli(args).value_or(-1);
        testing::internal::GetCapturedStdout();
        testing::internal::GetCapturedStderr();
        return code;
    }

    const Originals originals;
    fs::path dir;
    Paths paths;
    std::atomic<bool> cancel{false};
};
} // namespace

// ---- detection and import of every kind of medium ----------------------------------------------------------------
TEST_F(Installer, CueWithOneFilePerTrack) {
    const fs::path cue = write_disc(dir / "dump");
    const MediaInfo info = inspect(cue);
    EXPECT_EQ(info.code, Error::None) << info.error;
    EXPECT_EQ(info.kind, MediaKind::CueSheet);
    EXPECT_EQ(info.edition, "usa");
    EXPECT_EQ(info.program, Program::Readable);
    EXPECT_TRUE(info.original_texts);
    EXPECT_EQ(info.audio_tracks, 2);
    EXPECT_TRUE(info.missing.empty());

    const Result r = import(cue);
    ASSERT_TRUE(r) << r.message;
    EXPECT_EQ(r.installation->game_dir, fs::canonical(paths.installs()) / "usa");
    EXPECT_TRUE(r.installation->version.supported);
    EXPECT_TRUE(r.installation->missing.empty());
    EXPECT_TRUE(r.installation->version.original_texts);
    EXPECT_EQ(r.installation->version.exe_sha256, detail::sha256_text(program_file())) << "the record says where it came from";
    EXPECT_EQ(content(r.installation->game_dir), with_music(imported(Kind::Usa), Kind::Usa)) << "no program file, but its texts";
    EXPECT_TRUE(validate(r.installation->game_dir, true).complete);
}

TEST_F(Installer, CueWithOneFileForAllTracks) {
    const std::string data = raw_sectors(iso(Kind::Usa));
    put(dir / "one.BIN", data + std::string(150 * kFrame, '\0') + music(Kind::Usa).at(2) + music(Kind::Usa).at(3));
    const size_t a = data.size() / kFrame, b = a + 150 + music(Kind::Usa).at(2).size() / kFrame;
    put(dir / "one.cue", "FILE \"C:\\Rips\\ONE.bin\" BINARY\nTRACK 01 MODE1/2352\nINDEX 01 00:00:00\nTRACK 02 AUDIO\nINDEX 00 " + msf(a) + "\nINDEX 01 " + msf(a + 150) + "\nTRACK 03 AUDIO\nINDEX 01 " + msf(b) + "\n");
    const Result r = import(dir / "one.cue");
    ASSERT_TRUE(r) << r.message;
    EXPECT_EQ(content(r.installation->game_dir), with_music(imported(Kind::Usa), Kind::Usa));
}

TEST_F(Installer, CueVariants) {
    // MODE1/2048 data, big-endian and WAV tracks, a relative folder and another case.
    std::string big = music(Kind::Usa).at(2);
    for (size_t i = 0; i < big.size(); i += 2) std::swap(big[i], big[i + 1]);
    put(dir / "x/Tracks/DATA.ISO", iso(Kind::Usa));
    put(dir / "x/Tracks/two.raw", big);
    put(dir / "x/Tracks/three.wav", wav(music(Kind::Usa).at(3)));
    put(dir / "x/disc.cue", "FILE \"tracks/data.iso\" BINARY\nTRACK 01 MODE1/2048\nINDEX 01 00:00:00\nFILE \"tracks/TWO.raw\" MOTOROLA\nTRACK 02 AUDIO\nINDEX 01 00:00:00\nFILE \"tracks/three.wav\" WAVE\nTRACK 03 AUDIO\nINDEX 01 00:00:00\n");
    const Result r = import(dir / "x/disc.cue");
    ASSERT_TRUE(r) << r.message;
    EXPECT_EQ(content(r.installation->game_dir), with_music(imported(Kind::Usa), Kind::Usa));
}

TEST_F(Installer, MissingAudioFilesAreReportedAndLeaveTheMusicOut) {
    const fs::path cue = write_disc(dir / "dump");
    fs::remove(dir / "dump/Game (Track 3).bin");
    const MediaInfo info = inspect(cue);
    EXPECT_EQ(info.code, Error::None);
    EXPECT_EQ(info.missing_companions, std::vector<std::string>{"Game (Track 3).bin"});
    const Result r = import(cue);
    ASSERT_TRUE(r) << r.message;
    ASSERT_EQ(r.installation->missing.size(), 1u);
    EXPECT_EQ(r.installation->missing[0].files, std::vector<std::string>{"music/track03.wav"});
    EXPECT_TRUE(r.message.contains("NOT complete")) << r.message;
    EXPECT_FALSE(validate(r.installation->game_dir, true).complete);
}

TEST_F(Installer, MissingDataFileIsAnError) {
    const fs::path cue = write_disc(dir / "dump");
    fs::remove(dir / "dump/Game (Track 1).bin");
    const MediaInfo info = inspect(cue);
    EXPECT_EQ(info.code, Error::MissingCompanion);
    EXPECT_TRUE(info.error.contains("Game (Track 1).bin"));
    EXPECT_EQ(import(cue).error, Error::MissingCompanion);
    EXPECT_FALSE(fs::exists(paths.installs()));
}

TEST_F(Installer, IsoUnderAnyName) {
    for (const auto& [name, data] : {std::pair("a/disc.iso", iso(Kind::Usa)), std::pair("b/disc.img", iso(Kind::Usa)), std::pair("c/really raw.iso", raw_sectors(iso(Kind::Usa)))}) {
        put(dir / name, data);
        const MediaInfo info = inspect(dir / name);
        EXPECT_EQ(info.kind, MediaKind::IsoImage) << name;
        EXPECT_EQ(info.edition, "usa") << name;
        EXPECT_TRUE(lacks(info.missing, Resource::Music)) << "an ISO image has no music";
    }
    const Result r = import(dir / "a/disc.iso");
    ASSERT_TRUE(r) << r.message;
    EXPECT_EQ(content(r.installation->game_dir), imported(Kind::Usa));
}

TEST_F(Installer, IsoWithTracksBesideIt) {
    write_disc(dir / "dump");
    put(dir / "dump/Game.iso", iso(Kind::Usa));
    fs::remove(dir / "dump/Game (Track 1).bin");
    fs::remove(dir / "dump/Game.cue");
    const Result r = import(dir / "dump/Game.iso");
    ASSERT_TRUE(r) << r.message;
    EXPECT_EQ(content(r.installation->game_dir), with_music(imported(Kind::Usa), Kind::Usa)) << "without a CUE sheet the pregap is recognised by its silence";
}

TEST_F(Installer, BinFindsItsCue) {
    write_disc(dir / "dump");
    EXPECT_EQ(inspect(dir / "dump/Game (Track 1).bin").kind, MediaKind::CueSheet);
    EXPECT_EQ(inspect(dir / "dump/Game (Track 3).bin").audio_tracks, 2);
    EXPECT_EQ(inspect(dir / "dump").kind, MediaKind::CueSheet);
}

TEST_F(Installer, ArchivesOfImages) {
    write_disc(dir / "dump");
    Files members;
    for (const auto& [name, data] : content(dir / "dump")) members["Диск ě/" + name] = data;
    members["__MACOSX/Диск ě/._Game.cue"] = "debris";
    for (const bool seven : {false, true}) {
        const fs::path at = dir / (seven ? "game.7z" : "game.zip");
        make_archive(at, members, seven);
        const MediaInfo info = inspect(at);
        EXPECT_EQ(info.kind, MediaKind::Archive);
        EXPECT_EQ(info.inside, MediaKind::CueSheet);
        EXPECT_EQ(info.edition, "usa") << "known without unpacking";
        EXPECT_EQ(info.audio_tracks, 2);
        const Result r = import(at);
        ASSERT_TRUE(r) << r.message;
        EXPECT_EQ(content(r.installation->game_dir), with_music(imported(Kind::Usa), Kind::Usa));
        EXPECT_EQ(count(paths.installs()), 1u) << "no staging directory stays";
        fs::remove_all(paths.installs());
    }
}

TEST_F(Installer, FoldersAndSetups) {
    write_folder(dir / "disc", disc(game(Kind::Usa)));
    EXPECT_EQ(inspect(dir / "disc").kind, MediaKind::DiscFolder);
    EXPECT_EQ(inspect(dir / "disc/Setup.exe").kind, MediaKind::DiscFolder);
    EXPECT_EQ(inspect(dir / "disc/data1.cab").edition, "usa");
    fs::create_directory(dir / "cabinets");
    for (const char* f : {"data1.hdr", "data1.cab", "data2.cab"}) fs::copy_file(dir / "disc" / f, dir / "cabinets" / f);
    const MediaInfo setup = inspect(dir / "cabinets");
    EXPECT_EQ(setup.kind, MediaKind::Setup);
    EXPECT_TRUE(lacks(setup.missing, Resource::Films));

    Files old = game(Kind::Usa);
    old["save/save0.x13"] = "old save";
    old["other.exe"] = "not ours";
    old["level/my own.x13"] = "custom level";
    write_folder(dir / "Program Files/Hooligans", old);
    EXPECT_EQ(inspect(dir / "Program Files/Hooligans").kind, MediaKind::GameFolder);
    const Result r = import(dir / "Program Files");
    ASSERT_TRUE(r) << r.message;
    Files want = imported(Kind::Usa);
    want["level/my own.x13"] = "custom level";
    EXPECT_EQ(content(r.installation->game_dir), want) << "the game and custom levels, but no foreign program";
    EXPECT_EQ(content(dir / "Program Files/Hooligans"), old);
}

// ---- things that are not the game --------------------------------------------------------------------------------
TEST_F(Installer, InvalidSelections) {
    put(dir / "broken.zip", "PK\x03\x04" + noise(5000, 1));
    put(dir / "text.zip", "this is no archive");
    put(dir / "noise.iso", noise(100'000, 2));
    put(dir / "other.iso", make_iso({{"readme.txt", "x"}}, kUsaDate));
    make_archive(dir / "photos.zip", {{"holiday.jpg", "x"}});
    make_archive(dir / "nocd.zip", {{"Hooligans NoCD/hooligans.exe", kCracked}});
    make_archive(dir / "nested.zip", {{"game.zip", "PK"}});
    fs::create_directory(dir / "empty");
    EXPECT_EQ(inspect(dir / "absent.iso").code, Error::NotFound);
    EXPECT_NE(inspect(dir / "broken.zip").code, Error::None);
    EXPECT_EQ(inspect(dir / "text.zip").code, Error::UnknownMedia);
    EXPECT_EQ(inspect(dir / "noise.iso").code, Error::UnknownMedia);
    EXPECT_EQ(inspect(dir / "other.iso").code, Error::NotHooligans);
    EXPECT_EQ(inspect(dir / "photos.zip").code, Error::NotHooligans);
    EXPECT_EQ(inspect(dir / "nocd.zip").code, Error::NotHooligans);
    EXPECT_EQ(inspect(dir / "nested.zip").code, Error::UnknownMedia);
    EXPECT_EQ(inspect(dir / "empty").code, Error::NotHooligans);
    for (const char* f : {"broken.zip", "noise.iso", "photos.zip", "nocd.zip"}) EXPECT_FALSE(import(dir / f)) << f;
    EXPECT_FALSE(fs::exists(paths.installs()));
}

TEST_F(Installer, ArchiveNamesCannotLeaveTheDestination) {
    for (const char* evil : {"../../evil.x13", "/tmp/evil.x13", "a/../../evil.x13"}) {
        Files members = game(Kind::Usa);
        members[evil] = "evil";
        make_archive(dir / "evil.zip", members);
        EXPECT_EQ(import(dir / "evil.zip").error, Error::InvalidData) << evil;
    }
    EXPECT_FALSE(fs::exists(paths.installs()));
    EXPECT_FALSE(fs::exists(dir / "evil.x13"));
}

TEST_F(Installer, UnknownEditionIsImportedWithoutItsProgram) {
    Files other = game(Kind::Usa);
    other["Hooligans.exe"] = "a Czech program";
    put(dir / "cz.iso", make_iso(disc(other), "2030030300000000"));
    const MediaInfo info = inspect(dir / "cz.iso");
    EXPECT_EQ(info.code, Error::None);
    EXPECT_TRUE(info.edition.empty());
    const Result r = import(dir / "cz.iso");
    ASSERT_TRUE(r) << r.message;
    EXPECT_TRUE(r.installation->version.supported) << "the game needs its data only";
    EXPECT_FALSE(r.installation->version.original_texts);
    EXPECT_EQ(r.installation->version.program, Program::Unknown);
    EXPECT_EQ(r.installation->id, "unknown-" + detail::sha256_text("a Czech program").substr(0, 12));
    EXPECT_FALSE(fs::exists(r.installation->game_dir / "Hooligans.exe"));
}

TEST_F(Installer, ProtectedEditionIsPlayedWithWordsOfOurs) {
    const fs::path cue = write_disc(dir / "eu", Kind::Eu);
    EXPECT_FALSE(inspect(cue).original_texts);
    const Result r = import(cue);
    ASSERT_TRUE(r) << r.message;
    EXPECT_EQ(r.installation->version.id, "eu");
    EXPECT_EQ(r.installation->version.program, Program::CopyProtected);
    EXPECT_TRUE(r.installation->version.supported);
    EXPECT_FALSE(r.installation->version.original_texts);
    EXPECT_TRUE(r.installation->missing.empty());
    EXPECT_TRUE(r.message.contains("those of hooligans-native")) << r.message;
    EXPECT_EQ(content(r.installation->game_dir), with_music(imported(Kind::Eu), Kind::Eu));
    EXPECT_TRUE(validate(r.installation->game_dir, true).complete);

    put(dir / "usa.iso", iso(Kind::Usa));
    const Result later = supplement(paths, *r.installation, dir / "usa.iso", {}, cancel);
    ASSERT_TRUE(later) << later.message;
    EXPECT_TRUE(later.installation->version.original_texts);
    EXPECT_EQ(later.installation->version.id, "eu");
    Files want = with_music(imported(Kind::Eu), Kind::Eu);
    want[std::string(image::kTextsFile)] = texts_file();
    EXPECT_EQ(content(r.installation->game_dir), want) << "nothing but the texts changed";
    EXPECT_TRUE(validate(r.installation->game_dir, true).complete);
}

TEST_F(Installer, OldImportWithProgramFilesStaysValid) {
    put(dir / "usa.iso", iso(Kind::Usa));
    const fs::path at = old_import();
    Files want = content(at);
    const Validation v = validate(at, true);
    EXPECT_TRUE(v.ok);
    EXPECT_TRUE(v.version.original_texts) << "read from the program that is still there";
    EXPECT_FALSE(lacks(v.missing, Resource::Texts));
    EXPECT_TRUE(v.additional.empty());
    EXPECT_EQ(import(dir / "usa.iso").error, Error::AlreadyImported);
    ASSERT_EQ(list_installations(paths).size(), 1u);

    const Result r = repair(paths, list_installations(paths)[0], dir / "usa.iso", {}, cancel);
    ASSERT_TRUE(r) << r.message;
    want[std::string(image::kTextsFile)] = texts_file();
    EXPECT_EQ(content(at), want) << "the old files stay";
    for (const char* f : {"Hooligans.exe", "XIIIGame.dll", "Logix.dll", "XIIIConnection.dll", "settings.exe"}) fs::remove(at / f);
    EXPECT_TRUE(validate(at, true).ok) << "nothing needs them";
    EXPECT_TRUE(identify(at).original_texts);

    ASSERT_TRUE(import(dir / "usa.iso", {}, true));
    EXPECT_EQ(content(at), imported(Kind::Usa));
    old_import("other");
    ASSERT_EQ(list_installations(paths).size(), 2u);
}

TEST_F(Installer, ReplacingAnOldImportLeavesItsProgramFilesOut) {
    put(dir / "usa.iso", iso(Kind::Usa));
    const fs::path at = old_import();
    put(at / "save/save1.x13", "my save");
    const Result r = import(dir / "usa.iso", {}, true);
    ASSERT_TRUE(r) << r.message;
    Files want = imported(Kind::Usa);
    want["save/save1.x13"] = "my save";
    EXPECT_EQ(content(at), want);
}

TEST_F(Installer, DamagedTextsAreNoticedAndRestored) {
    put(dir / "usa.iso", iso(Kind::Usa));
    const Result first = import(dir / "usa.iso");
    ASSERT_TRUE(first) << first.message;
    const fs::path at = first.installation->game_dir;
    put(at / image::kTextsFile, texts_file().substr(0, 500));
    const Validation v = validate(at, false);
    ASSERT_EQ(v.issues.size(), 1u);
    EXPECT_FALSE(v.issues[0].required) << "the game starts without them";
    EXPECT_FALSE(v.version.original_texts);
    EXPECT_TRUE(v.version.supported);
    ASSERT_TRUE(repair(paths, *first.installation, dir / "usa.iso", {}, cancel));
    EXPECT_EQ(content(at), imported(Kind::Usa));
}

TEST_F(Installer, AnImportCanBeImportedAgain) {
    for (const Kind k : {Kind::Usa, Kind::Eu}) {
        write_folder(dir / "copy", imported(k)); // without its record it is known by a logo
        const MediaInfo info = inspect(dir / "copy");
        EXPECT_EQ(info.edition, k == Kind::Usa ? "usa" : "eu");
        EXPECT_EQ(info.original_texts, k == Kind::Usa);
        EXPECT_EQ(identify(dir / "copy").id, info.edition);
        const Result r = import(dir / "copy");
        ASSERT_TRUE(r) << r.message;
        EXPECT_EQ(content(r.installation->game_dir), imported(k));
        EXPECT_EQ(inspect(r.installation->game_dir).edition, info.edition);
        fs::remove_all(dir / "copy");
    }
}

TEST_F(Installer, CrackedProgramIsNeverTakenOver) {
    make_archive(dir / "rip.zip", rip());
    write_folder(dir / "rip folder", rip());
    for (const char* media : {"rip.zip", "rip folder"}) {
        const Result r = import(dir / media);
        ASSERT_TRUE(r) << r.message;
        const Files have = content(r.installation->game_dir);
        for (const char* f : {"Hooligans.exe", "inject.exe", "Setup.bat", "save/save0.x13"}) EXPECT_FALSE(have.contains(f)) << f;
        EXPECT_TRUE(r.installation->version.supported) << "played without any program file";
        EXPECT_FALSE(r.installation->version.original_texts);
        EXPECT_EQ(r.installation->version.program, Program::Cracked);
        EXPECT_TRUE(lacks(r.installation->missing, Resource::Music));
        EXPECT_TRUE(lacks(r.installation->missing, Resource::Films, true)) << "an emptied film is not a film";
        EXPECT_TRUE(lacks(r.installation->missing, Resource::GameData, true)) << "blanked data is not the original";
        EXPECT_TRUE(r.message.contains("sound effects and voices are removed")) << r.message;
        EXPECT_FALSE(validate(r.installation->game_dir, true).complete);
        fs::remove_all(paths.installs());
    }
}

// ---- supplements -------------------------------------------------------------------------------------------------
TEST_F(Installer, OriginalDiscCompletesTheRipVersion) {
    make_archive(dir / "rip.zip", rip());
    const fs::path cue = write_disc(dir / "usa");
    const Result at_once = import(dir / "rip.zip", {cue});
    ASSERT_TRUE(at_once) << at_once.message;
    EXPECT_TRUE(at_once.installation->version.supported);
    EXPECT_TRUE(at_once.installation->missing.empty()) << at_once.message;
    Files want = with_music(imported(Kind::Usa), Kind::Usa);
    want["Logos/team01.bmp"] = game(Kind::Eu).at("Logos/team01.bmp"); // was there already
    want.erase("Manual/Images/logo.gif");                             // only in the other edition
    EXPECT_EQ(content(at_once.installation->game_dir), want);

    fs::remove_all(paths.installs());
    const Result first = import(dir / "rip.zip");
    ASSERT_TRUE(first);
    put(first.installation->game_dir / "save/save1.x13", "my save");
    const Result later = supplement(paths, *first.installation, cue, {}, cancel);
    ASSERT_TRUE(later) << later.message;
    EXPECT_TRUE(later.installation->version.supported);
    EXPECT_TRUE(validate(first.installation->game_dir, true).complete);
    EXPECT_EQ(get(first.installation->game_dir / "save/save1.x13"), "my save");
    EXPECT_TRUE(supplement(paths, *later.installation, cue, {}, cancel).message.contains("Nothing is missing"));
}

TEST_F(Installer, MusicCanComeFromAnotherEdition) {
    put(dir / "usa.iso", iso(Kind::Usa));
    write_disc(dir / "eu", Kind::Eu);
    fs::remove(dir / "eu/Game (Track 1).bin"); // only the audio of the disc is left
    const Result first = import(dir / "usa.iso");
    ASSERT_TRUE(first) << first.message;
    const Result r = supplement(paths, *first.installation, dir / "eu/Game.cue", {}, cancel);
    ASSERT_TRUE(r) << r.message;
    EXPECT_TRUE(r.installation->missing.empty());
    EXPECT_EQ(content(r.installation->game_dir), with_music(imported(Kind::Usa), Kind::Eu)) << "nothing but the music changed";
}

TEST_F(Installer, ForeignFilesAreNotMixedIn) {
    Files partial = disc(game(Kind::Usa));
    partial.erase("media/intro.m13");
    write_folder(dir / "no intro", partial);
    const Result first = import(dir / "no intro");
    ASSERT_TRUE(first) << first.message;
    EXPECT_TRUE(lacks(first.installation->missing, Resource::Films));
    const Files before = content(first.installation->game_dir);

    Files changed = game(Kind::Usa);
    changed["intro.m13"] = noise(90'000, 99);
    write_folder(dir / "modded", changed);
    EXPECT_EQ(supplement(paths, *first.installation, dir / "modded", {}, cancel).error, Error::Incompatible);
    changed["Hooligans.exe"] = "unknown program";
    write_folder(dir / "modded", changed);
    EXPECT_EQ(supplement(paths, *first.installation, dir / "modded", {}, cancel).error, Error::Incompatible);
    EXPECT_EQ(content(first.installation->game_dir), before);

    write_folder(dir / "original", game(Kind::Usa));
    EXPECT_TRUE(supplement(paths, *first.installation, dir / "original", {}, cancel));
    EXPECT_EQ(get(first.installation->game_dir / "intro.m13"), game(Kind::Usa).at("intro.m13"));
}

// ---- damage, space, cancellation, interruption ---------------------------------------------------------------------
TEST_F(Installer, DamagedMedia) {
    Files f = disc(game(Kind::Usa));
    f["media/intro.m13"][500] ^= 1;
    write_folder(dir / "scratched film", f);
    const Result film = import(dir / "scratched film");
    ASSERT_TRUE(film) << film.message;
    EXPECT_TRUE(lacks(film.installation->missing, Resource::Films)) << "a film can be left out, but not silently";
    EXPECT_TRUE(film.message.contains("intro.m13"));
    fs::remove_all(paths.installs());

    f = disc(game(Kind::Usa));
    f["data2.cab"][f["data2.cab"].size() - 3000] ^= 1;
    write_folder(dir / "scratched data", f);
    EXPECT_EQ(import(dir / "scratched data").error, Error::InvalidData);

    const std::string whole = iso(Kind::Usa);
    put(dir / "short.iso", whole.substr(0, whole.size() / 2));
    EXPECT_EQ(import(dir / "short.iso").error, Error::InvalidData);
    EXPECT_FALSE(fs::exists(paths.installs()));
}

TEST_F(Installer, NotEnoughSpace) {
    put(dir / "usa.iso", iso(Kind::Usa));
    detail::free_bytes_override = [](const fs::path&) { return uint64_t(1000); };
    const Result r = import(dir / "usa.iso");
    EXPECT_EQ(r.error, Error::NoSpace);
    EXPECT_TRUE(r.message.contains("MB needed")) << r.message;
    EXPECT_FALSE(fs::exists(paths.installs()));
    make_archive(dir / "usa.zip", {{"usa.iso", iso(Kind::Usa)}});
    EXPECT_GT(inspect(dir / "usa.zip").required_bytes, inspect(dir / "usa.iso").required_bytes) << "a packed image needs room to be unpacked";
}

TEST_F(Installer, CancellationLeavesNothing) {
    make_archive(dir / "usa.zip", {{"usa.iso", iso(Kind::Usa)}});
    for (const Stage stage : {Stage::Inspect, Stage::Unpack, Stage::Extract, Stage::Verify, Stage::Commit}) {
        cancel = false;
        bool reached = false;
        const Result r = import(dir / "usa.zip", {}, false, [&](const Progress& p) { if (p.stage == stage) { reached = true; cancel = true; } });
        EXPECT_TRUE(reached) << int(stage);
        EXPECT_EQ(r.error, Error::Cancelled) << int(stage) << r.message;
        EXPECT_FALSE(fs::exists(paths.installs())) << int(stage);
    }
}

TEST_F(Installer, KilledImportIsCleanedUp) {
    put(dir / "usa.iso", iso(Kind::Usa));
    const pid_t child = ::fork();
    if (child == 0) {
        import(dir / "usa.iso", {}, false, [](const Progress& p) { if (p.stage == Stage::Verify) ::raise(SIGKILL); });
        ::_exit(0);
    }
    int status = 0;
    ::waitpid(child, &status, 0);
    ASSERT_TRUE(WIFSIGNALED(status));
    ASSERT_EQ(count(paths.installs()), 1u);
    EXPECT_TRUE(list_installations(paths).empty()) << "a partial import is not an installation";
    EXPECT_TRUE(remove_stale_staging(paths));
    EXPECT_EQ(count(paths.installs()), 0u);
    EXPECT_FALSE(remove_stale_staging(paths));
    EXPECT_TRUE(import(dir / "usa.iso"));
}

TEST_F(Installer, CleanupSparesARunningImport) {
    put(dir / "usa.iso", iso(Kind::Usa));
    bool removed = true;
    const Result r = import(dir / "usa.iso", {}, false, [&](const Progress& p) { if (p.stage == Stage::Extract && p.fraction > 0) removed = remove_stale_staging(paths); });
    EXPECT_FALSE(removed);
    EXPECT_TRUE(r) << r.message;
}

TEST_F(Installer, ReadOnlySourcesStayUntouched) {
    const fs::path cue = write_disc(dir / "dump");
    const Files before = content(dir / "dump");
    for (const auto& e : fs::directory_iterator(dir / "dump")) fs::permissions(e.path(), fs::perms::owner_read);
    fs::permissions(dir / "dump", fs::perms::owner_read | fs::perms::owner_exec);
    const Result r = import(cue);
    EXPECT_TRUE(r) << r.message;
    EXPECT_EQ(content(dir / "dump"), before);
}

// ---- duplicates, reimport, repair ----------------------------------------------------------------------------------
TEST_F(Installer, DuplicateImports) {
    const fs::path cue = write_disc(dir / "dump");
    put(dir / "usa.iso", iso(Kind::Usa));
    ASSERT_TRUE(import(cue));
    const Result same = import(cue), poorer = import(dir / "usa.iso");
    EXPECT_EQ(same.error, Error::AlreadyImported);
    ASSERT_TRUE(same.installation);
    EXPECT_EQ(same.installation->id, "usa");
    EXPECT_EQ(poorer.error, Error::AlreadyImported) << "the image adds nothing";
    EXPECT_EQ(count(paths.installs()), 1u);
}

TEST_F(Installer, RicherMediumIsNoDuplicate) {
    put(dir / "usa.iso", iso(Kind::Usa));
    ASSERT_TRUE(import(dir / "usa.iso"));
    const Result r = import(write_disc(dir / "dump"));
    ASSERT_TRUE(r) << r.message;
    EXPECT_EQ(r.installation->id, "usa-2");
    EXPECT_TRUE(r.installation->missing.empty());
}

TEST_F(Installer, ImportAgainReplacesOnlyTheSelectedCopy) {
    put(dir / "usa.iso", iso(Kind::Usa));
    const auto first = import(dir / "usa.iso");
    ASSERT_TRUE(first) << first.message;
    const fs::path cue = write_disc(dir / "dump");
    const auto second = import(cue);
    ASSERT_TRUE(second) << second.message;
    const auto& selected = second.installation->game_dir;
    ASSERT_EQ(selected.filename(), "usa-2");
    put(selected / "resource.x13", "damaged");
    const auto again = [&](const fs::path& media) {
        return import_media(paths, {media, paths.installs(), {}, true, selected}, {}, cancel);
    };
    EXPECT_EQ(again(write_disc(dir / "eu", Kind::Eu)).error, Error::Incompatible);
    EXPECT_EQ(get(selected / "resource.x13"), "damaged");
    const auto result = again(cue);
    ASSERT_TRUE(result) << result.message;
    EXPECT_EQ(result.installation->game_dir, selected);
    EXPECT_TRUE(validate(selected, true).complete);
    EXPECT_EQ(content(first.installation->game_dir), imported(Kind::Usa));
    EXPECT_EQ(count(paths.installs()), 2u);

    fs::rename(selected, paths.installs() / "moved");
    EXPECT_FALSE(again(cue));
    EXPECT_FALSE(fs::exists(selected));
    EXPECT_EQ(content(first.installation->game_dir), imported(Kind::Usa));
    EXPECT_EQ(count(paths.installs()), 2u);
}

TEST_F(Installer, ImportedCustomLevelsBelongToThePlayer) {
    auto source = game(Kind::Usa);
    source["level/my own.x13"] = "original";
    source["MPlevel/Mine.X13"] = "original";
    write_folder(dir / "folder", source);
    const auto first = import(dir / "folder");
    ASSERT_TRUE(first) << first.message;
    const auto& at = first.installation->game_dir;
    put(at / "level/my own.x13", "my edits");
    put(at / "MPlevel/Mine.X13", "my longer revision");
    EXPECT_TRUE(validate(at, false).ok);
    EXPECT_TRUE(validate(at, true).ok);

    put(at / "level/level1.x13", "damaged");
    const auto repaired = repair(paths, *first.installation, dir / "folder", {}, cancel);
    ASSERT_TRUE(repaired) << repaired.message;
    EXPECT_EQ(get(at / "level/level1.x13"), source.at("level/level1.x13"));
    EXPECT_EQ(get(at / "level/my own.x13"), "my edits");
    EXPECT_EQ(get(at / "MPlevel/Mine.X13"), "my longer revision");

    fs::remove(dir / "folder/level/my own.x13");
    put(at / "level/Added.X13", "mine");
    put(dir / "folder/level/added.x13", "theirs");
    const auto replaced = import(dir / "folder", {}, true);
    ASSERT_TRUE(replaced) << replaced.message;
    EXPECT_EQ(get(at / "level/my own.x13"), "my edits");
    EXPECT_EQ(get(at / "MPlevel/Mine.X13"), "my longer revision");
    EXPECT_EQ(get(at / "level/Added.X13"), "mine");
    EXPECT_FALSE(fs::exists(at / "level/added.x13"));
    EXPECT_TRUE(validate(at, true).ok);

    put(at / "manifest.json", "{ torn");
    const auto rebuilt = repair(paths, *first.installation, dir / "folder", {}, cancel);
    ASSERT_TRUE(rebuilt) << rebuilt.message;
    EXPECT_EQ(get(at / "MPlevel/Mine.X13"), "my longer revision");
    EXPECT_TRUE(validate(at, true).ok);
}

TEST_F(Installer, ReimportKeepsWhatIsThePlayers) {
    put(dir / "usa.iso", iso(Kind::Usa));
    const Result first = import(dir / "usa.iso", {write_disc(dir / "eu", Kind::Eu)});
    ASSERT_TRUE(first) << first.message;
    const fs::path at = first.installation->game_dir;
    put(at / "save/save1.x13", "my save");
    put(at / "level/mine.x13", "my level");
    put(at / "XIIIHooligans.ini", "my settings");
    put(at / "resource.x13", "damaged");
    const Result r = import(dir / "usa.iso", {}, true);
    ASSERT_TRUE(r) << r.message;
    EXPECT_EQ(r.installation->game_dir, at);
    Files want = with_music(imported(Kind::Usa), Kind::Eu); // music added from elsewhere stays too
    want["save/save1.x13"] = "my save";
    want["level/mine.x13"] = "my level";
    want["XIIIHooligans.ini"] = "my settings";
    EXPECT_EQ(content(at), want);
    EXPECT_TRUE(validate(at, true).complete);
    EXPECT_EQ(count(paths.installs()), 1u);
}

TEST_F(Installer, Repair) {
    const fs::path cue = write_disc(dir / "dump");
    const Result first = import(cue);
    ASSERT_TRUE(first);
    const fs::path at = first.installation->game_dir;
    const Files original = content(at);
    EXPECT_TRUE(repair(paths, *first.installation, cue, {}, cancel).message.contains("intact"));

    std::string flipped = original.at("level/level1.x13");
    flipped[10] ^= 1;
    put(at / "level/level1.x13", flipped);
    put(at / "music/track02.wav", "short");
    fs::remove(at / "intro.m13");
    put(at / "save/save1.x13", "my save");
    put(at / "XIIIHooligans.ini", "my settings");
    const Validation quick = validate(at, false), full = validate(at, true);
    EXPECT_EQ(quick.issues.size(), 2u);
    ASSERT_EQ(full.issues.size(), 3u);
    EXPECT_TRUE(std::ranges::any_of(full.issues, [](const ValidationIssue& i) { return i.file == "level/level1.x13" && i.kind == ValidationIssue::Kind::Damaged && i.required; }));

    put(dir / "usa.iso", iso(Kind::Usa));
    const Result partly = repair(paths, *first.installation, dir / "usa.iso", {}, cancel);
    EXPECT_EQ(partly.error, Error::InvalidData);
    EXPECT_TRUE(partly.message.contains("music/track02.wav")) << partly.message;
    const Result r = repair(paths, *first.installation, cue, {}, cancel);
    EXPECT_TRUE(r) << r.message;
    Files want = original;
    want["save/save1.x13"] = "my save";
    want["XIIIHooligans.ini"] = "my settings";
    EXPECT_EQ(content(at), want);
}

TEST_F(Installer, RepairRefusesOtherContentAndForeignDirectories) {
    const Result first = import(write_disc(dir / "usa"));
    ASSERT_TRUE(first);
    put(first.installation->game_dir / "hooligans.x13", "damaged");
    EXPECT_EQ(repair(paths, *first.installation, write_disc(dir / "eu", Kind::Eu), {}, cancel).error, Error::InvalidData);
    EXPECT_EQ(get(first.installation->game_dir / "hooligans.x13"), "damaged") << "the other edition's archive is not a repair";

    write_folder(dir / "windows", game(Kind::Usa));
    const Result external = register_directory(paths, dir / "windows");
    ASSERT_TRUE(external) << external.message;
    EXPECT_FALSE(external.installation->managed);
    EXPECT_EQ(repair(paths, *external.installation, dir / "usa/Game.cue", {}, cancel).error, Error::InvalidData);
    EXPECT_EQ(content(dir / "windows"), game(Kind::Usa));
}

TEST_F(Installer, RepairWithoutARecord) {
    const fs::path cue = write_disc(dir / "dump");
    const Result first = import(cue);
    ASSERT_TRUE(first);
    const fs::path at = first.installation->game_dir;
    put(at / "manifest.json", "{ torn");
    fs::remove(at / "resource.x13");
    put(at / "save/save1.x13", "my save");
    EXPECT_FALSE(validate(at, false).ok);
    ASSERT_EQ(list_installations(paths).size(), 1u);
    const Result r = repair(paths, list_installations(paths)[0], cue, {}, cancel);
    ASSERT_TRUE(r) << r.message;
    EXPECT_TRUE(validate(at, true).complete);
    EXPECT_EQ(get(at / "save/save1.x13"), "my save");
}

// ---- installations -------------------------------------------------------------------------------------------------
TEST_F(Installer, CustomDestinationIsRemembered) {
    put(dir / "usa.iso", iso(Kind::Usa));
    const fs::path at = dir / "kart SD/oyunlar ğ";
    const Result r = import_media(paths, {dir / "usa.iso", at, {}, false}, {}, cancel);
    ASSERT_TRUE(r) << r.message;
    EXPECT_EQ(r.installation->game_dir, fs::canonical(at) / "usa");
    ASSERT_EQ(list_installations(paths).size(), 1u);
    fs::create_directory(at / "hooligans.staging-dead");
    EXPECT_TRUE(remove_stale_staging(paths));
}

TEST_F(Installer, SomebodyElsesDirectoryIsLeftAlone) {
    put(dir / "usa.iso", iso(Kind::Usa));
    put(paths.installs() / "usa/notes.txt", "mine");
    const Result r = import(dir / "usa.iso");
    ASSERT_TRUE(r) << r.message;
    EXPECT_EQ(r.installation->id, "usa-2");
    EXPECT_EQ(get(paths.installs() / "usa/notes.txt"), "mine");
}

TEST_F(Installer, UsedInPlace) {
    Files f = game(Kind::Usa);
    write_folder(dir / "game", f);
    const Validation v = validate(dir / "game", true);
    EXPECT_TRUE(v.ok) << "known files need no record";
    EXPECT_FALSE(v.complete) << "a Windows installation has no music";
    EXPECT_TRUE(v.version.original_texts);
    for (const char* const file : {"Hooligans.exe", "XIIIGame.dll", "XIIIConnection.dll", "Logix.dll"}) fs::remove(dir / "game" / file);
    EXPECT_TRUE(identify(dir / "game").supported) << "our own code has taken their place";
    EXPECT_EQ(identify(dir / "game").id, "usa");
    EXPECT_FALSE(identify(dir / "game").original_texts);
    EXPECT_TRUE(register_directory(paths, dir / "game"));
    fs::remove(dir / "game/level/level1.x13");
    const Validation broken = validate(dir / "game", false);
    EXPECT_FALSE(broken.ok);
    EXPECT_TRUE(std::ranges::any_of(broken.issues, [](const ValidationIssue& i) { return i.file == "level/level1.x13" && i.required; }));
    EXPECT_EQ(register_directory(paths, dir).error, Error::NotHooligans);
}

TEST_F(Installer, AdditionalFilesAreOnlyANote) {
    const Result r = import(write_disc(dir / "dump"));
    ASSERT_TRUE(r) << r.message;
    const fs::path at = r.installation->game_dir;
    const auto ignored = [](const Validation& v) { std::vector<std::string> out; for (const auto& i : v.ignored) out.push_back(i.path); return out; };
    const Validation clean = validate(at, true);
    EXPECT_TRUE(clean.additional.empty());
    EXPECT_EQ(ignored(clean), (std::vector<std::string>{"XIIIHooligans.ini", "manifest.json"}));

    put(at / "Logos/Fenerbahçe.bmp", "badge");
    put(at / "level/LEVEL1.X13", "the game opens the other spelling");
    put(at / "tools/deep/a.exe", "x");
    put(at / "save/save1.x13", "save");
    fs::create_symlink("nowhere", at / "dangling");
    fs::create_directory_symlink(dir / "dump", at / "linked");
    const Validation v = validate(at, true);
    EXPECT_EQ(v.additional, (std::vector<std::string>{"Logos/Fenerbahçe.bmp", "dangling", "level/LEVEL1.X13", "tools/deep/a.exe"}));
    EXPECT_EQ(ignored(v), (std::vector<std::string>{"XIIIHooligans.ini", "linked/", "manifest.json", "save/"}));
    EXPECT_TRUE(v.complete);
    EXPECT_TRUE(v.issues.empty());

    for (int i = 0; i < 20; ++i) put(at / std::format("Logos/own{:02}.bmp", i), "badge");
    testing::internal::CaptureStdout();
    testing::internal::CaptureStderr();
    const int code = run_cli(std::vector<std::string>{"--verify-installation"}).value_or(-1);
    testing::internal::GetCapturedStderr();
    const std::string text = testing::internal::GetCapturedStdout();
    EXPECT_EQ(code, int(ExitCode::Ok));
    EXPECT_TRUE(text.contains("Note: 24 additional file(s)")) << text;
    EXPECT_TRUE(text.contains("Logos/own18.bmp")) << text;
    EXPECT_FALSE(text.contains("Logos/own19.bmp")) << text;
    EXPECT_TRUE(text.contains("and 4 more")) << text;
    EXPECT_TRUE(text.contains("The game is complete.")) << text;
}

TEST_F(Installer, KnownFilesOutsideTheRecordAreNamedAsNotCompared) {
    put(dir / "usa.iso", iso(Kind::Usa));
    const Result r = import(dir / "usa.iso");
    ASSERT_TRUE(r) << r.message;
    put(r.installation->game_dir / "music/track02.wav", "copied by hand");
    const Validation v = validate(r.installation->game_dir, true);
    EXPECT_TRUE(v.additional.empty());
    EXPECT_TRUE(std::ranges::any_of(v.ignored, [](const auto& i) { return i.path == "music/track02.wav"; }));
}

TEST_F(Installer, FoundInWinePrefixes) {
    write_folder(dir / "home/.wine/drive_c/Program Files/Publisher/Hooligans", game(Kind::Usa));
    const auto found = detect_external();
    ASSERT_EQ(found.size(), 1u);
    EXPECT_TRUE(found[0].version.supported);
    EXPECT_FALSE(found[0].managed);
}

TEST_F(Installer, CommandLine) {
    const std::string cue = write_disc(dir / "dump").string(), image = (dir / "usa.iso").string();
    put(image, iso(Kind::Usa));
    EXPECT_EQ(run_cli(std::vector<std::string>{"--game-dir", "x"}), std::nullopt);
    EXPECT_EQ(cli({"--import-media"}), int(ExitCode::Usage));
    EXPECT_EQ(cli({"--list-installations", "--validate-assets"}), int(ExitCode::Usage));
    EXPECT_EQ(cli({"--validate-assets"}), int(ExitCode::NotFound));
    EXPECT_EQ(cli({"--inspect-media", cue}), int(ExitCode::Ok));
    EXPECT_EQ(cli({"--import-iso", cue}), int(ExitCode::BadMedia));
    EXPECT_EQ(cli({"--import-iso", image}), int(ExitCode::Incomplete)) << "an import without music does not count as complete";
    EXPECT_EQ(Settings::load(paths.config_file()).game_dir, fs::canonical(paths.installs()) / "usa");
    EXPECT_EQ(cli({"--import-media", image}), int(ExitCode::AlreadyImported));
    EXPECT_EQ(cli({"--verify-installation"}), int(ExitCode::Incomplete));
    EXPECT_EQ(cli({"--supplement-installation", cue}), int(ExitCode::Ok));
    EXPECT_EQ(cli({"--verify-installation"}), int(ExitCode::Ok));
    put(paths.installs() / "usa/resource.x13", "x");
    EXPECT_EQ(cli({"--validate-assets"}), int(ExitCode::Invalid));
    EXPECT_EQ(cli({"--repair-installation"}), int(ExitCode::Ok)) << "from the medium of the import";
    EXPECT_EQ(cli({"--import-cue=" + cue, "--replace"}), int(ExitCode::Ok));
    EXPECT_EQ(cli({"--list-installations"}), int(ExitCode::Ok));
}

// Needs the user's own discs: HGN_MEDIA_DIR is a folder with CUE sheets of them, at any depth.
TEST(InstallerRealMedia, KnownDiscsAreRecognised) {
    const char* at = std::getenv("HGN_MEDIA_DIR");
    if (!at) GTEST_SKIP() << "HGN_MEDIA_DIR is not set";
    int seen = 0;
    for (const auto& e : fs::recursive_directory_iterator(at)) {
        if (e.path().extension() != ".cue" || e.path().filename().native().starts_with(".")) continue;
        const MediaInfo info = inspect(e.path());
        EXPECT_EQ(info.code, Error::None) << info.error;
        EXPECT_FALSE(info.edition.empty()) << e.path();
        EXPECT_EQ(info.audio_tracks, 9);
        EXPECT_TRUE(info.missing.empty());
        ++seen;
    }
    EXPECT_GT(seen, 0);
}
