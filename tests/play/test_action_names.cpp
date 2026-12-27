#include "play/action_names.h"
#include <gtest/gtest.h>
#include <string>
using namespace hgn::play;
using namespace hgn::play::action_names;

namespace {
constexpr int32_t kHeight = 13, kLetter = 7;      // about those of the font
constexpr Point kUpper{0, -32}, kRightUpper{32, -16}, kRightLower{32, 16}, kLeftLower{-32, 16}, kLeftUpper{-32, -16}, kLower{0, 32}, kMiddle{0, 0};
struct Entry { Command command; Point offset; };
struct Kind {                                     // everything that the menu can show for this kind of target at the same time
    const char* name;
    Target target;
    std::vector<Entry> icons;
};
const std::vector<Kind> kKinds{
    {"foreign person", Target::Person, {{kAttack, kMiddle}, {kThrowBrick, kLeftUpper}, {kShoot, kUpper}, {kFlirt, kRightLower}, {kMolotov, kRightUpper}, {kRunOver, kLower}}},
    {"own leader", Target::Person, {{kAttack, kLeftLower}, {kThrowBrick, kLeftUpper}, {kGetDope, kUpper}, {kMolotov, kRightUpper}, {kAddToGroup, kMiddle}}},
    {"selected leader", Target::Person, {{kChant, kRightUpper}, {kGetDope, kUpper}, {kRave, kLeftUpper}, {kAddToGroup, kMiddle}}},
    {"shop", Target::Building, {{kThrowBrick, kLeftUpper}, {kLoot, kMiddle}, {kMolotov, kUpper}, {kEnter, kLower}, {kRunOver, kLeftLower}}},
    {"house", Target::Building, {{kAttack, kLeftLower}, {kThrowBrick, kLeftUpper}, {kLoot, kRightLower}, {kMolotov, kUpper}, {kBurgle, kMiddle}, {kEnter, kLower}}},
    {"vehicle", Target::Vehicle, {{kAttack, kLeftLower}, {kThrowBrick, kLeftUpper}, {kShoot, kUpper}, {kMolotov, kRightUpper}, {kHijack, kMiddle}, {kEnter, kLower}}},
    {"object", Target::Object, {{kAttack, kLeftLower}, {kThrowTurret, kLeftUpper}, {kShoot, kUpper}, {kMolotov, kRightUpper}, {kPushBack, kMiddle}}},
    {"ground", Target::Ground, {{kBomb, kLeftLower}, {kMolotov, kRightUpper}}},
};
int32_t width_of(const char* text) { return int32_t(std::string(text).size()) * kLetter + 6; }
bool meet(const Box& a, const Box& b) { return a.left < b.left + b.width && b.left < a.left + a.width && a.top < b.top + b.height && b.top < a.top + a.height; }
struct Placed { std::vector<Box> icons, names; };
Placed place(const Kind& k, Point middle, const Box& view) {
    Placed p;
    std::vector<Point> icons;
    std::vector<Wanted> wanted;
    for (const Entry& e : k.icons) {
        wanted.push_back({int32_t(icons.size()), width_of(word(e.command, k.target))});
        icons.push_back({middle.x + e.offset.x, middle.y + e.offset.y});
        p.icons.push_back({icons.back().x - 14, icons.back().y - 14, 28, 28});
    }
    p.names = place_names(middle, icons, wanted, kHeight, view);
    return p;
}
void expect_free(const Placed& p, const Box& view) {
    for (size_t i = 0; i < p.names.size(); ++i) {
        const Box& n = p.names[i];
        if (!n.width) {                           // only for icons of which less than half is left
            const Point c{p.icons[i].left + 14, p.icons[i].top + 14};
            EXPECT_FALSE(meet({c.x, c.y, 1, 1}, view)) << i;
            continue;
        }
        ASSERT_GT(n.width, 0) << i;
        EXPECT_GE(n.left, view.left) << i;
        EXPECT_GE(n.top, view.top) << i;
        EXPECT_LE(n.left + n.width, view.left + view.width) << i;
        EXPECT_LE(n.top + n.height, view.top + view.height) << i;
        for (const Box& icon : p.icons) EXPECT_FALSE(meet(n, icon)) << i;
        for (size_t j = 0; j < i; ++j) EXPECT_FALSE(meet(n, p.names[j])) << i << ' ' << j;
    }
}
const Box kView{0, 0, 800, 600};
} // namespace

TEST(ActionNames, EveryCommandWithAnIconHasAName) {
    for (int32_t c = kGoTo; c <= kThrowTurret; ++c)
        for (const Target t : {Target::Ground, Target::Person, Target::Vehicle, Target::Building, Target::Object}) {
            const std::string name = word(Command(c), t);
            EXPECT_FALSE(name.empty()) << c;
            EXPECT_LE(name.size(), 15u) << name;
            for (const char letter : name) EXPECT_TRUE(letter == ' ' || letter == '-' || std::isalpha(static_cast<unsigned char>(letter))) << name; // others are not in every font
        }
}
TEST(ActionNames, TheWordsAreThoseOfTheManual) {
    const std::pair<Command, const char*> kWords[]{{kSelect, "Select"}, {kGoTo, "Move"}, {kThrowBrick, "Throw bricks"}, {kLoot, "Loot"}, {kLootInside, "Loot"}, {kShoot, "Shoot"}, {kChant, "Chant"},
        {kGetDope, "Give dope"}, {kFlirt, "Flirt"}, {kBomb, "Place bomb"}, {kMolotov, "Throw explosive"}, {kHijack, "Enter vehicle"}, {kPush, "Push"}, {kPushBack, "Push"}, {kBurgle, "Break-in"}, {kRave, "Rave"},
        {kLeave, "Exit vehicle"}, {kAddToGroup, "Group"}, {kRunOver, "Run-over"}, {kThrowTurret, "Brickturret"}};
    for (const auto& [command, text] : kWords)
        for (const Target t : {Target::Ground, Target::Person, Target::Vehicle, Target::Building, Target::Object}) EXPECT_STREQ(word(command, t), text);
}
TEST(ActionNames, TwoIconsHaveTheirNameByTheTarget) {
    EXPECT_STREQ(word(kAttack, Target::Person), "Attack");
    for (const Target t : {Target::Vehicle, Target::Building, Target::Object}) EXPECT_STREQ(word(kAttack, t), "Thrash");
    EXPECT_STREQ(word(kEnter, Target::Building), "Enter");
    EXPECT_STREQ(word(kEnter, Target::Vehicle), "Enter vehicle");
}
TEST(ActionNames, NamesLieOutsideOfTheirIcons) {
    for (const Kind& k : kKinds) {
        SCOPED_TRACE(k.name);
        const Placed p = place(k, {400, 300}, kView);
        expect_free(p, kView);
        int32_t lowest = 0;
        for (const Box& icon : p.icons) lowest = std::max(lowest, icon.top + icon.height);
        for (size_t i = 0; i < p.names.size(); ++i) {
            const Box &n = p.names[i], &icon = p.icons[i];
            const Point offset = k.icons[i].offset;
            const auto is_beside = [&] { return n.top + n.height / 2 == icon.top + icon.height / 2; };
            if (offset.x < 0) { EXPECT_LE(n.left + n.width, icon.left); EXPECT_TRUE(is_beside()); }
            else if (offset.x > 0) { EXPECT_GE(n.left, icon.left + icon.width); EXPECT_TRUE(is_beside()); }
            else if (offset.y < 0) EXPECT_LE(n.top + n.height, icon.top);
            else if (offset.y > 0) EXPECT_GE(n.top, icon.top + icon.height);
            else {                                // that of the middle is the lowest
                EXPECT_GE(n.top, lowest);
                for (size_t j = 0; j < i; ++j) EXPECT_GE(n.top, p.names[j].top);
            }
        }
    }
}
TEST(ActionNames, AtTheBordersNothingIsCoveredOrCutOff) { // the middle of the menu is where the mouse was, so the icons themselves may be cut off
    for (const Kind& k : kKinds)
        for (const Box& view : {kView, Box{100, 50, 400, 300}})
            for (const int32_t x : {0, 4, 20, 47, 70, 120, 200})
                for (const int32_t y : {0, 4, 20, 47, 60, 75, 150})
                    for (const bool from_right : {false, true})
                        for (const bool from_below : {false, true}) {
                            const Point middle{from_right ? view.left + view.width - 1 - x : view.left + x, from_below ? view.top + view.height - 1 - y : view.top + y};
                            SCOPED_TRACE(std::string(k.name) + ' ' + std::to_string(middle.x) + ' ' + std::to_string(middle.y));
                            expect_free(place(k, middle, view), view);
                            if (HasFailure()) return;
                        }
}
TEST(ActionNames, OnlyIconsThatCanBePointedAtHaveNames) {
    const Wanted name{0, 40};
    const auto has_name = [&](Point icon) { return place_names({icon.x + 32, icon.y}, {&icon, 1}, {&name, 1}, kHeight, kView)[0].width > 0; };
    EXPECT_TRUE(has_name({0, 300}));
    EXPECT_TRUE(has_name({-8, 300}));             // a part of the disc is left
    EXPECT_FALSE(has_name({-10, 300}));           // what is left lies where the mouse scrolls the map
    EXPECT_FALSE(has_name({-20, 300}));
    EXPECT_TRUE(has_name({807, 300}));
    EXPECT_FALSE(has_name({813, 300}));
    EXPECT_FALSE(has_name({300, 613}));
    EXPECT_TRUE(has_name({-6, -6}));
    EXPECT_FALSE(has_name({-11, -11}));           // the square reaches into the corner of the view, the disc does not
}
TEST(ActionNames, TheArrowsHaveOneNameBelowOrAbove) {
    constexpr Point kArrows[] = {{0, -32}, {22, -22}, {32, 0}, {22, 22}, {0, 32}, {-22, 22}, {-32, 0}, {-22, -22}};
    const Wanted name{-1, 34};
    const auto top_at = [&](Point middle) {
        std::vector<Point> icons;
        for (const Point a : kArrows) icons.push_back({middle.x + a.x, middle.y + a.y});
        const auto boxes = place_names(middle, icons, {&name, 1}, kHeight, kView);
        EXPECT_EQ(boxes.size(), 1u);
        EXPECT_EQ(boxes[0].width, 34);
        return boxes[0].top - middle.y;
    };
    EXPECT_GE(top_at({400, 300}), 46);
    EXPECT_LE(top_at({400, 560}) + kHeight, -46);
}
TEST(ActionNames, WithoutRoomThereIsNoName) {
    const Point icon{20, 20};
    const Wanted name{0, 60};
    EXPECT_EQ(place_names(icon, {&icon, 1}, {&name, 1}, kHeight, {0, 0, 50, 40})[0].width, 0);
    EXPECT_TRUE(place_names(icon, {}, {}, kHeight, kView).empty());
}
