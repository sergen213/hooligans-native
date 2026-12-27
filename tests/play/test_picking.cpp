#include "play/picking.h"
#include <gtest/gtest.h>
#include <vector>
using namespace hgn::play;
using namespace hgn::play::picking;

namespace {
constexpr float kReach = 16;
Candidate foreign(int32_t x, int32_t y, int32_t depth = 0) { return {{x, y}, false, depth}; }
Candidate own(int32_t x, int32_t y, int32_t depth = 0) { return {{x, y}, true, depth}; }
int32_t pick(const std::vector<Candidate>& people, Point pointer = {100, 100}) { return nearest(people, pointer, kReach); }
} // namespace

TEST(Picking, ReachesSixteenPixelsInEveryDirection) {
    for (const auto& [x, y] : {std::pair{16, 0}, {-16, 0}, {0, 16}, {0, -16}, {11, 11}, {-11, 11}, {0, 0}}) EXPECT_EQ(pick({own(100 + x, 100 + y)}), 0) << x << ' ' << y;
    for (const auto& [x, y] : {std::pair{17, 0}, {-17, 0}, {0, 17}, {0, -17}, {12, 11}, {16, 1}, {-12, -12}}) EXPECT_EQ(pick({own(100 + x, 100 + y)}), -1) << x << ' ' << y;
}
TEST(Picking, NobodyIsThere) {
    EXPECT_EQ(pick({}), -1);
    EXPECT_EQ(nearest(std::vector{own(100, 100)}, {101, 100}, 0), -1);
}
TEST(Picking, TakesTheNearestEvenBesideOwnPeople) {
    EXPECT_EQ(pick({own(110, 100), foreign(100, 91), own(100, 111, 500)}), 1);
    EXPECT_EQ(pick({foreign(100, 91), own(110, 100)}), 0);
}
TEST(Picking, AtTheSameDistanceTheOwnOne) {
    EXPECT_EQ(pick({foreign(95, 100, 900), own(105, 100, 1)}), 1);
    EXPECT_EQ(pick({own(105, 100, 1), foreign(95, 100, 900)}), 0);
    EXPECT_EQ(pick({foreign(103, 104, 900), own(100, 105, 1)}), 1); // 3-4-5
}
TEST(Picking, ThenTheOneInFront) {
    EXPECT_EQ(pick({own(95, 100, 3), own(105, 100, 7), own(100, 105, 5)}), 1);
    EXPECT_EQ(pick({foreign(105, 100, 7), foreign(95, 100, 3)}), 0);
}
TEST(Picking, FarPlacesDoNotOverflow) {
    EXPECT_EQ(nearest(std::vector{own(INT32_MAX, INT32_MIN), own(-5, 3)}, {0, 0}, kReach), 1);
    EXPECT_EQ(nearest(std::vector{own(INT32_MIN, INT32_MIN)}, {INT32_MAX, INT32_MAX}, kReach), -1);
}
TEST(Picking, ReachFollowsTheZoom) {
    EXPECT_EQ(nearest(std::vector{own(108, 100)}, {100, 100}, 8), 0);
    EXPECT_EQ(nearest(std::vector{own(108, 100)}, {100, 100}, 7.9f), -1);
}
TEST(Picking, TheGameSelectsWithARectangleFromFourPixelsOn) { // both ways, with the one under the mouse
    EXPECT_FALSE(is_rectangle({50, 50}, {50, 50}));
    EXPECT_FALSE(is_rectangle({50, 50}, {52, 52}));
    EXPECT_TRUE(is_rectangle({50, 50}, {53, 53}));
    EXPECT_FALSE(is_rectangle({50, 50}, {47, 47}));
    EXPECT_TRUE(is_rectangle({50, 50}, {46, 46}));
    EXPECT_FALSE(is_rectangle({50, 50}, {90, 51})); // the map scrolled to the side
}
TEST(Picking, ADragIsNoClick) {
    EXPECT_TRUE(is_still({50, 50}, {50, 50}));
    EXPECT_TRUE(is_still({50, 50}, {55, 49}));    // the hand trembled
    EXPECT_FALSE(is_still({50, 50}, {90, 51}));   // too flat for a rectangle
    EXPECT_FALSE(is_still({50, 50}, {50, 41}));
}

namespace {
Candidate person(int32_t number, int32_t x, int32_t y = 100) { return {{x, y}, true, y, number, uint32_t(number) * 100}; }
Chosen chosen(int32_t number) { return {number, uint32_t(number) * 100}; }
uint32_t show(History& h, const std::vector<Candidate>& people, Point pointer = {}, Chosen marked = {}, bool is_mark_drawn = true, Point view = {}) {
    Places& p = h.begin();
    p.people = people;
    p.view = view;
    p.pointer = pointer;
    p.marked = marked;
    p.has_answer = true;
    h.keep(is_mark_drawn);
    return h.newest()->number;
}
} // namespace

TEST(Seen, TheMarkedOneIsTakenAndNotTheNearest) {
    History h;
    const uint32_t seen = show(h, {person(1, 90), person(2, 104)}, {100, 100}, chosen(1));
    show(h, {person(1, 80), person(2, 100)}, {100, 100}, chosen(2)); // the next step, before the game hears of the click
    EXPECT_EQ(choose(*h.find(seen), {100, 100}, kReach), chosen(1));
}
TEST(Seen, WhereNobodyWasMarkedNobodyIsTaken) {
    History h;
    show(h, {person(1, 104)}, {100, 100});       // for example over a building
    EXPECT_EQ(choose(*h.newest(), {100, 100}, kReach), Chosen{});
}
TEST(Seen, AMouseThatMovedSinceTakesTheNearestOfThatPicture) {
    History h;
    const uint32_t seen = show(h, {person(1, 90), person(2, 130)}, {95, 100}, chosen(1));
    show(h, {person(1, 120), person(2, 90)});
    EXPECT_EQ(choose(*h.find(seen), {128, 100}, kReach), chosen(2));
    EXPECT_EQ(choose(*h.find(seen), {300, 100}, kReach), Chosen{});
}
TEST(Seen, TheMarkCountsWhileItIsNearEnough) {
    History h;
    show(h, {person(1, 90), person(2, 104)}, {92, 100}, chosen(1));
    EXPECT_EQ(choose(*h.newest(), {100, 100}, kReach), chosen(1));
    EXPECT_EQ(choose(*h.newest(), {107, 100}, kReach), chosen(2));
}
TEST(Seen, AMarkOfLongAgoDoesNotCountAgain) {    // the memory of old pictures is used again
    History h;
    for (int32_t i = 0; i < 200; ++i) show(h, {person(1, i)}, {100, 100}, chosen(1));
    Places& next = h.begin();
    next.people = {person(1, 88), person(2, 101)};
    EXPECT_EQ(choose(next, {100, 100}, kReach), chosen(2));
}
TEST(Seen, TheNumberChangesOnlyWithThePicture) {
    History h;
    const uint32_t first = show(h, {person(1, 90)});
    EXPECT_NE(first, 0u);
    EXPECT_EQ(show(h, {person(1, 90)}), first);
    EXPECT_EQ(show(h, {person(1, 90)}, {5, 5}), first);
    EXPECT_EQ(show(h, {person(1, 90)}, {95, 100}, chosen(1), false), first); // without health bars the mark cannot be seen
    EXPECT_EQ(choose(*h.find(first), {95, 100}, kReach), chosen(1));         // but it counts
    const uint32_t marked = show(h, {person(1, 90)}, {95, 100}, {});
    EXPECT_NE(marked, first);
    const uint32_t moved = show(h, {person(1, 91)}, {95, 100}, {});
    EXPECT_NE(moved, marked);
    EXPECT_NE(show(h, {person(1, 91)}, {95, 100}, {}, true, {20, 0}), moved); // scrolled
    EXPECT_NE(show(h, {person(1, 91), person(2, 300)}, {95, 100}, {}, true, {20, 0}), h.find(moved)->number);
}
TEST(Seen, AnOldPictureIsReplacedByTheNewest) {
    History h;
    EXPECT_EQ(h.newest(), nullptr);
    EXPECT_EQ(h.find(7), nullptr);
    std::vector<uint32_t> numbers;
    for (int32_t i = 0; i < 200; ++i) numbers.push_back(show(h, {person(1, i)}));
    const size_t kept = History::kLength - 1;
    for (size_t i = 0; i < 200; ++i) EXPECT_EQ(h.find(numbers[i])->number, i < 200 - kept ? numbers.back() : numbers[i]) << i;
    h.forget();
    EXPECT_EQ(h.find(numbers.back()), nullptr);
    EXPECT_GT(show(h, {}), numbers.back());       // a click from the mission before finds nobody
}
