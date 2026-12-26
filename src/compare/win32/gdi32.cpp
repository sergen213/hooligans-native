// The part of GDI the engine needs to load and convert pictures: DIB sections, memory device contexts and blits between
// them and DirectDraw surfaces. Nothing is ever drawn on a window through GDI, and printing is refused.
#include "compare/win32/internal.h"
#include "compare/win32/pixels.h"
#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

namespace hgn::win32 {
namespace {
struct Bitmap { addr bits = 0; int w = 0, h = 0, bpp = 0, stride = 0; bool bottom_up = false, rgb555 = false, dib = false; std::array<uint32_t, 256> palette{}; };
struct Palette { std::vector<uint32_t> entries; };         // PALETTEENTRY: 0xffBBGGRR
struct Dc { std::shared_ptr<Bitmap> bitmap; uint32_t bitmap_handle = 0; std::optional<Pixels> surface; };

std::recursive_mutex g_mutex;
std::map<uint32_t, std::shared_ptr<Bitmap>> g_bitmaps;
std::map<uint32_t, Palette> g_palettes;
std::map<uint32_t, Dc> g_dcs;
uint32_t g_next = 0x05000000;
constexpr uint32_t kScreenDc = 0x31001, kStockBitmap = 0x1900011;
uint32_t new_handle() { return g_next += 0x10; }
int dib_stride(int w, int bpp) { return (w * bpp + 31) / 32 * 4; }

Pixels view(const Bitmap& b) {
    uint8_t* bits = ptr<uint8_t>(b.bits);
    return {b.bottom_up ? bits + ptrdiff_t(b.h - 1) * b.stride : bits, b.w, b.h, b.bpp, b.bottom_up ? -b.stride : b.stride, b.rgb555, b.palette.data()};
}
struct InfoHeader { uint32_t size; int32_t w, h; uint16_t planes, bpp; uint32_t compression, image_bytes; int32_t xppm, yppm; uint32_t used, important; };
static_assert(sizeof(InfoHeader) == 40);

std::shared_ptr<Bitmap> make_bitmap(int w, int h, int bpp) {
    if (w <= 0 || h == 0 || w > 32768 || std::abs(h) > 32768) return nullptr;
    auto b = std::shared_ptr<Bitmap>(new Bitmap, [](Bitmap* p) { guest::free(p->bits); delete p; });
    b->w = w; b->h = std::abs(h); b->bottom_up = h > 0; b->bpp = bpp; b->stride = dib_stride(w, bpp);
    b->bits = alloc(size_t(b->stride) * size_t(b->h));
    return b->bits ? b : nullptr;
}
// Bitmap with the format and colours of a BITMAPINFO.
std::shared_ptr<Bitmap> from_header(const uint8_t* info, size_t room) {
    InfoHeader h;
    if (room < sizeof h) return nullptr;
    std::memcpy(&h, info, sizeof h);
    if (h.size < sizeof h || (h.compression != 0 && h.compression != 3)) return nullptr;
    if (h.bpp != 1 && h.bpp != 4 && h.bpp != 8 && h.bpp != 16 && h.bpp != 24 && h.bpp != 32) return nullptr;
    auto b = make_bitmap(h.w, h.h, h.bpp);
    if (!b) return nullptr;
    b->dib = true;
    b->rgb555 = h.bpp == 16;
    const uint8_t* colors = info + h.size;
    if (h.compression == 3 && size_t(h.size) + 12 <= room) { uint32_t green; std::memcpy(&green, colors + 4, 4); b->rgb555 = h.bpp == 16 && green == 0x3e0; }
    if (h.bpp <= 8) {
        const uint32_t n = std::min(h.used ? h.used : 1u << h.bpp, 256u);
        if (h.size + size_t(n) * 4 <= room) std::memcpy(b->palette.data(), colors, size_t(n) * 4); // RGBQUAD is 0x00RRGGBB
    }
    return b;
}
size_t bits_offset(const InfoHeader& h) { return h.size + (h.bpp <= 8 ? size_t(h.used ? h.used : 1u << h.bpp) * 4 : h.compression == 3 && h.size == 40 ? 12 : size_t(h.used) * 4); }
uint32_t keep(std::shared_ptr<Bitmap> b) { if (!b) return 0; const uint32_t h = new_handle(); g_bitmaps[h] = std::move(b); return h; }

// ---- device contexts ------------------------------------------------------------------------------------
uint32_t GetDeviceCaps(uint32_t, uint32_t i) {
    switch (i) { case 8: return uint32_t(g_options.screen_width); case 10: return uint32_t(g_options.screen_height); case 12: return 16; case 14: return 1; case 88: case 90: return 96; default: return 0; }
}
uint32_t CreateCompatibleDC(uint32_t) { std::lock_guard l(g_mutex); const uint32_t h = new_handle(); g_dcs[h]; return h; }
uint32_t CreateDCA(const char* driver, const char*, const char*, uint32_t) { return driver && strcasecmp(driver, "DISPLAY") == 0 ? CreateCompatibleDC(0) : 0; }
uint32_t DeleteDC(uint32_t dc) { std::lock_guard l(g_mutex); return uint32_t(g_dcs.erase(dc)); }
uint32_t GetStockObject(uint32_t i) { return 0x1900010 + i; }
uint32_t SelectObject(uint32_t dc, uint32_t object) {
    std::lock_guard l(g_mutex);
    const auto d = g_dcs.find(dc);
    if (d == g_dcs.end()) return 0;
    if (const auto b = g_bitmaps.find(object); b != g_bitmaps.end()) {
        const uint32_t old = d->second.bitmap_handle ? d->second.bitmap_handle : kStockBitmap;
        d->second.bitmap = b->second; d->second.bitmap_handle = object;
        return old;
    }
    if (object == kStockBitmap) { const uint32_t old = d->second.bitmap_handle; d->second.bitmap.reset(); d->second.bitmap_handle = 0; return old ? old : kStockBitmap; }
    return object;
}
uint32_t DeleteObject(uint32_t object) { std::lock_guard l(g_mutex); g_palettes.erase(object); g_bitmaps.erase(object); return 1; }

// ---- bitmaps ----------------------------------------------------------------------------------------------
uint32_t CreateCompatibleBitmap(uint32_t, int32_t w, int32_t h) { std::lock_guard l(g_mutex); return keep(make_bitmap(w, -h, 16)); }
uint32_t CreateDIBSection(uint32_t, const uint8_t* info, uint32_t usage, addr* bits, uint32_t, uint32_t) {
    std::lock_guard l(g_mutex);
    auto b = from_header(info, 40 + 1024);
    if (!b || usage) { if (bits) *bits = 0; return 0; }
    if (bits) *bits = b->bits;
    return keep(std::move(b));
}
uint32_t CreateDIBitmap(uint32_t, const uint8_t* header, uint32_t init, const uint8_t* bits, const uint8_t* info, uint32_t) {
    std::lock_guard l(g_mutex);
    InfoHeader h;
    std::memcpy(&h, header, sizeof h);
    auto b = make_bitmap(h.w, -std::abs(h.h), 16);
    if (!b) return 0;
    if (init & 4 && bits && info) if (const auto from = from_header(info, 40 + 1024)) {
        std::memcpy(ptr(from->bits), bits, size_t(from->stride) * size_t(from->h));
        blit(view(*b), {0, 0, b->w, b->h}, view(*from), {0, 0, from->w, from->h});
    }
    return keep(std::move(b));
}
uint32_t GetObjectA(uint32_t object, uint32_t size, uint32_t* out) {
    std::lock_guard l(g_mutex);
    const auto it = g_bitmaps.find(object);
    if (it == g_bitmaps.end()) return 0;
    const Bitmap& b = *it->second;
    const uint32_t v[21] = {0, uint32_t(b.w), uint32_t(b.h), uint32_t(b.stride), 1u | uint32_t(b.bpp) << 16, b.dib ? b.bits : 0,
                            40, uint32_t(b.w), uint32_t(b.h), 1u | uint32_t(b.bpp) << 16, 0, uint32_t(b.stride * b.h)};
    const uint32_t have = b.dib && size >= 84 ? 84 : 24;
    if (!out) return have;
    std::memcpy(out, v, std::min(size, have));
    return std::min(size, have);
}
uint32_t GetDIBColorTable(uint32_t dc, uint32_t first, uint32_t n, uint32_t* out) {
    std::lock_guard l(g_mutex);
    const auto d = g_dcs.find(dc);
    if (d == g_dcs.end() || !d->second.bitmap || d->second.bitmap->bpp > 8) return 0;
    const uint32_t have = 1u << d->second.bitmap->bpp;
    if (first >= have) return 0;
    n = std::min(n, have - first);
    std::memcpy(out, d->second.bitmap->palette.data() + first, size_t(n) * 4);
    return n;
}
uint32_t GetDIBits(uint32_t, uint32_t bitmap, uint32_t start, uint32_t lines, uint8_t* bits, uint8_t* info, uint32_t) {
    std::lock_guard l(g_mutex);
    const auto it = g_bitmaps.find(bitmap);
    if (it == g_bitmaps.end()) return 0;
    const Bitmap& b = *it->second;
    InfoHeader h;
    std::memcpy(&h, info, sizeof h);
    if (!h.bpp) { h.w = b.w; h.h = b.h; h.planes = 1; h.bpp = uint16_t(b.bpp); h.compression = 0; h.image_bytes = uint32_t(b.stride * b.h); std::memcpy(info, &h, sizeof h); return 1; }
    const int stride = dib_stride(h.w, h.bpp), rows = std::abs(h.h);
    h.image_bytes = uint32_t(stride * rows);
    std::memcpy(info, &h, sizeof h);
    if (!bits) return uint32_t(rows);
    if (h.bpp <= 8) return 0;
    const Pixels to{h.h > 0 ? bits + ptrdiff_t(rows - 1) * stride : bits, h.w, rows, h.bpp, h.h > 0 ? -stride : stride, true, nullptr};
    blit(to, {0, 0, h.w, rows}, view(b), {0, 0, b.w, b.h});
    return std::min(lines, uint32_t(rows) - std::min(start, uint32_t(rows)));
}
uint32_t StretchBlt(uint32_t to, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t from, int32_t u, int32_t v, int32_t sw, int32_t sh, uint32_t rop) {
    std::lock_guard l(g_mutex);
    const auto d = dc_pixels(to), s = dc_pixels(from);
    if (!d) return to == kScreenDc;
    if (rop == 0x42 || rop == 0xff0062) { for (int j = std::max(y, 0); j < std::min(y + h, d->h); ++j) for (int i = std::max(x, 0); i < std::min(x + w, d->w); ++i) write_rgb(*d, i, j, rop == 0x42 ? 0 : 0xffffff); return 1; }
    if (!s) return 0;
    if (rop != 0xcc0020) log::warn(Cat::Compat, "StretchBlt with operation {:#x} drawn as a copy", rop);
    BlitOptions o;
    o.mirror_x = (w < 0) != (sw < 0); o.mirror_y = (h < 0) != (sh < 0);
    const auto span = [](int32_t at, int32_t n) { return n < 0 ? std::pair(at + n, at) : std::pair(at, at + n); };
    const auto [dx0, dx1] = span(x, w); const auto [dy0, dy1] = span(y, h); const auto [sx0, sx1] = span(u, sw); const auto [sy0, sy1] = span(v, sh);
    blit(*d, {dx0, dy0, dx1, dy1}, *s, {sx0, sy0, sx1, sy1}, o);
    return 1;
}
uint32_t BitBlt(uint32_t to, int32_t x, int32_t y, int32_t w, int32_t h, uint32_t from, int32_t u, int32_t v, uint32_t rop) { return StretchBlt(to, x, y, w, h, from, u, v, w, h, rop); }

// ---- palettes: kept so the engine's bookkeeping works; every display mode is true colour ---------------------
uint32_t CreatePalette(const uint8_t* log) {
    std::lock_guard l(g_mutex);
    uint16_t n;
    std::memcpy(&n, log + 2, 2);
    Palette p;
    p.entries.resize(n);
    std::memcpy(p.entries.data(), log + 4, size_t(n) * 4);
    const uint32_t h = new_handle();
    g_palettes[h] = std::move(p);
    return h;
}
uint32_t SelectPalette(uint32_t, uint32_t p, uint32_t) { return p; }
uint32_t RealizePalette(uint32_t) { return 0; }

// ---- printing ---------------------------------------------------------------------------------------------------
int32_t StartDocA(uint32_t, uint32_t) { return -1; }
int32_t StartPage(uint32_t) { return -1; }
int32_t EndPage(uint32_t) { return -1; }
int32_t EndDoc(uint32_t) { return -1; }
int32_t SetAbortProc(uint32_t, uint32_t) { return -1; }

// ---- user32: pictures from files ------------------------------------------------------------------------------------
uint32_t LoadImageA(uint32_t module, const char* name, uint32_t type, int32_t w, int32_t h, uint32_t flags) {
    if (type != 0) return to_guest(name) < 0x10000 ? to_guest(name) : 0x7f00; // icons and cursors: any handle
    std::vector<uint8_t> file;
    size_t at = 0;
    if (flags & 0x10) {
        const auto path = host_path(name, false);
        std::ifstream in(path, std::ios::binary);
        if (path.empty() || !in) { set_last_error(2); return 0; }
        file.assign(std::istreambuf_iterator<char>(in), {});
        if (file.size() < 54 || file[0] != 'B' || file[1] != 'M') { set_last_error(11); return 0; }
        at = 14;
    } else {
        const auto r = find_resource(module, name, reinterpret_cast<const char*>(uintptr_t(2)));
        if (r.empty()) { set_last_error(1814); return 0; }
        file.assign(r.begin(), r.end());
    }
    if (file.size() < at + 40) return 0;
    InfoHeader head;
    std::memcpy(&head, &file[at], sizeof head);
    std::lock_guard l(g_mutex);
    auto b = from_header(&file[at], file.size() - at);
    if (!b) return 0;
    uint32_t offset = uint32_t(at + bits_offset(head));
    if (at) std::memcpy(&offset, &file[10], 4);
    if (offset < file.size()) std::memcpy(ptr(b->bits), &file[offset], std::min(size_t(b->stride) * size_t(b->h), file.size() - offset));
    if ((w > 0 && w != b->w) || (h > 0 && h != b->h)) {
        auto scaled = make_bitmap(w > 0 ? w : b->w, h > 0 ? h : b->h, b->bpp);
        if (!scaled) return 0;
        scaled->dib = true; scaled->rgb555 = b->rgb555; scaled->palette = b->palette;
        blit(view(*scaled), {0, 0, scaled->w, scaled->h}, view(*b), {0, 0, b->w, b->h});
        b = std::move(scaled);
    }
    return keep(std::move(b));
}
} // namespace

std::optional<Pixels> dc_pixels(uint32_t dc) {
    std::lock_guard l(g_mutex);
    const auto it = g_dcs.find(dc);
    if (it == g_dcs.end()) return std::nullopt;
    if (it->second.surface) return it->second.surface;
    if (it->second.bitmap) return view(*it->second.bitmap);
    return std::nullopt;
}
uint32_t open_surface_dc(const Pixels& p) { std::lock_guard l(g_mutex); const uint32_t h = new_handle(); g_dcs[h].surface = p; return h; }
void close_surface_dc(uint32_t dc) { DeleteDC(dc); }

void register_gdi32() {
    constexpr const char* g = "gdi32";
    HGN_EXPORT(g, GetDeviceCaps); HGN_EXPORT(g, CreateCompatibleDC); HGN_EXPORT(g, CreateDCA); HGN_EXPORT(g, DeleteDC); HGN_EXPORT(g, GetStockObject); HGN_EXPORT(g, SelectObject);
    HGN_EXPORT(g, DeleteObject); HGN_EXPORT(g, CreateCompatibleBitmap); HGN_EXPORT(g, CreateDIBSection); HGN_EXPORT(g, CreateDIBitmap); HGN_EXPORT(g, GetObjectA); HGN_EXPORT(g, GetDIBColorTable);
    HGN_EXPORT(g, GetDIBits); HGN_EXPORT(g, StretchBlt); HGN_EXPORT(g, BitBlt); HGN_EXPORT(g, CreatePalette); HGN_EXPORT(g, SelectPalette); HGN_EXPORT(g, RealizePalette);
    HGN_EXPORT(g, StartDocA); HGN_EXPORT(g, StartPage); HGN_EXPORT(g, EndPage); HGN_EXPORT(g, EndDoc); HGN_EXPORT(g, SetAbortProc);
    HGN_EXPORT("user32", LoadImageA);
}
} // namespace hgn::win32
