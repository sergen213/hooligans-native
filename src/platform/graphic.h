#pragma once
// Pictures in memory. A pixel has 16 bits: 5 red, 6 green, 5 blue; the rows follow each other without a gap.
#include "platform/heap.h"

namespace hgn::platform {
using Pixel = uint16_t;

struct Color { uint8_t blue, green, red; };
struct ColorKey {                                 // colours that are left out when a picture is copied
    enum Mode : int32_t { None, One, Range };
    int32_t mode;
    Color first;
    uint8_t unused1;
    Color last;
    uint8_t unused2;
};
struct Blit {
    int32_t left, top;                            // in the target
    ColorKey key, unused;
};
struct Copy { int32_t from_left, from_top, to_left, to_top, width, height; };
static_assert(sizeof(ColorKey) == 12 && sizeof(Blit) == 32 && sizeof(Copy) == 24);

struct Rect {
    int32_t left, top, right, bottom;             // right and bottom are outside
    int32_t width() const { return right - left; }
    int32_t height() const { return bottom - top; }
    Rect moved(int32_t x, int32_t y) const { return {left + x, top + y, right + x, bottom + y}; }
    Rect in(const Rect& o) const { return {std::max(left, o.left), std::max(top, o.top), std::min(right, o.right), std::min(bottom, o.bottom)}; }
    bool empty() const { return right <= left || bottom <= top; }
};
static_assert(sizeof(Rect) == 16);

struct Graphic {
    Ptr<Pixel> pixels;
    int32_t width, height;
    uint32_t memory;                              // where the program wanted it: 2 in the graphics card
    size_t count() const { return size_t(width) * size_t(height); }
    Pixel* row(int32_t y) const { return pixels.get() + ptrdiff_t(y) * width; }
    Rect area() const { return {0, 0, width, height}; }
};
static_assert(sizeof(Graphic) == 16);

inline uint32_t g_graphic_memory;

uint32_t get_color(uint32_t red, uint32_t green, uint32_t blue); // a pixel; only the lowest 8 bits of each count
uint32_t get_red(uint32_t pixel);                 // 0 to 0xf8
uint32_t get_green(uint32_t pixel);               // 0 to 0xfc
uint32_t get_blue(uint32_t pixel);
uint32_t convert_rgb(const Color*);

Graphic* make_graphic(int32_t width, int32_t height); // pixels as the memory was; nullptr: a wrong size
Graphic* create_graphic(int32_t width, int32_t height, const Color*);
Graphic* load_graphic(const char* name);          // from the current archive or the folder for pictures; ".bmp" if name has no ending
void destroy_graphic(Graphic*);                   // not the background
void get_graphic_size(const Graphic*, int32_t* width, int32_t* height);
void fill_graphic(Graphic*, const Color*);
uint32_t get_graphic_pixel(const Graphic*, int32_t x, int32_t y); // 0 outside
Graphic* select_graphic(Graphic*);                // these two kept pictures in fast memory; there is nothing to do any more
void unselect_graphic(Graphic*);
uint32_t get_graphic_memory();
uint32_t set_graphic_memory(uint32_t);            // returns it
void reset_graphic_memory();
bool volatile_graphic(const Graphic*);            // it may lose its content (which does not happen here)
bool lost_graphic(const Graphic*);
bool safe_to_lock_graphic(const Graphic*);        // whether the program should change the pixels of this one directly

// Copies a rectangle. When the sizes differ the nearest pixel is taken. Everything outside of the graphics is cut off.
void copy_pixels(const Graphic& from, const Rect& area, Graphic& to, const Rect& target, const ColorKey* = nullptr);
void copy_at(const Graphic& from, Graphic& to, const Rect& bounds, int32_t left, int32_t top, const ColorKey& key); // in the original size

void graphic_to_graphic(const Graphic* from, Graphic* to, const Blit*);
void partial_graphic_to_graphic(const Graphic* from, Graphic* to, const Copy*, const ColorKey*, bool cut); // cut: the rectangles may lie outside
void stretch_graphic_to_graphic(const Graphic* from, Graphic* to, const ColorKey*);
} // namespace hgn::platform
