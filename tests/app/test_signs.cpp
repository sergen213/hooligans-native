#include "app/signs.h"
#include <gtest/gtest.h>
#include <map>
#include <utility>
using namespace hgn::app::signs;

namespace {
using Layout = std::map<SDL_Scancode, std::pair<SDL_Keycode, SDL_Keycode>>; // without and with Shift
constexpr SDL_Scancode kMinus = SDL_SCANCODE_MINUS, kEquals = SDL_SCANCODE_EQUALS, kRight = SDL_SCANCODE_RIGHTBRACKET, kSlash = SDL_SCANCODE_SLASH, kSix = SDL_SCANCODE_6, kFour = SDL_SCANCODE_4,
    kZero = SDL_SCANCODE_0, kGrave = SDL_SCANCODE_GRAVE;
const Layout kAmerican{{kMinus, {'-', '_'}}, {kEquals, {'=', '+'}}, {kRight, {']', '}'}}, {kSlash, {'/', '?'}}};
const Layout kGerman{{kMinus, {0xdf, '?'}}, {kEquals, {0xb4, '`'}}, {kRight, {'+', '*'}}, {kSlash, {'-', '_'}}, {kZero, {'0', '='}}};
const Layout kTurkishQ{{kMinus, {'*', '?'}}, {kEquals, {'-', '_'}}, {kRight, {0xfc, 0xdc}}, {kSlash, {'.', ':'}}, {kFour, {'4', '+'}}, {kZero, {'0', '='}}};
const Layout kTurkishF{{kGrave, {'+', '*'}}, {kMinus, {'/', '?'}}, {kEquals, {'-', '_'}}, {kRight, {'w', 'W'}}, {kSlash, {',', ';'}}, {kZero, {'0', '='}}};
const Layout kFrench{{kMinus, {')', 0xb0}}, {kEquals, {'=', '+'}}, {kRight, {'$', 0xa3}}, {kSlash, {'!', 0xa7}}, {kSix, {'-', '6'}}};
const Layout kDanish{{kMinus, {'+', '?'}}, {kEquals, {0xb4, '`'}}, {kSlash, {'-', '_'}}};
const Layout kSwiss{{kMinus, {'\'', '?'}}, {kEquals, {'^', '`'}}, {kSlash, {'-', '_'}}, {SDL_SCANCODE_1, {'1', '+'}}};
const Layout kJapanese{{kMinus, {'-', '='}}, {kEquals, {'^', '~'}}, {SDL_SCANCODE_SEMICOLON, {';', '+'}}};

std::map<SDL_Scancode, char> signs_of(const Layout& layout) {
    std::map<SDL_Scancode, char> all;
    for (const Place& p : kPlaces)
        if (const char sign = sign_of(p.key, [&](SDL_Scancode s, bool shifted) {
                const auto k = layout.find(s);
                return k == layout.end() ? SDL_Keycode{0} : shifted ? k->second.second : k->second.first;
            })) all[p.key] = sign;
    return all;
}
using Signs = std::map<SDL_Scancode, char>;
} // namespace

TEST(Signs, WhereTheyArePrinted) {
    EXPECT_EQ(signs_of(kAmerican), (Signs{{kMinus, '-'}, {kEquals, '+'}}));
    EXPECT_EQ(signs_of(kGerman), (Signs{{kRight, '+'}, {kSlash, '-'}})); // and no longer beside Backspace
    EXPECT_EQ(signs_of(kDanish), (Signs{{kMinus, '+'}, {kSlash, '-'}}));
}
TEST(Signs, BesideTheOtherOneWhenOnlyAKeyOfTheGameHasIt) {
    EXPECT_EQ(signs_of(kTurkishQ), (Signs{{kMinus, '+'}, {kEquals, '-'}})); // + is on the 4
    EXPECT_EQ(signs_of(kTurkishF), (Signs{{kMinus, '+'}, {kEquals, '-'}})); // + is on the key that selects everybody
    EXPECT_EQ(signs_of(kFrench), (Signs{{kMinus, '-'}, {kEquals, '+'}}));   // - is on the 6
    EXPECT_EQ(signs_of(kSwiss), (Signs{{kEquals, '+'}, {kSlash, '-'}}));    // + is on the 1
}
TEST(Signs, TheOneWithoutShiftWhenAKeyHasBoth) { EXPECT_EQ(signs_of(kJapanese), (Signs{{kMinus, '-'}, {SDL_SCANCODE_SEMICOLON, '+'}})); }
