#pragma once
// Which keys of the main block mean + and -, by what the layout of the player prints on them.
#include <SDL3/SDL_keycode.h>
#include <SDL3/SDL_scancode.h>
#include <algorithm>
#include <cstdint>
#include <iterator>

namespace hgn::app::signs {
struct Place { SDL_Scancode key; uint32_t scan; }; // scan: the number that Windows sends
// The keys with signs. Letters, digits and the key left of 1 have a use of their own in the game, whatever else is printed on them.
inline constexpr Place kPlaces[] = {{SDL_SCANCODE_MINUS, 0x0c}, {SDL_SCANCODE_EQUALS, 0x0d}, {SDL_SCANCODE_LEFTBRACKET, 0x1a}, {SDL_SCANCODE_RIGHTBRACKET, 0x1b}, {SDL_SCANCODE_BACKSLASH, 0x2b},
    {SDL_SCANCODE_NONUSHASH, 0x2b}, {SDL_SCANCODE_SEMICOLON, 0x27}, {SDL_SCANCODE_APOSTROPHE, 0x28}, {SDL_SCANCODE_COMMA, 0x33}, {SDL_SCANCODE_PERIOD, 0x34}, {SDL_SCANCODE_SLASH, 0x35},
    {SDL_SCANCODE_NONUSBACKSLASH, 0x56}};
constexpr const Place* find(SDL_Scancode key) {
    const auto* const p = std::ranges::find(kPlaces, key, &Place::key);
    return p == std::end(kPlaces) ? nullptr : p;
}

// '+', also for =, or '-', or 0. key_at(SDL_Scancode, bool shifted) is the layout. The sign without Shift comes first.
template <class KeyAt> constexpr char printed_on(SDL_Scancode key, KeyAt key_at) {
    for (const bool shifted : {false, true}) {
        const SDL_Keycode k = key_at(key, shifted);
        if (k == SDLK_PLUS || k == SDLK_EQUALS) return '+';
        if (k == SDLK_MINUS) return '-';
    }
    return 0;
}
// What a key of kPlaces means. Some layouts have a sign only on keys that the game needs, such as + on the 4 in Turkey and - on the 6 in
// France. Then one of the two keys beside Backspace takes it: that where it is in America, or the other one when this one has the other sign.
template <class KeyAt> constexpr char sign_of(SDL_Scancode key, KeyAt key_at) {
    if (const char own = printed_on(key, key_at)) return own;
    if (key != SDL_SCANCODE_MINUS && key != SDL_SCANCODE_EQUALS) return 0;
    const auto is_missing = [&](char sign) { return std::ranges::none_of(kPlaces, [&](const Place& p) { return printed_on(p.key, key_at) == sign; }); };
    const bool is_equals = key == SDL_SCANCODE_EQUALS;
    const char usual = is_equals ? '+' : '-', other = is_equals ? '-' : '+';
    if (is_missing(usual)) return usual;
    return is_missing(other) && printed_on(is_equals ? SDL_SCANCODE_MINUS : SDL_SCANCODE_EQUALS, key_at) ? other : 0;
}
} // namespace hgn::app::signs
