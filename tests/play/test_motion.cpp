#include "play/motion.h"
#include <gtest/gtest.h>
#include <cstdlib>
using namespace hgn::play::motion;
using hgn::ui::Point;

namespace {
constexpr hgn::guest::addr kPerson = 0x1000, kSmoke = 0x2000;
constexpr Known at(int32_t x, int32_t y, uint32_t steps, hgn::guest::addr table = kPerson) { return {{x, y}, steps, table}; }
void expect_point(Point p, int32_t x, int32_t y) {
    EXPECT_EQ(p.x, x);
    EXPECT_EQ(p.y, y);
}
} // namespace

TEST(Motion, BeginsAtTheOldPlaceAndEndsAtTheNewOne) {
    constexpr Point way = way_from(at(110, 48, 7), at(104, 52, 8));
    expect_point(rest_of_way(way, 0), 6, -4);
    expect_point(rest_of_way(way, 1), 0, 0);
}
TEST(Motion, NeverTurnsBackAndTakesSmallSteps) {
    for (const int32_t way : {-100, -7, -1, 1, 5, 100}) {
        int32_t last = way;
        for (int i = 0; i <= 200; ++i) {
            const Point rest = rest_of_way({way, -way}, i / 200.0);
            EXPECT_EQ(rest.x, -rest.y);           // the same in both directions
            EXPECT_LE(std::abs(rest.x), std::abs(last));
            EXPECT_LE(std::abs(rest.x - last), 1);
            last = rest.x;
        }
    }
}
TEST(Motion, JumpsAreDrawnAtOnce) {
    expect_point(way_from(at(0, 0, 1), at(kFarthest, -kFarthest, 2)), -kFarthest, kFarthest);
    expect_point(way_from(at(0, 0, 1), at(kFarthest + 1, 0, 2)), 0, 0);
    expect_point(way_from(at(0, 0, 1), at(3, -kFarthest - 1, 2)), 0, 0); // also not in the direction that is near
}
TEST(Motion, AnotherSpriteAtTheSameAddressDoesNotGlide) {
    expect_point(way_from(at(0, 0, 9), at(5, 5, 1)), 0, 0);        // has just been started
    expect_point(way_from(at(0, 0, 9), at(5, 5, 11)), 0, 0);       // was not seen in the last step
    expect_point(way_from(at(0, 0, 1), at(5, 5, 2, kSmoke)), 0, 0);
}
