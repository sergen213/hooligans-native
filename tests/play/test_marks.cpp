#include "play/marks.h"
#include <algorithm>
#include <gtest/gtest.h>
#include <string>
using namespace hgn::play;

namespace {
constexpr uint16_t kGround = 0x1234, kMark = 0xffff;
struct Picture {
    int width, height;
    std::vector<uint16_t> pixels = std::vector<uint16_t>(size_t(width) * size_t(height), kGround);
    Canvas canvas() { return {pixels.data(), width, height}; }
    uint16_t at(int x, int y) const { return pixels[size_t(y) * size_t(width) + size_t(x)]; }
    std::vector<std::string> marks() const {      // # where the mark is
        std::vector<std::string> rows;
        for (int y = 0; y < height; ++y) {
            rows.emplace_back();
            for (int x = 0; x < width; ++x) rows.back() += at(x, y) == kMark ? '#' : '.';
        }
        return rows;
    }
};
Outline outline(int left, int top, const std::vector<std::string>& rows) {
    Outline o{left, top, int(rows[0].size()), int(rows.size()), {}};
    for (const std::string& row : rows) for (const char c : row) o.seen.push_back(c == '#');
    return o;
}
// The part of a large picture that a view at this place shows must be the same as what is drawn into the view.
template <class Draw> void expect_cut(Draw draw) {
    constexpr int kSize = 24, kAround = 60;
    for (const int x : {-55, -9, -8, -1, 0, 1, 12, 22, 23, 24, 32, 55})
        for (const int y : {-55, -5, -1, 0, 1, 12, 22, 23, 24, 28, 55}) {
            Picture view{kSize, kSize}, large{kSize + 2 * kAround, kSize + 2 * kAround};
            draw(view.canvas(), x, y);
            draw(large.canvas(), x + kAround, y + kAround);
            for (int row = 0; row < kSize; ++row)
                for (int column = 0; column < kSize; ++column) ASSERT_EQ(view.at(column, row), large.at(column + kAround, row + kAround)) << x << ' ' << y << ' ' << column << ' ' << row;
        }
}
int red(uint16_t c) { return c >> 11; }
int green(uint16_t c) { return c >> 5 & 63; }
} // namespace

TEST(Marks, OutlineLiesAroundWhatIsSeen) {
    Picture p{9, 7};
    draw_outline(p.canvas(), outline(-1, -3, {".#.", "###", "#.#"}), 4, 5, kMark);
    EXPECT_EQ(p.marks(), (std::vector<std::string>{
        ".........",
        "....#....",
        "...#.#...",
        "..#...#..",
        "..#.#.#..",
        "...#.#...",
        "........."}));
}
TEST(Marks, OutlineHasHolesToo) {                 // between the arm and the body
    Picture p{7, 7};
    draw_outline(p.canvas(), outline(0, 0, {"###", "#.#", "###"}), 2, 2, kMark);
    EXPECT_EQ(p.at(3, 3), kMark);
    for (const int x : {2, 4}) EXPECT_EQ(p.at(x, 3), kGround);
}
TEST(Marks, OutlineIsCutAtTheBorders) {
    const Outline o = outline(-3, -5, {".###..", "######", "##..##", ".####.", ".#..#."});
    expect_cut([&](const Canvas& c, int x, int y) { draw_outline(c, o, x, y, kMark); });
}
TEST(Marks, NothingSeenHasNoOutline) {
    Picture p{8, 8};
    draw_outline(p.canvas(), {}, 4, 4, kMark);
    draw_outline(p.canvas(), outline(0, 0, {"...", "..."}), 2, 2, kMark);
    EXPECT_EQ(std::ranges::count(p.pixels, kGround), 64);
}
TEST(Marks, BarIsCutAtTheBorders) {
    expect_cut([](const Canvas& c, int x, int y) { draw_bar(c, x, y, 0.6f); });
}
TEST(Marks, BarHasARimAndIsAsLongAsTheHealth) {
    const auto length = [](float health) {
        Picture p{30, 12};
        draw_bar(p.canvas(), 15, 8, health);
        int left = 30, top = 12, right = -1, bottom = -1, full = 0;
        for (int y = 0; y < 12; ++y) for (int x = 0; x < 30; ++x) if (p.at(x, y) != kGround) {
            left = std::min(left, x); right = std::max(right, x);
            top = std::min(top, y); bottom = std::max(bottom, y);
        }
        EXPECT_EQ(left, 6);
        EXPECT_EQ(right, 23);
        EXPECT_EQ(top, 4);
        EXPECT_EQ(bottom, 8);
        for (int x = 6; x <= 23; ++x) for (const int y : {4, 8}) EXPECT_EQ(p.at(x, y), p.at(6, 6));
        for (int x = 7; x < 23; ++x) full += p.at(x, 6) == health_color(health);
        return full;
    };
    EXPECT_EQ(length(1), kBarWidth);
    EXPECT_EQ(length(0.99f), kBarWidth - 1);      // hurt, if only a little
    EXPECT_EQ(length(0.5f), kBarWidth / 2);
    EXPECT_EQ(length(0.001f), 1);
    EXPECT_EQ(length(0), 0);
    EXPECT_EQ(length(1.5f), kBarWidth);
    EXPECT_EQ(length(-1), 0);
}
TEST(Marks, ColourGoesFromGreenOverYellowToRed) {
    EXPECT_EQ(health_color(1), 63 << 5);
    EXPECT_EQ(health_color(0.5f), 31 << 11 | 63 << 5);
    EXPECT_EQ(health_color(0), 31 << 11);
    for (int i = 1; i <= 100; ++i) {
        const uint16_t less = health_color(float(i - 1) / 100), more = health_color(float(i) / 100);
        EXPECT_GE(red(less), red(more));
        EXPECT_LE(green(less), green(more));
    }
}
