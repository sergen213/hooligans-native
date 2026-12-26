#include "play/shade.h"
#include <algorithm>
#include <gtest/gtest.h>
using namespace hgn::play;

namespace {
constexpr uint8_t kDark = 100;
Outline block(int left, int top, int width, int height) { return {left, top, width, height, std::vector<uint8_t>(size_t(width) * size_t(height), 1)}; }
int count(const CastShadow& s) { return int(std::ranges::count_if(s.dark, [](uint8_t d) { return d > 0; })); }
Shade shade_with(const CastShadow& s, int x, int y) {
    Shade r;
    r.begin(300, 300);
    r.add(s, x, y);
    return r;
}
}

TEST(Shade, FallsWhereThePaintedOnesDo) {         // a lamp of 72 pixels has the shadow of its top 5 to the left and 29 up
    const Shade s = shade_with(shadow_of_figure(block(-1, -72, 3, 73), 72, kDark), 100, 150);
    EXPECT_EQ(s.at(100, 149), kDark);
    EXPECT_EQ(s.at(95, 122), kDark);
    EXPECT_EQ(s.at(100, 122), 0);
    EXPECT_EQ(s.at(95, 119), 0);
    EXPECT_EQ(s.at(100, 153), 0);
}
TEST(Shade, ShadowOfAHouseIsOnlySeenOnItsLeft) {  // one wall that runs down to the right, 80 long and 100 high, with a door step
    Outline o{0, 0, 80, 140, std::vector<uint8_t>(80 * 140)};
    for (int x = 0; x < 80; ++x) for (int y = x / 2; y < x / 2 + (x > 50 && x < 65 ? 106 : 100); ++y) o.seen[size_t(y) * 80 + size_t(x)] = 1;
    const Shade s = shade_with(shadow_of_body(o, kDark), 100, 100);
    int left = 0;
    for (int y = 0; y < 300; ++y)
        for (int x = 0; x < 300; ++x) {
            const auto on_house = [&](int row) { return x >= 100 && x < 180 && row >= 100 && row < 240 && o.seen[size_t(row - 100) * 80 + size_t(x - 100)]; };
            const bool of_step = x >= 148 && x < 151;     // the step has a small one of its own on its left
            if (s.at(x, y) < 10 || on_house(y) || of_step) continue; // the rim is faint
            EXPECT_LT(x, 100) << y;
            EXPECT_GE(x, 92) << y;                // 7 % of the height
            ++left;
        }
    EXPECT_GT(left, 50);
}
TEST(Shade, WhatHangsInTheAirThrowsItsShadowOnTheGround) { // the arm of a crane, 100 above the foot
    Outline o{0, 0, 60, 101, std::vector<uint8_t>(60 * 101)};
    for (int y = 0; y < 101; ++y) o.seen[size_t(y) * 60] = 1;
    for (int x = 0; x < 60; ++x) o.seen[size_t(x)] = 1;
    const Shade s = shade_with(shadow_of_body(o, kDark), 100, 100);
    EXPECT_EQ(s.at(140, 100), 0);                 // not at the arm itself
    int row = 0;
    for (int y = 100; y < 200; ++y) if (s.at(140, y)) row = y;
    EXPECT_NEAR(row, 200 - 24 - 0.4 * 76, 3);     // the ground there lies half as far up as it is away
}
TEST(Shade, OverlappingShadowsDoNotAddUp) {
    const CastShadow one = shadow_of_figure(block(0, 0, 30, 60), 59, kDark);
    Shade s = shade_with(one, 100, 100);
    s.add(one, 105, 100);
    for (int y = 0; y < 300; ++y) for (int x = 0; x < 300; ++x) ASSERT_LE(s.at(x, y), kDark);
    EXPECT_EQ(s.at(115, 150), kDark);
}
TEST(Shade, StaysInsideTheView) {                 // the sanitizer builds look for writes beside it
    const CastShadow man = shadow_of_figure(block(-6, -30, 12, 30), 29, kDark), house = shadow_of_body(block(-40, -200, 120, 240), kDark);
    std::vector<uint16_t> view(64 * 48, 0xffff);
    for (const int x : {-300, -10, 0, 30, 63, 90, 400})
        for (const int y : {-300, -10, 0, 20, 47, 70, 400}) {
            Shade s;
            s.begin(64, 48);
            s.add(man, x, y);
            s.add(house, x, y);
            s.darken(view.data());
        }
}
TEST(Shade, NextPictureBeginsBright) {
    Shade s;
    s.begin(64, 48);
    s.add(shadow_of_figure(block(0, 0, 20, 20), 19, kDark), 20, 20);
    s.begin(64, 48);
    std::vector<uint16_t> view(64 * 48, 0x1234);
    s.darken(view.data());
    for (const uint16_t p : view) ASSERT_EQ(p, 0x1234);
}
TEST(Shade, AnEmptyPictureCastsNothing) {
    EXPECT_EQ(count(shadow_of_body({}, kDark)), 0);
    EXPECT_EQ(count(shadow_of_figure({}, 0, kDark)), 0);
    EXPECT_EQ(count(shadow_of_body({0, 0, 10, 10, std::vector<uint8_t>(100)}, kDark)), 0);
}
TEST(Shade, WithoutDarknessColoursStay) {
    for (uint32_t c = 0; c < 0x10000; c += 37) {
        EXPECT_EQ(darkened(uint16_t(c), 0), c);
        const uint16_t d = darkened(uint16_t(c), 128);
        EXPECT_LE(d >> 11, c >> 11);
        EXPECT_LE(d >> 5 & 63, c >> 5 & 63);
        EXPECT_LE(d & 31, c & 31);
    }
}
