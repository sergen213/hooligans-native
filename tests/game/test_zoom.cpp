#include "game/zoom.h"
#include "platform/events.h"
#include <gtest/gtest.h>

using namespace hgn;
using namespace hgn::game;

TEST(Zoom, CutsOutWhatWasDrawnOverTheCity) {
    constexpr int kStride = 10;
    std::vector<uint16_t> before(6 * 4), after(kStride * 4);
    for (int y = 0; y < 4; ++y) for (int x = 0; x < 6; ++x) before[size_t(y * 6 + x)] = after[size_t(y * kStride + x)] = uint16_t(y * 6 + x + 1);
    after[1 * kStride + 2] = 0xf800;
    after[2 * kStride + 4] = 0xffff;
    after[1 * kStride + 8] = 0x1234;                  // beside the area
    Cutout c;
    c.area = {100, 50, 6, 4};
    zoom::cut(c, before.data(), after.data(), kStride, zoom::Cut::Changed);
    EXPECT_EQ(c.drawn, (Area{102, 51, 3, 2}));
    EXPECT_EQ(c.pixels, (std::vector<uint32_t>{0xff0000ff, 0, 0, 0, 0, 0xffffffff}));
    zoom::cut(c, before.data(), after.data(), kStride, zoom::Cut::All); // a panel is a panel, also where the city has the same colour
    EXPECT_EQ(c.drawn, c.area);
    for (const uint32_t p : c.pixels) EXPECT_EQ(p >> 24, 255u);
    std::vector<uint16_t> same(kStride * 4);
    for (int y = 0; y < 4; ++y) for (int x = 0; x < 6; ++x) same[size_t(y * kStride + x)] = before[size_t(y * 6 + x)];
    zoom::cut(c, before.data(), same.data(), kStride, zoom::Cut::Changed);
    EXPECT_TRUE(c.pixels.empty());
    before[9] = same[1 * kStride + 3] = 0;            // a black dot on a black city
    zoom::cut(c, before.data(), same.data(), kStride, zoom::Cut::ChangedOrBlack);
    EXPECT_EQ(c.drawn, (Area{103, 51, 1, 1}));
    EXPECT_EQ(c.pixels, (std::vector<uint32_t>{0xff000000}));
}

TEST(Zoom, TheMouseIsEitherOnThePanelsOrInTheCity) {
    using Place = platform::MousePlace;
    for (const bool inside : {false, true}) for (const bool city : {false, true}) for (const int strip : {-1, 0, 3}) EXPECT_EQ(zoom::belongs(Place::kWholePicture, city, strip, inside), inside); // as ever
    EXPECT_FALSE(zoom::belongs(Place::kCity, false, -1, true)); // a panel of the game's picture that the player sees elsewhere
    EXPECT_TRUE(zoom::belongs(Place::kCity, true, -1, true));
    EXPECT_FALSE(zoom::belongs(Place::kCity, true, -1, false));
    EXPECT_TRUE(zoom::belongs(Place::kPanel, false, -1, true));
    for (int way = 0; way < 4; ++way) for (int other = 0; other < 4; ++other) for (const bool inside : {false, true})
        EXPECT_EQ(zoom::belongs(uint8_t(Place::kCity | Place::kFirstBorder << way), true, other, inside), way == other);
}

TEST(Zoom, TheCommandMenuMovesOnlyAsFarAsItMust) {
    EXPECT_EQ(zoom::push_inside(400, 47, 800), 0);
    EXPECT_EQ(zoom::push_inside(47, 47, 800), 0);
    EXPECT_EQ(zoom::push_inside(0, 47, 800), 47);
    EXPECT_EQ(zoom::push_inside(799, 47, 800), -46);
    EXPECT_EQ(zoom::push_inside(10, 100, 150), 65);   // larger than the window: in the middle
}
