#include "platform/text.h"
#include <algorithm>
#include <cstring>
#include <iterator>

namespace hgn::platform {
namespace {
constexpr uint16_t kHigh[32] = {0x20ac, 0x81, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160, 0x2039, 0x0152, 0x8d, 0x017d, 0x8f,
                                0x90, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0x9d, 0x017e, 0x0178};
uint32_t wide(uint8_t c) { return c >= 0x80 && c < 0xa0 ? kHigh[c - 0x80] : c; }
int narrow(uint32_t w) {
    if (w < 0x80 || (w >= 0xa0 && w < 0x100)) return int(w);
    const auto at = std::ranges::find(kHigh, w);
    return at == std::end(kHigh) ? -1 : int(0x80 + (at - kHigh));
}
} // namespace

std::string to_utf8(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (const char ch : s) {
        const uint32_t c = wide(uint8_t(ch));
        if (c < 0x80) out += char(c);
        else if (c < 0x800) { out += char(0xc0 | c >> 6); out += char(0x80 | (c & 63)); }
        else { out += char(0xe0 | c >> 12); out += char(0x80 | (c >> 6 & 63)); out += char(0x80 | (c & 63)); }
    }
    return out;
}

std::string to_cp1252(std::string_view s) {
    std::string out;
    for (size_t i = 0; i < s.size();) {
        const uint8_t b = uint8_t(s[i]);
        const int n = b < 0x80 ? 1 : b >= 0xf0 ? 4 : b >= 0xe0 ? 3 : b >= 0xc0 ? 2 : 1;
        uint32_t c = n == 1 ? b : b & (0xff >> (n + 1));
        for (int k = 1; k < n && i + size_t(k) < s.size(); ++k) c = c << 6 | (uint8_t(s[i + size_t(k)]) & 63);
        i += size_t(n);
        // Turkish letters without a 1252 code keep their base letter so names stay readable.
        switch (c) { case 0x11f: c = 'g'; break; case 0x11e: c = 'G'; break; case 0x131: c = 'i'; break; case 0x130: c = 'I'; break; case 0x15f: c = 's'; break; case 0x15e: c = 'S'; break; }
        if (const int v = narrow(c); v >= 0) out += char(v);
    }
    return out;
}
int compare(const char* a, const char* b) {
    if (!a) return b ? 1 : 0;
    if (!b) return -1;
    for (;; ++a, ++b) {
        if (const int d = lower(*a) - lower(*b)) return d;
        if (!*a) return 0;
    }
}
char* put(char* to, std::string_view text) {
    std::memmove(to, text.data(), text.size());
    to[text.size()] = 0;
    return to;
}
} // namespace hgn::platform
