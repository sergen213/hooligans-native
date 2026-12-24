// Readers for names, CUE sheets, sectors, ISO 9660 and InstallShield cabinets.
#include <gtest/gtest.h>
#include <random>
#include "fixtures.h"

using namespace fixture;
using namespace hgn::installer::detail;

namespace {
class Memory final : public ByteSource {
public:
    explicit Memory(std::string d) : data(std::move(d)) {}
    uint64_t size() const override { return data.size(); }
    void read(uint64_t at, void* to, size_t n) const override {
        if (at > data.size() || n > data.size() - at) throw Failure(Error::InvalidData, "end");
        std::copy_n(data.data() + at, n, static_cast<char*>(to));
    }
    std::string data;
};
Source memory(std::string s) { return std::make_shared<Memory>(std::move(s)); }
std::string text(const ByteSource& s) { const auto v = read_all(s, 1u << 30); return {v.begin(), v.end()}; }
Error error_of(const std::function<void()>& f) {
    try { f(); } catch (const Failure& e) { return e.code; }
    return Error::None;
}
std::string unpack(const Cabinet& cabinet, const CabinetFile& f) {
    std::string out;
    cabinet.extract(f, [&](std::span<const uint8_t> d) { out.append(d.begin(), d.end()); }, {});
    return out;
}
} // namespace

TEST(InstallerNames, OnlyPlainRelativePathsAreSafe) {
    for (const char* good : {"a", "level/level1.x13", "Żółć/ěšč/ığş/Straße/Игра.x13", "a b/c..d", "..a"}) EXPECT_TRUE(is_safe_relative(good)) << good;
    for (const char* bad : {"", "/a", "../a", "a/../b", "a/..", "C:/a", "a\\b", "a//b", "a/", "./a", "a\nb", "a:b", "\xff\xfe"}) EXPECT_FALSE(is_safe_relative(bad)) << bad;
    EXPECT_FALSE(is_safe_relative(std::string(256, 'x')));
}

TEST(InstallerNames, TrackFiles) {
    const auto redump = parse_track_name("Hooligans - Storm over Europe (USA) (Track 02).bin");
    ASSERT_TRUE(redump);
    EXPECT_EQ(redump->number, 2);
    EXPECT_EQ(redump->prefix, "hooligans - storm over europe (usa)");
    EXPECT_EQ(parse_track_name("TRACK10.WAV")->number, 10);
    EXPECT_FALSE(parse_track_name("soundtrack.wav"));
    EXPECT_FALSE(parse_track_name("track02.txt"));
    EXPECT_FALSE(parse_track_name("track 123.bin"));
}

TEST(InstallerCue, OneFilePerTrack) {
    const CueSheet cue = parse_cue("\xEF\xBB\xBF" "FILE \"a (Track 1).bin\" BINARY\r\n  TRACK 01 MODE1/2352\r\n    INDEX 01 00:00:00\r\nFILE \"a (Track 2).bin\" BINARY\r\n  TRACK 02 AUDIO\r\n    INDEX 00 00:00:00\r\n    INDEX 01 00:02:00\r\n");
    ASSERT_EQ(cue.tracks.size(), 2u);
    EXPECT_EQ(cue.files[1].name, "a (Track 2).bin");
    const Extent e = track_extent(cue, 1, 200 * kFrame + 7);
    EXPECT_EQ(e.at, 150 * kFrame) << "the pregap is not part of the track";
    EXPECT_EQ(e.count, 50 * kFrame) << "whole frames only";
}

TEST(InstallerCue, OneFileWithMixedSectorSizes) {
    const CueSheet cue = parse_cue("FILE my game.bin BINARY\nTRACK 1 MODE1/2048\nINDEX 1 0:0:0\nTRACK 2 AUDIO\nINDEX 0 0:4:0\nINDEX 1 0:6:0\nTRACK 3 AUDIO\nINDEX 1 0:8:0\n");
    EXPECT_EQ(cue.files[0].name, "my game.bin");
    const uint64_t size = 300 * 2048 + 400 * kFrame;
    EXPECT_EQ(track_extent(cue, 0, size).count, 300u * 2048);
    EXPECT_EQ(track_extent(cue, 1, size).at, 300 * 2048 + 150 * kFrame);
    EXPECT_EQ(track_extent(cue, 1, size).count, 150 * kFrame);
    EXPECT_EQ(track_extent(cue, 2, size).count, 100 * kFrame);
}

TEST(InstallerCue, DamagedSheetsAreRefused) {
    for (const char* bad : {"", "hello", "TRACK 01 AUDIO\nINDEX 01 00:00:00", "FILE a BINARY\nTRACK 01 AUDIO", "FILE a BINARY\nTRACK 01 AUDIO\nINDEX 01 0:99:0", "FILE a BINARY\nTRACK 02 AUDIO\nINDEX 01 0:0:0\nTRACK 01 AUDIO\nINDEX 01 0:1:0"})
        EXPECT_EQ(error_of([&] { parse_cue(bad); }), Error::InvalidData) << bad;
    const CueSheet late = parse_cue("FILE a BINARY\nTRACK 01 AUDIO\nINDEX 01 10:00:00");
    EXPECT_EQ(error_of([&] { track_extent(late, 0, 1000); }), Error::InvalidData);
}

TEST(InstallerIso, EverySectorFormatIsFoundByContent) {
    const Files files{{"media/long film name.m13", noise(5000, 1)}, {"a.txt", "text"}};
    const std::string iso = make_iso(files, kUsaDate);
    EXPECT_EQ(detect_sectors(*memory(iso)), (SectorLayout{2048, 0}));
    const auto raw = memory(raw_sectors(iso));
    EXPECT_EQ(detect_sectors(*raw), (SectorLayout{2352, 16}));
    EXPECT_FALSE(detect_sectors(*memory(noise(200'000, 5))));
    const Source data = user_data(raw, *detect_sectors(*raw));
    EXPECT_EQ(volume_date(*data), kUsaDate);
    const auto tree = open_iso(data);
    ASSERT_EQ(tree->files.size(), 2u);
    const auto* film = tree->find("MEDIA/Long Film Name.M13");
    ASSERT_TRUE(film);
    EXPECT_EQ(film->path, "media/long film name.m13") << "the Joliet name, not the cut one";
    EXPECT_EQ(text(*tree->open(*film)), files.at("media/long film name.m13"));
}

TEST(InstallerIso, WithoutJoliet) {
    const auto tree = open_iso(memory(make_iso({{"DATA1.HDR", "x"}, {"MEDIA/INTRO.M13", "film"}}, kUsaDate, false)));
    ASSERT_TRUE(tree->find("media/intro.m13"));
}

TEST(InstallerIso, FilesBehindTheEndAreAnError) {
    std::string iso = make_iso({{"a.txt", "text"}, {"z.bin", noise(100'000, 1)}}, kUsaDate);
    iso.resize(iso.size() - 60'000);
    const auto tree = open_iso(memory(iso));
    EXPECT_EQ(error_of([&] { tree->open(*tree->find("z.bin")); }), Error::InvalidData);
    EXPECT_NO_THROW(tree->open(*tree->find("a.txt")));
}

TEST(InstallerAudio, WavFilesOfTheCdFormatOnly) {
    const std::string pcm = noise(kFrame, 3);
    EXPECT_EQ(text(**wav_pcm(memory(wav(pcm)))), pcm);
    std::string mono = wav(pcm);
    mono[22] = 1;
    EXPECT_FALSE(wav_pcm(memory(mono)));
    EXPECT_FALSE(wav_pcm(memory(pcm)));
}

TEST(InstallerCabinet, EveryWayOfPacking) {
    const Files files = game(Kind::Usa);
    const SetupFiles s = make_setup(files);
    const Cabinet cabinet(bytes(s.header), [&](int n) { return n == 1 ? memory(s.cab1) : n == 2 ? memory(s.cab2) : nullptr; });
    Files got;
    for (const auto& f : cabinet.files()) {
        if (f.outside.empty()) got[f.path] = unpack(cabinet, f);
        else got[f.path] = s.loose.at(f.outside);
    }
    EXPECT_EQ(got, files) << "paths and contents of a full installation, and neither the CD variant nor setup's own files";
}

TEST(InstallerCabinet, DamageIsNoticed) {
    const Files files = game(Kind::Usa);
    SetupFiles s = make_setup(files);
    s.cab2[s.cab2.size() / 2] ^= 1;
    const Cabinet cabinet(bytes(s.header), [&](int n) { return n == 1 ? memory(s.cab1) : n == 2 ? memory(s.cab2) : nullptr; });
    int bad = 0;
    for (const auto& f : cabinet.files()) if (f.outside.empty()) bad += error_of([&] { unpack(cabinet, f); }) == Error::InvalidData;
    EXPECT_EQ(bad, 1);
    const Cabinet half(bytes(s.header), [&](int n) { return n == 1 ? memory(s.cab1) : nullptr; });
    const auto split = std::ranges::find(half.files(), std::string("resource.x13"), &CabinetFile::path);
    EXPECT_EQ(error_of([&] { unpack(half, *split); }), Error::MissingCompanion);
}

// Media are untrusted: whatever the bytes are, the readers end with a result or a Failure, inside their bounds.
TEST(InstallerUntrusted, RandomDamageNeverEscapes) {
    const SetupFiles s = make_setup(game(Kind::Usa));
    const std::string iso = make_iso({{"data1.hdr", s.header}, {"media/intro.m13", "x"}, {"Manual/a.htm", "y"}}, kUsaDate);
    std::mt19937 random(12345);
    const auto damage = [&](std::string d, size_t from, size_t to) {
        for (int k = 1 + int(random() % 4); k > 0; --k) d[from + random() % (to - from)] = random() % 3 ? char(random()) : char(0xff);
        return d;
    };
    int survived = 0;
    for (int i = 0; i < 4000; ++i) {
        const std::string header = damage(s.header, 0x200, s.header.size());
        try {
            const Cabinet c(bytes(header), [&](int n) { return n == 1 ? memory(s.cab1) : n == 2 ? memory(s.cab2) : nullptr; });
            for (const auto& f : c.files()) {
                ASSERT_TRUE(is_safe_relative(f.path));
                if (f.outside.empty() && i % 8 == 0) unpack(c, f);
            }
            ++survived;
        } catch (const Failure&) {}
        try {
            const auto tree = open_iso(memory(damage(iso, 16 * 2048, 27 * 2048)));
            for (const auto& f : tree->files) { ASSERT_TRUE(is_safe_relative(f.path)); text(*tree->open(f)); }
        } catch (const Failure&) {}
    }
    EXPECT_GT(survived, 0);
}
