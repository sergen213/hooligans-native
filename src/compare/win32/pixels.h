#pragma once
// Pixel memory shared by DirectDraw surfaces and GDI bitmaps.
#include <array>
#include <cstdint>
#include <optional>

namespace hgn::win32 {
struct WinRect { int32_t left, top, right, bottom; };

struct Pixels {
    uint8_t* bits = nullptr;                 // first byte of the top row
    int w = 0, h = 0, bpp = 0;               // 1, 4, 8, 16, 24 or 32
    int stride = 0;                          // bytes to the next lower row; negative for bottom-up bitmaps
    bool rgb555 = false;                     // 16 bit only; otherwise 565
    const uint32_t* palette = nullptr;       // 0x00RRGGBB, for up to 8 bit
    uint8_t* row(int y) const { return bits + ptrdiff_t(y) * stride; }
};

uint32_t read_rgb(const Pixels&, int x, int y);            // 0x00RRGGBB
void write_rgb(const Pixels&, int x, int y, uint32_t rgb);

struct ColorKey { uint32_t low = 0, high = 0; };           // inclusive range of raw pixel values
struct BlitOptions { std::optional<ColorKey> source_key, dest_key; bool mirror_x = false, mirror_y = false; };
// Copies with nearest-texel scaling, clipped to both images. Equal formats are copied as raw values.
void blit(const Pixels& to, WinRect dst, const Pixels& from, WinRect src, const BlitOptions& = {});
void fill(const Pixels& to, WinRect dst, uint32_t raw);

std::optional<Pixels> dc_pixels(uint32_t dc);              // gdi32.cpp
uint32_t open_surface_dc(const Pixels&);                   // a device context that draws on a DirectDraw surface
void close_surface_dc(uint32_t dc);
} // namespace hgn::win32
