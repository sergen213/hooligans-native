// DirectDraw 4 as XIIIGame.dll uses it (docs/directdraw-analysis.md): one flip chain, off-screen surfaces, colour keys.
// All surfaces are plain memory with a fixed address and a pitch that equals the width, so locking costs nothing.
// The version probe at start-up also asks for older and newer interfaces; they share these method tables, because the
// methods the probe calls have the same position and arguments in all of them.
#include "compare/win32/internal.h"
#include "compare/win32/pixels.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <deque>

namespace hgn::win32 {
namespace {
constexpr uint32_t DD_OK = 0, DDERR_UNSUPPORTED = 0x80004001, DDERR_INVALIDPARAMS = 0x80070057, DDERR_INVALIDRECT = 0x88760096,
                   DDERR_NOTFOUND = 0x887600ff, DDERR_NOCOLORKEY = 0x887600d7, DDERR_OUTOFMEMORY = 0x8007000e, DDERR_DCALREADYCREATED = 0x8876026c, DDERR_NODC = 0x8876026b;

struct Surface {
    addr pixels = 0;
    int w = 0, h = 0, bpp = 16;
    uint32_t caps = 0;
    bool primary = false;
    addr back = 0;
    uint32_t dc = 0;
    std::optional<ColorKey> source_key, dest_key;
    size_t bytes() const { return size_t(w) * size_t(h) * size_t(bpp / 8) + 64; }
    int pitch() const { return w * bpp / 8; }
    Pixels view() const { return {ptr<uint8_t>(pixels), w, h, bpp, pitch(), false, nullptr}; }
};
// DDSURFACEDESC2, 124 bytes; the older DDSURFACEDESC is its first 104 bytes plus the caps at the same place.
struct Desc {
    uint32_t size, flags, height, width, pitch, back_buffers, mips, alpha, reserved;
    addr surface;
    uint32_t dest_overlay[2], dest_blt[2], src_overlay[2], src_blt[2];
    uint32_t pf[8];
    uint32_t caps, caps2, caps3, caps4, stage;
};
static_assert(sizeof(Desc) == 0x7c && offsetof(Desc, surface) == 0x24 && offsetof(Desc, pf) == 0x48 && offsetof(Desc, caps) == 0x68);
enum : size_t { kFxFlags = 1, kFxFill = 20, kFxDestKey = 21, kFxSourceKey = 23 }; // words of a DDBLTFX

addr g_dd_vtable = 0, g_surface_vtable = 0, g_clipper_vtable = 0;
std::atomic<int> g_width{0}, g_height{0}, g_bpp{16};

uint32_t add_ref(ComObject* o) { return ++o->refs; }
Surface& surface(ComObject* o) { return *reinterpret_cast<Surface*>(o->host); }

void pixel_format(uint32_t* pf, int bpp) {
    const uint32_t v16[8] = {32, 0x40 /* RGB */, 0, 16, 0xf800, 0x07e0, 0x001f, 0}, v32[8] = {32, 0x40, 0, 32, 0xff0000, 0xff00, 0xff, 0};
    std::memcpy(pf, bpp == 16 ? v16 : v32, sizeof v16);
}
void present(const Surface& s) { g_host->present({ptr<uint8_t>(s.pixels), s.w, s.h, s.pitch(), s.bpp}); }

addr new_surface(int w, int h, uint32_t caps, bool primary) {
    auto* s = new Surface;
    s->w = w; s->h = h; s->bpp = g_bpp; s->caps = caps; s->primary = primary;
    s->pixels = primary || s->bytes() > 1 << 20 ? alloc_pages(s->bytes()) : alloc(s->bytes());
    if (!s->pixels) { delete s; return 0; }
    return make_com_object(g_surface_vtable, s);
}
uint32_t surface_release(ComObject* o) {
    if (--o->refs) return o->refs;
    Surface* s = &surface(o);
    if (s->back) surface_release(ptr<ComObject>(s->back));
    if (s->dc) close_surface_dc(s->dc);
    if (s->primary || s->bytes() > 1 << 20) free_pages(s->pixels, s->bytes());
    else guest::free(s->pixels);
    delete s;
    guest::free(to_guest(o));
    return 0;
}
uint32_t surface_query(ComObject* self, const uint32_t*, addr* out) { *out = to_guest(self); add_ref(self); return DD_OK; } // every version is this object

void fill_desc(const Surface& s, Desc* d) {
    const uint32_t size = d->size;
    std::memset(d, 0, std::clamp(size, 0x6cu, uint32_t(sizeof(Desc))));
    d->size = size;
    d->flags = 0x1 | 0x2 | 0x4 | 0x8 | 0x1000; // caps, height, width, pitch, pixel format
    d->height = uint32_t(s.h); d->width = uint32_t(s.w); d->pitch = uint32_t(s.pitch());
    d->surface = s.pixels;
    if (s.source_key) { d->flags |= 0x10000; d->src_blt[0] = s.source_key->low; d->src_blt[1] = s.source_key->high; }
    pixel_format(d->pf, s.bpp);
    d->caps = s.caps;
}

uint32_t s_Blt(ComObject* self, const WinRect* dst, ComObject* src, const WinRect* from, uint32_t flags, const uint32_t* fx) {
    Surface& d = surface(self);
    const WinRect to = dst ? *dst : WinRect{0, 0, d.w, d.h};
    if (to.right <= to.left || to.bottom <= to.top) return DDERR_INVALIDRECT;
    if (flags & 0x400) { // DDBLT_COLORFILL
        if (!fx) return DDERR_INVALIDPARAMS;
        fill(d.view(), to, fx[kFxFill]);
    } else if (src) {
        const Surface& s = surface(src);
        const WinRect area = from ? *from : WinRect{0, 0, s.w, s.h};
        if (area.right <= area.left || area.bottom <= area.top) return DDERR_INVALIDRECT;
        BlitOptions o;
        if (flags & 0x8000) { if (!s.source_key) return DDERR_NOCOLORKEY; o.source_key = s.source_key; }
        if (flags & 0x10000 && fx) o.source_key = ColorKey{fx[kFxSourceKey], fx[kFxSourceKey + 1]}; // KEYSRCOVERRIDE
        if (flags & 0x2000) o.dest_key = d.dest_key;
        if (flags & 0x800 && fx) { o.mirror_x = fx[kFxFlags] & 2; o.mirror_y = fx[kFxFlags] & 4; }
        blit(d.view(), to, s.view(), area, o);
    } else return DDERR_INVALIDPARAMS;
    if (d.primary) present(d);
    return DD_OK;
}
uint32_t s_BltFast(ComObject* self, uint32_t x, uint32_t y, ComObject* src, const WinRect* from, uint32_t flags) {
    if (!src) return DDERR_INVALIDPARAMS;
    Surface& d = surface(self);
    const Surface& s = surface(src);
    const WinRect area = from ? *from : WinRect{0, 0, s.w, s.h};
    BlitOptions o;
    if (flags & 1) o.source_key = s.source_key;
    if (flags & 2) o.dest_key = d.dest_key;
    blit(d.view(), {int32_t(x), int32_t(y), int32_t(x) + area.right - area.left, int32_t(y) + area.bottom - area.top}, s.view(), area, o);
    if (d.primary) present(d);
    return DD_OK;
}
uint32_t s_Flip(ComObject* self, ComObject*, uint32_t) {
    Surface& front = surface(self);
    if (!front.back) return DDERR_INVALIDPARAMS;
    std::swap(front.pixels, surface(ptr<ComObject>(front.back)).pixels); // like the hardware: the back buffer now holds the older picture
    present(front);
    return DD_OK;
}
uint32_t s_GetAttachedSurface(ComObject* self, const uint32_t*, addr* out) {
    const addr b = surface(self).back;
    *out = b;
    if (!b) return DDERR_NOTFOUND;
    add_ref(ptr<ComObject>(b));
    return DD_OK;
}
uint32_t s_GetCaps(ComObject* self, uint32_t* caps) { caps[0] = surface(self).caps; caps[1] = caps[2] = caps[3] = 0; return DD_OK; }
uint32_t s_GetColorKey(ComObject* self, uint32_t flags, ColorKey* key) {
    const Surface& s = surface(self);
    const auto& k = flags & 8 ? s.source_key : s.dest_key;
    if (!k) return DDERR_NOCOLORKEY;
    *key = *k;
    return DD_OK;
}
uint32_t s_SetColorKey(ComObject* self, uint32_t flags, const ColorKey* key) {
    Surface& s = surface(self);
    auto& k = flags & 8 ? s.source_key : s.dest_key; // DDCKEY_SRCBLT, else DDCKEY_DESTBLT
    if (!key) k.reset();
    else k = flags & 1 ? ColorKey{std::min(key->low, key->high), std::max(key->low, key->high)} : ColorKey{key->low, key->low};
    return DD_OK;
}
uint32_t s_GetDC(ComObject* self, uint32_t* dc) {
    Surface& s = surface(self);
    if (s.dc) return DDERR_DCALREADYCREATED;
    *dc = s.dc = open_surface_dc(s.view());
    return DD_OK;
}
uint32_t s_ReleaseDC(ComObject* self, uint32_t dc) {
    Surface& s = surface(self);
    if (!s.dc || dc != s.dc) return DDERR_NODC;
    close_surface_dc(s.dc);
    s.dc = 0;
    if (s.primary) present(s);
    return DD_OK;
}
uint32_t s_GetPixelFormat(ComObject* self, uint32_t* pf) { pixel_format(pf, surface(self).bpp); return DD_OK; }
uint32_t s_GetSurfaceDesc(ComObject* self, Desc* d) { fill_desc(surface(self), d); return DD_OK; }
uint32_t s_Lock(ComObject* self, const WinRect* r, Desc* d, uint32_t, uint32_t) {
    const Surface& s = surface(self);
    fill_desc(s, d);
    if (r) d->surface += addr(r->top * s.pitch() + r->left * s.bpp / 8);
    return DD_OK;
}
uint32_t s_Unlock(ComObject* self, uint32_t) { if (surface(self).primary) present(surface(self)); return DD_OK; }
uint32_t s_ok(ComObject*) { return DD_OK; }
uint32_t s_ok1(ComObject*, uint32_t) { return DD_OK; }

uint32_t plain_release(ComObject* o) { if (--o->refs) return o->refs; guest::free(to_guest(o)); return 0; }
uint32_t c_SetHWnd(ComObject*, uint32_t, uint32_t) { return DD_OK; }

uint32_t d_Query(ComObject* self, const uint32_t*, addr* out) { *out = to_guest(self); add_ref(self); return DD_OK; }
uint32_t d_CreateClipper(ComObject*, uint32_t, addr* out, uint32_t) { *out = make_com_object(g_clipper_vtable, nullptr); return DD_OK; }
uint32_t d_CreateSurface(ComObject*, const Desc* d, addr* out, uint32_t) {
    const bool primary = d->caps & 0x200;
    if (!g_width) { g_width = g_options.screen_width; g_height = g_options.screen_height; }
    const int w = primary || !(d->flags & 4) ? g_width.load() : int(d->width), h = primary || !(d->flags & 2) ? g_height.load() : int(d->height);
    if (w <= 0 || h <= 0 || w > 32768 || h > 32768) return DDERR_INVALIDPARAMS;
    const bool chain = primary && d->flags & 0x20 && d->back_buffers;
    const addr s = new_surface(w, h, primary ? 0x10004200 | (chain ? 0x18u : 0u) : d->caps | 0x40u, primary);
    if (!s) return DDERR_OUTOFMEMORY;
    if (chain) {
        const addr back = new_surface(w, h, 0x1000401c, true);
        if (!back) return DDERR_OUTOFMEMORY;
        surface(ptr<ComObject>(back)).primary = false;
        surface(ptr<ComObject>(s)).back = back;
    }
    if (primary) log::info(Cat::DirectDraw, "primary surface {}x{}x{}{}", w, h, g_bpp.load(), chain ? " with back buffer" : "");
    *out = s;
    return DD_OK;
}
uint32_t d_GetCaps(ComObject*, uint32_t* driver, uint32_t* hel) {
    for (uint32_t* c : {driver, hel}) if (c) {
        const uint32_t size = c[0];
        std::memset(c + 1, 0, size - 4);
        c[1] = 0x80000000 | 0x40 | 0x200 | 0x400000 | 0x4000000; // CANBLTSYSMEM, BLT, BLTSTRETCH, COLORKEY, BLTCOLORFILL
        c[2] = 0x800 | 0x400000;                                 // no page locks needed, FLIPNOVSYNC
        c[15] = c[16] = 64u << 20;
    }
    return DD_OK;
}
uint32_t d_GetDisplayMode(ComObject*, Desc* d) {
    Surface s;
    s.w = g_width ? g_width.load() : g_options.screen_width; s.h = g_height ? g_height.load() : g_options.screen_height; s.bpp = g_bpp;
    fill_desc(s, d);
    return DD_OK;
}
uint32_t d_SetDisplayMode(ComObject*, uint32_t w, uint32_t h, uint32_t bpp, uint32_t, uint32_t) {
    if (bpp != 16 && bpp != 32) return DDERR_UNSUPPORTED; // the game then asks for 32 instead of 24
    g_width = int(w); g_height = int(h); g_bpp = int(bpp);
    log::info(Cat::DirectDraw, "display mode {}x{}x{}", w, h, bpp);
    return DD_OK;
}
uint32_t d_SetCooperativeLevel(ComObject*, uint32_t, uint32_t) { return DD_OK; }
uint32_t d_GetVerticalBlankStatus(ComObject*, uint32_t* v) { *v = 1; return DD_OK; }
uint32_t d_WaitForVerticalBlank(ComObject*, uint32_t, uint32_t) { return DD_OK; } // the window paces itself
uint32_t d_GetAvailableVidMem(ComObject*, const uint32_t*, uint32_t* total, uint32_t* available) { if (total) *total = 64u << 20; if (available) *available = 48u << 20; return DD_OK; }
uint32_t d_ok(ComObject*) { return DD_OK; }

void unsupported(Call& c) { log::warn(Cat::DirectDraw, "unsupported method {} from {}", c.name, describe(c.r.eip)); c.r.eax = DDERR_UNSUPPORTED; }

template <size_t N> addr table(const char* what, const std::array<uint32_t, N>& arg_counts, std::initializer_list<std::pair<uint32_t, addr>> known) {
    static auto& names = *new std::deque<std::string>; // never destroyed: guest threads may outlive static objects
    std::array<addr, N> v{};
    for (auto [offset, thunk] : known) v[offset / 4] = thunk;
    for (size_t i = 0; i < N; ++i)
        if (!v[i]) v[i] = make_thunk(names.emplace_back(std::format("{}+{:#x}", what, i * 4)).c_str(), &unsupported, arg_counts[i] * 4);
    return make_vtable(v);
}
uint32_t DirectDrawCreate(uint32_t, addr* out, uint32_t) { *out = create_direct_draw(); return DD_OK; }
uint32_t DirectDrawCreateEx(uint32_t, addr* out, uint32_t, uint32_t) { *out = create_direct_draw(); return DD_OK; }
} // namespace

addr create_direct_draw() { return make_com_object(g_dd_vtable, nullptr); }
Pixels surface_pixels(addr object) { return surface(ptr<ComObject>(object)).view(); }

void register_ddraw() {
#define M(fn) stdcall_thunk<fn>(#fn)
    // Argument counts (including this) of every slot, so that an unexpected call still pops correctly.
    g_dd_vtable = table<30>("IDirectDraw", {3, 1, 1, 1, 4, 5, 4, 3, 5, 5, 1, 3, 2, 3, 2, 2, 2, 2, 2, 1, 3, 6, 3, 4, 3, 1, 1, 3, 4, 3},
        {{0x00, M(d_Query)}, {0x04, M(add_ref)}, {0x08, M(plain_release)}, {0x10, M(d_CreateClipper)}, {0x18, M(d_CreateSurface)}, {0x28, M(d_ok)}, {0x2c, M(d_GetCaps)}, {0x30, M(d_GetDisplayMode)},
         {0x44, M(d_GetVerticalBlankStatus)}, {0x48, M(s_ok1)}, {0x4c, M(d_ok)}, {0x50, M(d_SetCooperativeLevel)}, {0x54, M(d_SetDisplayMode)}, {0x58, M(d_WaitForVerticalBlank)}, {0x5c, M(d_GetAvailableVidMem)}, {0x64, M(d_ok)}, {0x68, M(d_ok)}});
    g_surface_vtable = table<45>("IDirectDrawSurface", {3, 1, 1, 2, 2, 6, 4, 6, 3, 3, 4, 3, 3, 2, 2, 2, 3, 2, 2, 3, 2, 2, 2, 3, 1, 5, 2, 1, 2, 3, 3, 2, 2, 6, 2, 3, 2, 2, 2, 3, 5, 4, 2, 2, 1},
        {{0x00, M(surface_query)}, {0x04, M(add_ref)}, {0x08, M(surface_release)}, {0x14, M(s_Blt)}, {0x1c, M(s_BltFast)}, {0x2c, M(s_Flip)}, {0x30, M(s_GetAttachedSurface)}, {0x34, M(s_ok1)}, {0x38, M(s_GetCaps)},
         {0x40, M(s_GetColorKey)}, {0x44, M(s_GetDC)}, {0x48, M(s_ok1)}, {0x54, M(s_GetPixelFormat)}, {0x58, M(s_GetSurfaceDesc)}, {0x60, M(s_ok)}, {0x64, M(s_Lock)}, {0x68, M(s_ReleaseDC)}, {0x6c, M(s_ok)},
         {0x70, M(s_ok1)}, {0x74, M(s_SetColorKey)}, {0x80, M(s_Unlock)}, {0x94, M(s_ok1)}, {0x98, M(s_ok1)}});
    g_clipper_vtable = table<9>("IDirectDrawClipper", {3, 1, 1, 4, 2, 3, 2, 3, 3}, {{0x00, M(d_Query)}, {0x04, M(add_ref)}, {0x08, M(plain_release)}, {0x20, M(c_SetHWnd)}});
#undef M
    HGN_EXPORT("ddraw", DirectDrawCreate); HGN_EXPORT("ddraw", DirectDrawCreateEx);
}
} // namespace hgn::win32
