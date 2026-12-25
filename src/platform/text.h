#pragma once
// Texts of the game are in code page 1252, everything else in this program is UTF-8.
#include <algorithm>
#include <cstdint>
#include <string>
#include <string_view>

namespace hgn::platform {
std::string to_utf8(std::string_view cp1252);
std::string to_cp1252(std::string_view utf8);     // letters without a code keep their base letter or are dropped

constexpr char lower(char c) { return c >= 'A' && c <= 'Z' ? char(c + 32) : c; }
constexpr char upper(char c) { return c >= 'a' && c <= 'z' ? char(c - 32) : c; }
int compare(const char* a, const char* b);        // without regard to case; a missing text comes last
inline bool same_text(std::string_view a, std::string_view b) { return std::ranges::equal(a, b, {}, lower, lower); } // without regard to case
inline bool same(const char* a, const char* b) { return compare(a, b) == 0; }
char* put(char* to, std::string_view text);       // copies it with a zero at the end
} // namespace hgn::platform
