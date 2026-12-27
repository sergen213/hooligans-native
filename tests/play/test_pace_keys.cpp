#include "play/pace_keys.h"
#include <gtest/gtest.h>
using namespace hgn::play::pace_keys;

namespace {
constexpr int32_t duration(int32_t speed) { return (speed < 50 ? (100 - speed) * 40 : speed > 55 ? 3760 - 32 * speed : 2000) / 24; } // as mission::set_game_speed
} // namespace

TEST(PaceKeys, FiveStagesBetweenTheEndsOfTheSlider) {
    EXPECT_EQ(duration(kStages.front()), 158);
    EXPECT_EQ(duration(kStages[2]), 83);
    EXPECT_EQ(duration(kStages.back()), 23);
    int32_t speed = kStages.front();
    for (int32_t stage = 2; stage <= 5; ++stage) {
        const int32_t next = faster(speed);
        EXPECT_LT(duration(next), duration(speed));
        EXPECT_EQ(stage_number(next), stage);
        EXPECT_EQ(slower(next), speed);
        speed = next;
    }
}
TEST(PaceKeys, StopsAtTheEnds) {
    EXPECT_EQ(faster(kStages.back()), kStages.back());
    EXPECT_EQ(slower(kStages.front()), kStages.front());
    EXPECT_EQ(slower(0), kStages.front());        // a profile may hold less than the slider allows
}
TEST(PaceKeys, FromBetweenTwoStagesToTheNearerSide) {
    EXPECT_EQ(faster(55), 84);
    EXPECT_EQ(slower(55), 50);
    EXPECT_EQ(faster(49), 50);
    EXPECT_EQ(slower(49), 31);
}
TEST(PaceKeys, TheChoiceHoldsUntilTheSliderMoves) {
    Choice c;
    EXPECT_EQ(c.speed(55), 55);
    c.choose(84);
    EXPECT_EQ(c.speed(55), 84);
    EXPECT_EQ(c.speed(20), 20);
    EXPECT_EQ(c.speed(55), 55);                   // it does not come back
    c.choose(5);
    c.go_back();
    EXPECT_EQ(c.speed(55), 55);
}
