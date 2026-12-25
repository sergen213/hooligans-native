// Messages nobody but an attacker sends, and the longest ones the original can send.
#include "match/checks.h"
#include <gtest/gtest.h>
#include <vector>
using namespace hgn;
using namespace hgn::match;
using namespace std::string_literals;

namespace {
class Checks : public testing::Test {
protected:
    static constexpr uint32_t kSize = kBadgeSide * kBadgeSide * 2; // 19208: 18 blocks and 776 bytes
    void SetUp() override {
        ASSERT_TRUE(guest::init_memory());
        for (uint32_t k = 0; k < kKindsOfGame; ++k)
            for (uint32_t i = 0; i < 4; ++i) kinds_[k].settings[i] = {0x500000 + i, 5, 1000, 1, i == 3 ? 0 : 50, 1, 1, 0};
        for (const int player : {1, 2}) {
            auto* const p = guest::ptr<base::Image>(guest::alloc(sizeof(base::Image)));
            p->header = head();
            p->pixels = {guest::alloc(kSize)};
            pictures_[player] = {guest::to_guest(p)};
        }
    }
    static base::Image::Header head(uint32_t width = kBadgeSide, uint32_t height = kBadgeSide) {
        base::Image::Header h{};
        h.width = width; h.height = height; h.bits = 16; h.flags = 2; h.pitch = width * 2; h.size = h.pitch * height; h.red = 0xf800; h.green = 0x7e0; h.blue = 0x1f;
        return h;
    }
    Badges badges() const { return {std::span<const port::Ptr<base::Image>, kBadges>(pictures_), std::span<const uint32_t, kBadges>(done_), own_}; }
    bool from_host(const std::string& s) const { return acceptable_text(s, Sender::Host, std::span<const KindOfGame, kKindsOfGame>(kinds_), badges()); }
    bool from_guest(const std::string& s) const { return acceptable_text(s, Sender::Guest, std::span<const KindOfGame, kKindsOfGame>(kinds_), badges()); }
    std::string settings(int kind, size_t size = 92) const {
        std::string s = "4 " + std::to_string(kind) + ' ' + std::to_string(size);
        s.resize(11);
        return s.append(reinterpret_cast<const char*>(kinds_[kind & 3].settings), 92);
    }
    static std::string badge(const std::string& text, const base::Image::Header& h) {
        std::string s = text;
        s.resize(kBadgeContent + sizeof(base::Object));
        s.append(reinterpret_cast<const char*>(&h), sizeof h);
        s.resize(kBadgeContent + sizeof(base::Image));
        return s;
    }
    static std::string block(const std::string& text, size_t bytes) { std::string s = text; s.resize(kBadgeContent + bytes); return s; }

    KindOfGame kinds_[kKindsOfGame]{};
    port::Ptr<base::Image> pictures_[kBadges]{};
    uint32_t done_[kBadges]{};
    int32_t own_ = 2;
};

TEST_F(Checks, WhatTheOriginalSendsPasses) {
    for (const std::string& s : {""s, "1 2 14134578 BULCH\0"s, "1 2 -5 BULCH\0"s, "2 0 MPlevel2\0"s, "2 0 \0"s, "3 0 BULCH\0"s, "3 3 \0"s, "3 1 TWO|WORDS\0"s, "5 P\0"s, "5 R\0"s, "6 0 1\0\0\0\0"s, "6 8 2\0\0\0\0"s,
                                 "6 9 2\0\0\0\0"s, "7 9 1\0\0\0\0"s, "9 2\0"s})
        EXPECT_TRUE(from_host(s)) << s;
    EXPECT_TRUE(from_host(settings(3)));
    EXPECT_TRUE(from_host(badge("7 1 2", head())));
    EXPECT_TRUE(from_guest(badge("6 1 2", head())));
    EXPECT_TRUE(from_guest(block("7 8 1", 1)));
    done_[2] = 18 * kBlock;                       // what is left
    EXPECT_TRUE(from_guest(block("6 2 2", 776)));
}
TEST_F(Checks, TheLongestOfEachPasses) {
    EXPECT_TRUE(from_host("1 5 2147483647 " + std::string(242, 'N') + '\0'));     // "*** %s DISCONNECTED" with it has 260 bytes
    EXPECT_TRUE(from_host("2 3 " + std::string(238, 'L') + '\0'));                // with its folder
    EXPECT_TRUE(from_host("3 3 " + std::string(242, 'N') + '\0'));
    EXPECT_TRUE(from_host(block("7 2 1", kBlock)));
    EXPECT_EQ(block("7 2 1", kBlock).size(), size_t(kLongestText));
}
TEST_F(Checks, NamesThatOverflowAreRefused) {
    EXPECT_FALSE(from_host("1 2 5 " + std::string(243, 'N')));
    EXPECT_FALSE(from_host("2 0 " + std::string(239, 'L')));
    EXPECT_FALSE(from_host("3 0 " + std::string(243, 'N')));
}
TEST_F(Checks, NamesAreNoFormats) { // the program prints them with printf
    EXPECT_TRUE(from_host("3 0 100%"));
    for (const char* s : {"1 2 5 %s", "2 0 L%n", "3 0 100%s"}) EXPECT_FALSE(from_host(s)) << s;
    EXPECT_FALSE(acceptable_order(logic::OrderKind::Data, "S 2 %s\0"s));
}
TEST_F(Checks, OwnNumberIsAPlayer) {
    for (const char* s : {"1 0 5 A", "1 3 5 A", "1 6 5 A", "1 -1 5 A", "1 99999999999 5 A", "1 x 5 A", "1", "1 2", "1 2 5"}) EXPECT_FALSE(from_host(s)) << s;
}
TEST_F(Checks, KindOfGameIsInTheTable) {
    for (const char* s : {"2 4 L", "2 -1 L", "2 4294967296 L", "2"}) EXPECT_FALSE(from_host(s)) << s;
    EXPECT_FALSE(from_host(settings(4)));
    EXPECT_FALSE(from_host(settings(-1)));
}
TEST_F(Checks, LevelStaysInItsFolder) {
    for (const char* s : {"2 0 ..\\..\\x", "2 0 ../x", "2 0 C:x"}) EXPECT_FALSE(from_host(s)) << s;
}
TEST_F(Checks, PlaceIsInTheTable) {
    for (const char* s : {"3 4 A", "3 -1 A", "3 A"}) EXPECT_FALSE(from_host(s)) << s;
}
TEST_F(Checks, SettingsHaveTheirSizeAndTexts) {
    EXPECT_FALSE(from_host(settings(0, 5000)));                                   // copied onto the stack
    EXPECT_FALSE(from_host(settings(0).substr(0, 102)));                          // shorter than it says
    const std::string good = settings(0);
    kinds_[0].settings[0].label = 0x600000;                                       // an address of the sender's choice
    EXPECT_FALSE(from_host(good));
    kinds_[0].settings[0].label = 0x500000;
    EXPECT_TRUE(from_host(good));
    kinds_[0].settings[2].value = 51;                                             // more than the menu allows
    EXPECT_FALSE(from_host(settings(0)));
    kinds_[0].settings[2].value = 5;
    kinds_[0].settings[3].value = 1 << 30;                                        // no limit
    EXPECT_TRUE(from_host(settings(0)));
}
TEST_F(Checks, AHostDoesNotTakeOrdersFromGuests) {
    for (const char* s : {"1 2 5 A", "2 0 L", "3 0 A", "5 P", "9 1", "", "6 0 1", "6 8 1", "6 9 1", "7 9 1", "8"}) EXPECT_FALSE(from_guest(s)) << s;
    EXPECT_FALSE(from_guest(settings(0)));
    EXPECT_FALSE(from_guest(badge("7 1 1", head())));
}
TEST_F(Checks, BadgesBelongToAPlayer) {
    for (const std::string text : {"6 1 8", "6 1 /", "6 1 \xff"}) EXPECT_FALSE(from_guest(badge(text, head()))) << text;
    EXPECT_FALSE(from_guest(block("6 2 5", kBlock)));                             // nobody has announced it
    EXPECT_FALSE(from_guest(block("7 8 5", 1)));
    EXPECT_FALSE(from_guest("6 2"));
    own_ = 7;                                                                     // the host asks before there is a picture
    EXPECT_FALSE(from_host(block("6 8 7", 1)));
    EXPECT_FALSE(from_host(block("6 0 7", 1)));
}
TEST_F(Checks, BadgesHaveTheFormatOfTheGame) {
    EXPECT_FALSE(from_guest(badge("6 1 2", head(99, 98))));
    EXPECT_FALSE(from_guest(badge("6 1 2", head(98, 0x7fffffff))));
    EXPECT_FALSE(from_guest(badge("6 1 2", head(0, 98))));
    auto h = head();
    h.pitch = 4;                                                                  // rows that overlap
    EXPECT_FALSE(from_guest(badge("6 1 2", h)));
    h = head();
    h.bits = 32;
    EXPECT_FALSE(from_guest(badge("6 1 2", h)));
    EXPECT_FALSE(from_guest(badge("6 1 2", head()).substr(0, 60)));
}
TEST_F(Checks, BlocksAreCompleteAndEndWithThePicture) {
    EXPECT_FALSE(from_guest(block("6 2 2", kBlock - 1)));
    EXPECT_EQ(badges().next_block(2), kBlock);
    done_[2] = 18 * kBlock;
    EXPECT_EQ(badges().next_block(2), 776u);
    for (const uint32_t behind : {kSize, 19 * kBlock, 0xfffffc00u}) { done_[2] = behind; EXPECT_EQ(badges().next_block(2), 0u); }
    EXPECT_EQ(badges().next_block(-1), 0u);
    EXPECT_EQ(badges().next_block(8), 0u);
}

using logic::OrderKind;
std::string number(int32_t n) { return {reinterpret_cast<const char*>(&n), sizeof n}; }
TEST(Orders, WhatTheOriginalSendsPasses) {
    EXPECT_TRUE(acceptable_order(OrderKind::Goto, std::string(14, 1)));
    EXPECT_TRUE(acceptable_order(OrderKind::Surrender, number(5) + "\0\0"s));
    EXPECT_TRUE(acceptable_order(OrderKind::Data, "S 2 [BULCH] hello\0"s));
    EXPECT_TRUE(acceptable_order(OrderKind::Data, "P\0"s));
    EXPECT_TRUE(acceptable_order(OrderKind::Data, "S 2 " + std::string(size_t(kLongestOrder) - 5, 'x') + '\0'));
}
TEST(Orders, ASurrenderNamesAPlayer) {
    for (const int32_t n : {-1, 0, 3, 6, 0x10000000}) EXPECT_FALSE(acceptable_order(OrderKind::Surrender, number(n))) << n;
    EXPECT_FALSE(acceptable_order(OrderKind::Surrender, ""));
}
TEST(Orders, ChatEndsAndFits) {
    EXPECT_FALSE(acceptable_order(OrderKind::Data, "S 2 hello"));
    EXPECT_FALSE(acceptable_order(OrderKind::Data, "S 2 " + std::string(size_t(kLongestOrder) - 4, 'x') + '\0'));
    EXPECT_FALSE(acceptable_order(OrderKind::Data, "S\0"s));
    EXPECT_FALSE(acceptable_order(OrderKind::Data, ""));
}
} // namespace
