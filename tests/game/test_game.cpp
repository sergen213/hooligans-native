#include "game/camera.h"
#include "game/cursor.h"
#include "game/viewport.h"
#include <gtest/gtest.h>

using namespace hgn;
using namespace hgn::game;

TEST(PictureSize, FollowsTheShapeOfTheWindow) {
    struct Window { int w, h; };
    for (const Window w : {Window{1280, 720}, {1280, 800}, {1920, 1080}, {1920, 1200}, {2560, 1440}, {2560, 1600}, {2560, 1080}, {3440, 1440}, {3840, 1600}, {3840, 2160}, {5120, 1440}})
        for (const int height : {480, 540, 600, 720, 768, 800, 960}) {
            SCOPED_TRACE(testing::Message() << w.w << "x" << w.h << " at " << height);
            Settings s;
            s.aspect = Aspect::Wide; s.game_height = height;
            const Size p = picture_size(s, w.w, w.h);
            EXPECT_EQ(p.height, height);
            EXPECT_EQ(p.width % 8, 0);
            EXPECT_LE(p.width, kLargestPicture.width);
            const double exact = double(height) * w.w / w.h;
            EXPECT_NEAR(p.width, std::min(exact, double(kLargestPicture.width)), 4.01);
            s.aspect = Aspect::Original;
            EXPECT_NEAR(picture_size(s, w.w, w.h).width, height * 4.0 / 3.0, 4.01);
        }
}

TEST(PictureSize, NeverLeavesTheLimitsOfMenusAndLevels) {
    Settings s;
    for (const Aspect a : {Aspect::Original, Aspect::Wide}) for (const int h : {-1, 0, 479, 481, 961, 100000}) for (const int w : {0, 1, 600, 100000}) {
        s.aspect = a; s.game_height = h;
        const Size p = picture_size(s, w, 900);
        EXPECT_GE(p.width, 640); EXPECT_GE(p.height, 480); EXPECT_LE(p.width, 2120); EXPECT_LE(p.height, 960);
        EXPECT_GE(p.width * 3, p.height * 4 - 16);    // the menus are 4:3: a tall window gets bars, not a narrow picture
    }
}

TEST(PictureSize, ClassicIsTheSizeTheGameWasShippedWith) {
    Settings s;
    s.apply_classic();
    const Size p = picture_size(s, 3440, 1440);
    EXPECT_EQ(p.width, 800); EXPECT_EQ(p.height, 600);
}

TEST(Camera, ScrollSpeedScalesTheChosenSpeedAndNeverStops) {
    EXPECT_EQ(scaled_scroll(13, 100), 13);
    EXPECT_EQ(scaled_scroll(10, 250), 25);
    EXPECT_EQ(scaled_scroll(1, 10), 1);
    EXPECT_EQ(scaled_scroll(0, 300), 0);
}
// The parts of a step must add up to exactly the way of the original, in both directions.
TEST(Camera, PartsEndWhereTheOriginalJumps) {
    static_assert(part_of_way(62, 0) == 0 && part_of_way(-62, 0) == 0);
    for (const int whole : {62, -62, 1, -1, 7, 124}) {
        int last = 0;
        for (int i = 0; i <= 100; ++i) {
            const int at = part_of_way(whole, i / 100.0);
            EXPECT_LE(std::abs(last), std::abs(at));
            EXPECT_EQ(part_of_way(-whole, i / 100.0), -at);
            last = at;
        }
        EXPECT_EQ(last, whole);
    }
}

TEST(Pointer, EnlargingRepeatsWholePixelsAndMovesTheHotSpotWithThem) {
    const Pointer p{{0xff0000ffu, 0, 0, 0xff00ff00u}, 2, 2, 1, 1};
    const Pointer q = enlarge(p, 3);
    ASSERT_EQ(q.width, 6); ASSERT_EQ(q.height, 6);
    for (int y = 0; y < 6; ++y) for (int x = 0; x < 6; ++x) EXPECT_EQ(q.rgba[size_t(y * 6 + x)], p.rgba[size_t(y / 3 * 2 + x / 3)]);
    EXPECT_EQ(q.hot_x / 3, 1); EXPECT_EQ(q.hot_y / 3, 1);
    const Pointer hidden = enlarge(Pointer{}, 2);
    EXPECT_TRUE(hidden.rgba.empty());
    const Pointer small = enlarge(p, 0.1);
    EXPECT_EQ(small.width, 1); EXPECT_EQ(small.hot_x, 0);
}
