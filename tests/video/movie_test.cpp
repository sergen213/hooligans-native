// Films made here: AVI with uncompressed I420 pictures and 16-bit PCM, so no Indeo encoder is needed. The container, seeking,
// sound and colour paths are the ones the game's films use; Indeo 5 itself is covered by the last test, with the user's game.
#include "video/movie.h"
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <gtest/gtest.h>
#include <unistd.h>
using hgn::video::Movie;
namespace fs = std::filesystem;

namespace {
constexpr int kWidth = 32, kHeight = 16, kFps = 12, kRate = 22050;
struct Yuv { uint8_t y, u, v; };
constexpr Yuv kBlack{16, 128, 128}, kWhite{235, 128, 128}, kRed{81, 90, 240}, kGreen{145, 54, 34}, kBlue{41, 240, 110};

using Bytes = std::string;
Bytes u16(uint32_t v) { return {char(v), char(v >> 8)}; }
Bytes u32(uint32_t v) { return u16(v) + u16(v >> 16); }
Bytes chunk(const char* id, const Bytes& data) { return id + u32(uint32_t(data.size())) + data + Bytes(data.size() & 1, '\0'); }
Bytes list(const char* type, const Bytes& data) { return chunk("LIST", type + data); }

Bytes picture(Yuv c) { return Bytes(kWidth * kHeight, char(c.y)) + Bytes(kWidth * kHeight / 4, char(c.u)) + Bytes(kWidth * kHeight / 4, char(c.v)); }
Bytes samples(int frame) { // stereo; every value is different
    Bytes b;
    for (int i = 0; i < kRate / kFps; ++i) b += u16(uint32_t(frame * 2000 + i)) + u16(uint32_t(-(frame * 2000 + i)));
    return b;
}
struct Options { const char* codec = "I420"; bool video = true, audio = true; uint32_t audio_format = 1; };
Bytes avi(const std::vector<Bytes>& pictures, const Options& o = {}) {
    const uint32_t size = kWidth * kHeight * 3 / 2, count = uint32_t(pictures.size()), streams = uint32_t(o.video) + uint32_t(o.audio);
    Bytes header = chunk("avih", u32(1000000 / kFps) + u32(0) + u32(0) + u32(0x10) + u32(count) + u32(0) + u32(streams) + u32(size) + u32(kWidth) + u32(kHeight) + Bytes(16, '\0'));
    if (o.video) header += list("strl",
        chunk("strh", Bytes("vids") + o.codec + u32(0) + u32(0) + u32(0) + u32(1) + u32(kFps) + u32(0) + u32(count) + u32(size) + u32(~0u) + u32(0) + u16(0) + u16(0) + u16(kWidth) + u16(kHeight))
        + chunk("strf", u32(40) + u32(kWidth) + u32(kHeight) + u16(1) + u16(12) + o.codec + u32(size) + Bytes(16, '\0')));
    if (o.audio) header += list("strl",
        chunk("strh", "auds" + u32(0) + u32(0) + u32(0) + u32(0) + u32(4) + u32(kRate * 4) + u32(0) + u32(kRate * count / kFps) + u32(8192) + u32(~0u) + u32(4) + Bytes(8, '\0'))
        + chunk("strf", u16(o.audio_format) + u16(2) + u32(kRate) + u32(kRate * 4) + u16(4) + u16(16)));
    Bytes movi, index;
    const auto add = [&](const char* id, const Bytes& data, bool key = true) {
        index += id + u32(key ? 0x10 : 0) + u32(uint32_t(movi.size()) + 4) + u32(uint32_t(data.size()));
        movi += chunk(id, data);
    };
    for (size_t i = 0; i < pictures.size(); ++i) {
        if (o.video) add("00dc", pictures[i], pictures[i].size() == size); // a short one is no key frame
        if (o.audio) add(o.video ? "01wb" : "00wb", samples(int(i)));
    }
    return chunk("RIFF", "AVI " + list("hdrl", header) + list("movi", movi) + chunk("idx1", index));
}

class Film : public testing::Test {
protected:
    fs::path file_ = fs::temp_directory_path() / ("hgn film ü " + std::to_string(getpid()) + ".m13");
    std::string error_;
    ~Film() override { fs::remove(file_); }
    std::unique_ptr<Movie> open(const Bytes& data) {
        std::ofstream(file_, std::ios::binary) << data;
        return Movie::open(file_, error_);
    }
};
uint32_t colour(const hgn::video::Picture* p) { // of a picture that must have one colour only
    if (!p || p->rgb.size() != size_t(kWidth * kHeight)) return 0xdead0000;
    for (uint32_t c : p->rgb) if (c != p->rgb[0]) return 0xdead0001;
    return p->rgb[0];
}
bool near(uint32_t a, uint32_t b) {
    for (int shift : {0, 8, 16, 24}) if (std::abs(int(a >> shift & 255) - int(b >> shift & 255)) > 2) return false;
    return true;
}
} // namespace

TEST_F(Film, FormatLengthAndColours) {
    const auto m = open(avi({picture(kBlack), picture(kWhite), picture(kRed), picture(kGreen), picture(kBlue)}));
    ASSERT_TRUE(m) << error_;
    EXPECT_EQ(m->width(), kWidth); EXPECT_EQ(m->height(), kHeight); EXPECT_EQ(m->frames(), 5);
    EXPECT_DOUBLE_EQ(m->fps(), kFps);
    EXPECT_EQ(colour(m->frame(0)), 0x000000u);
    EXPECT_EQ(colour(m->frame(1)), 0xffffffu);
    EXPECT_PRED2(near, colour(m->frame(2)), 0xff0000u);
    EXPECT_PRED2(near, colour(m->frame(3)), 0x00ff00u);
    EXPECT_PRED2(near, colour(m->frame(4)), 0x0000ffu);
}
TEST_F(Film, PicturesStandUpright) {
    Bytes p = picture(kBlack);
    std::fill_n(p.begin(), kWidth, char(kWhite.y)); // the first row
    const auto m = open(avi({p}));
    ASSERT_TRUE(m) << error_;
    const auto* f = m->frame(0);
    ASSERT_TRUE(f);
    EXPECT_EQ(f->rgb.front(), 0xffffffu); EXPECT_EQ(f->rgb.back(), 0u);
}
TEST_F(Film, AnyOrderAndOutOfRange) {
    std::vector<Bytes> all;
    for (int i = 0; i < 20; ++i) all.push_back(picture({uint8_t(20 + 10 * i), 128, 128}));
    const auto m = open(avi(all));
    ASSERT_TRUE(m) << error_;
    std::vector<uint32_t> forward;
    for (int i = 0; i < 20; ++i) forward.push_back(colour(m->frame(i)));
    for (int i : {19, 0, 7, 7, 6, 5, 18, 3, 4, 1}) {
        const auto* f = m->frame(i);
        ASSERT_TRUE(f);
        EXPECT_EQ(f->index, i); EXPECT_EQ(colour(f), forward[size_t(i)]) << i;
    }
    EXPECT_EQ(colour(m->frame(-5)), forward[0]); EXPECT_EQ(colour(m->frame(99)), forward[19]);
}
TEST_F(Film, SoundIsCompleteAndUnchanged) {
    const auto m = open(avi({picture(kBlack), picture(kBlack), picture(kBlack)}));
    ASSERT_TRUE(m) << error_;
    EXPECT_EQ(m->audio().rate, kRate); EXPECT_EQ(m->audio().channels, 2);
    const Bytes want = samples(0) + samples(1) + samples(2);
    ASSERT_EQ(m->audio().pcm.size() * 2, want.size());
    EXPECT_EQ(std::memcmp(m->audio().pcm.data(), want.data(), want.size()), 0);
}
TEST_F(Film, SilentFilmAndUnknownSound) {
    const auto silent = open(avi({picture(kWhite)}, {.audio = false}));
    ASSERT_TRUE(silent) << error_;
    EXPECT_TRUE(silent->audio().pcm.empty());
    const auto odd = open(avi({picture(kWhite)}, {.audio_format = 0x161}));
    ASSERT_TRUE(odd) << error_; // the pictures are still worth showing
    EXPECT_TRUE(odd->audio().pcm.empty());
    EXPECT_EQ(colour(odd->frame(0)), 0xffffffu);
}
TEST_F(Film, DroppedAndDamagedPicturesRepeatTheLastOne) {
    const auto m = open(avi({picture(kWhite), Bytes(), picture(kWhite).substr(0, 100), picture(kBlack), picture(kWhite)}));
    ASSERT_TRUE(m) << error_;
    const int black = m->frames() - 2; // demuxers may leave the empty picture out
    for (int i = 0; i < black; ++i) EXPECT_EQ(colour(m->frame(i)), 0xffffffu) << i;
    EXPECT_EQ(colour(m->frame(black)), 0u);
    EXPECT_EQ(colour(m->frame(black + 1)), 0xffffffu);
}
TEST_F(Film, PicturesWithoutNewContentShowThePreviousOneAfterAJump) { // the subtitle films have many of these
    const auto m = open(avi({picture(kBlack), picture(kWhite), picture(kBlack).substr(0, 100), picture(kBlack)}));
    ASSERT_TRUE(m) << error_;
    EXPECT_EQ(colour(m->frame(2)), 0xffffffu);
    m->frame(0);
    EXPECT_EQ(colour(m->frame(2)), 0xffffffu);
}
TEST_F(Film, CutOffFileShowsWhatIsThere) {
    const Bytes whole = avi({picture(kWhite), picture(kWhite), picture(kWhite), picture(kWhite)});
    const auto m = open(whole.substr(0, whole.size() / 2));
    ASSERT_TRUE(m) << error_;
    EXPECT_GE(m->frames(), 1); EXPECT_LT(m->frames(), 4);
    EXPECT_EQ(colour(m->frame(0)), 0xffffffu);
}
TEST_F(Film, UnusableFilesAreExplained) {
    EXPECT_FALSE(Movie::open("/nonexistent/film.m13", error_)); EXPECT_FALSE(error_.empty());
    for (const Bytes& bad : {Bytes(), Bytes(5000, 'x'), avi({}), avi({picture(kWhite)}, {.video = false}), avi({picture(kWhite)}, {.codec = "ZZZZ"}), avi({picture(kWhite)}).substr(0, 60)}) {
        error_.clear();
        EXPECT_FALSE(open(bad));
        EXPECT_FALSE(error_.empty());
    }
}
TEST(OriginalFilms, EveryFilmDecodes) {
    const char* game = std::getenv("HGN_GAME_DIR");
    if (!game) GTEST_SKIP() << "HGN_GAME_DIR is not set";
    int films = 0;
    for (const auto& e : fs::recursive_directory_iterator(game)) {
        if (e.path().extension() != ".m13") continue;
        std::string error;
        const auto m = Movie::open(e.path(), error);
        ASSERT_TRUE(m) << e.path() << ": " << error;
        ++films;
        EXPECT_DOUBLE_EQ(m->fps(), 12) << e.path();
        const auto* f = m->frame(std::min(40, m->frames() - 1));
        ASSERT_TRUE(f) << e.path();
        EXPECT_EQ(f->rgb.size(), size_t(m->width() * m->height()));
    }
    EXPECT_GT(films, 0);
}
