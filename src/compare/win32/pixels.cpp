#include "compare/win32/pixels.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace hgn::win32 {
namespace {
uint32_t raw_at(const Pixels& p, const uint8_t* row, int x) {
    switch (p.bpp) {
    case 1: return row[x >> 3] >> (7 - (x & 7)) & 1;
    case 4: return x & 1 ? row[x >> 1] & 15 : row[x >> 1] >> 4;
    case 8: return row[x];
    case 16: { uint16_t v; std::memcpy(&v, row + x * 2, 2); return v; }
    case 24: return uint32_t(row[x * 3] | row[x * 3 + 1] << 8 | row[x * 3 + 2] << 16);
    default: { uint32_t v; std::memcpy(&v, row + x * 4, 4); return v; }
    }
}
void put_raw(const Pixels& p, uint8_t* row, int x, uint32_t v) {
    switch (p.bpp) {
    case 1: { const uint8_t m = uint8_t(0x80 >> (x & 7)); row[x >> 3] = v ? row[x >> 3] | m : row[x >> 3] & uint8_t(~m); break; }
    case 4: row[x >> 1] = x & 1 ? uint8_t((row[x >> 1] & 0xf0) | (v & 15)) : uint8_t((row[x >> 1] & 15) | v << 4); break;
    case 8: row[x] = uint8_t(v); break;
    case 16: { const uint16_t w = uint16_t(v); std::memcpy(row + x * 2, &w, 2); break; }
    case 24: row[x * 3] = uint8_t(v); row[x * 3 + 1] = uint8_t(v >> 8); row[x * 3 + 2] = uint8_t(v >> 16); break;
    default: std::memcpy(row + x * 4, &v, 4);
    }
}
uint32_t to_rgb(const Pixels& p, uint32_t v) {
    if (p.bpp <= 8) return p.palette ? p.palette[v] & 0xffffff : 0;
    if (p.bpp > 16) return v & 0xffffff;
    const uint32_t r = p.rgb555 ? v >> 10 & 31 : v >> 11, b = v & 31;
    const uint32_t g = p.rgb555 ? (v >> 5 & 31) << 3 | (v >> 7 & 7) : (v >> 5 & 63) << 2 | (v >> 9 & 3);
    return (r << 3 | r >> 2) << 16 | g << 8 | (b << 3 | b >> 2);
}
uint32_t from_rgb(const Pixels& p, uint32_t c) {
    const uint32_t r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255;
    if (p.bpp > 16) return c & 0xffffff;
    if (p.bpp == 16) return p.rgb555 ? (r >> 3) << 10 | (g >> 3) << 5 | b >> 3 : (r >> 3) << 11 | (g >> 2) << 5 | b >> 3;
    if (!p.palette) return 0;
    uint32_t best = 0, distance = ~0u;
    for (uint32_t i = 0; i < 1u << p.bpp; ++i) {
        const int dr = int(p.palette[i] >> 16 & 255) - int(r), dg = int(p.palette[i] >> 8 & 255) - int(g), db = int(p.palette[i] & 255) - int(b);
        if (const uint32_t d = uint32_t(dr * dr + dg * dg + db * db); d < distance) { distance = d; best = i; }
    }
    return best;
}
bool in_key(const ColorKey& k, uint32_t v) { return v >= k.low && v <= k.high; }

template <class T> void copy_keyed(uint8_t* to, const uint8_t* from, int n, ColorKey key) {
    T* d = reinterpret_cast<T*>(to);
    const T* s = reinterpret_cast<const T*>(from);
    if (key.low == key.high) { // the common case, written so that the compiler vectorises it
        const T k = T(key.low);
        for (int i = 0; i < n; ++i) d[i] = s[i] == k ? d[i] : s[i];
    } else for (int i = 0; i < n; ++i) if (s[i] < key.low || s[i] > key.high) d[i] = s[i];
}
} // namespace

uint32_t read_rgb(const Pixels& p, int x, int y) { return to_rgb(p, raw_at(p, p.row(y), x)); }
void write_rgb(const Pixels& p, int x, int y, uint32_t c) { put_raw(p, p.row(y), x, from_rgb(p, c)); }

void blit(const Pixels& to, WinRect dst, const Pixels& from, WinRect src, const BlitOptions& o) {
    const int dw = dst.right - dst.left, dh = dst.bottom - dst.top, sw = src.right - src.left, sh = src.bottom - src.top;
    if (dw <= 0 || dh <= 0 || sw <= 0 || sh <= 0) return;
    const bool same = to.bpp == from.bpp && (to.bpp != 16 || to.rgb555 == from.rgb555) && to.bpp > 8;
    const uint32_t mask = from.bpp == 32 ? 0xffffff : ~0u; // the unused byte never takes part in a comparison
    if (dw == sw && dh == sh && same && !o.mirror_x && !o.mirror_y && !o.dest_key) {
        const int cut_x = std::max({0, -dst.left, -src.left}), cut_y = std::max({0, -dst.top, -src.top});
        const int x = dst.left + cut_x, y = dst.top + cut_y, u = src.left + cut_x, v = src.top + cut_y;
        const int n = std::min({dw - cut_x, to.w - x, from.w - u}), rows = std::min({dh - cut_y, to.h - y, from.h - v});
        if (n <= 0 || rows <= 0) return;
        const int bytes = to.bpp / 8;
        const bool upwards = from.bits == to.bits && v < y; // overlapping scroll inside one surface
        std::vector<uint8_t> kept(o.source_key && from.bits == to.bits && v == y && u < x ? size_t(n * bytes) : 0); // one row over itself, to the right
        for (int i = 0; i < rows; ++i) {
            const int r = upwards ? rows - 1 - i : i;
            uint8_t* d = to.row(y + r) + x * bytes;
            const uint8_t* s = from.row(v + r) + u * bytes;
            if (!kept.empty()) { std::memcpy(kept.data(), s, kept.size()); s = kept.data(); }
            if (!o.source_key) std::memmove(d, s, size_t(n * bytes));
            else if (bytes == 2) copy_keyed<uint16_t>(d, s, n, *o.source_key);
            else for (int k = 0; k < n; ++k) if (const uint32_t c = raw_at(from, s, k); !in_key(*o.source_key, c & mask)) put_raw(to, d, k, c);
        }
        return;
    }
    for (int j = std::max(0, -dst.top); j < dh && dst.top + j < to.h; ++j) {
        const int v = src.top + int((int64_t(o.mirror_y ? dh - 1 - j : j) * 2 + 1) * sh / (2 * int64_t(dh)));
        if (v < 0 || v >= from.h) continue;
        uint8_t* d = to.row(dst.top + j);
        const uint8_t* s = from.row(v);
        for (int i = std::max(0, -dst.left); i < dw && dst.left + i < to.w; ++i) {
            const int u = src.left + int((int64_t(o.mirror_x ? dw - 1 - i : i) * 2 + 1) * sw / (2 * int64_t(dw)));
            if (u < 0 || u >= from.w) continue;
            const uint32_t c = raw_at(from, s, u);
            if (o.source_key && in_key(*o.source_key, c & mask)) continue;
            if (o.dest_key && !in_key(*o.dest_key, raw_at(to, d, dst.left + i) & mask)) continue;
            put_raw(to, d, dst.left + i, same ? c : from_rgb(to, to_rgb(from, c)));
        }
    }
}

void fill(const Pixels& to, WinRect r, uint32_t raw) {
    const int x0 = std::max(r.left, 0), x1 = std::min(r.right, to.w);
    if (x1 <= x0) return;
    for (int y = std::max(r.top, 0); y < std::min(r.bottom, to.h); ++y) {
        uint8_t* row = to.row(y);
        if (to.bpp == 16) std::fill(reinterpret_cast<uint16_t*>(row) + x0, reinterpret_cast<uint16_t*>(row) + x1, uint16_t(raw));
        else if (to.bpp == 32) std::fill(reinterpret_cast<uint32_t*>(row) + x0, reinterpret_cast<uint32_t*>(row) + x1, raw);
        else for (int x = x0; x < x1; ++x) put_raw(to, row, x, raw);
    }
}
} // namespace hgn::win32
