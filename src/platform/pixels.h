#pragma once
// The pixels of a graphic, as the program reads and changes them directly. A selected position moves along with most functions.
#include "platform/alpha.h"
#include "platform/graphic.h"

namespace hgn::platform {
struct Pixels {
    Ptr<Graphic> graphic;
    struct Description {                          // of DirectDraw; the program reads some parts of it
        uint32_t bytes, valid, height, width, pitch, unused1[4];
        Ptr<uint8_t> pixels;
        uint32_t unused2[8], format_bytes, format_flags, unused3, bits, red, green, blue, alpha, memory, unused4[4];
    } description;
    Ptr<Pixel> selected;                          // the pixel at x, y
    Ptr<uint8_t> row;                             // the first one of its row
    int32_t x, y;

    Pixel* at(int32_t column, int32_t line) const { return reinterpret_cast<Pixel*>(description.pixels.get() + ptrdiff_t(description.pitch) * line) + column; }
    void select(int32_t column, int32_t line);
    void move(int32_t columns, int32_t lines) { select(x + columns, y + lines); }
};
static_assert(sizeof(Pixels::Description) == 0x7c && offsetof(Pixels, description.pixels) == 0x28 && offsetof(Pixels, description.bits) == 0x58);
static_assert(sizeof(Pixels) == 0x90 && offsetof(Pixels, selected) == 0x80);

Pixels* lock_graphic(Graphic*);
void unlock_graphic(Pixels*);
void get_pixel_format(const Pixels*, uint32_t* red, uint32_t* green, uint32_t* blue, uint32_t* alpha, uint32_t* bits, uint32_t* first_row, int32_t* pitch); // first row: 2, the highest one
uint8_t* get_pixel_address(const Pixels*, int32_t x, int32_t y);

void select_pixel_at(Pixels*, int32_t x, int32_t y);
void select_pixel_x(Pixels*, int32_t x);
void select_pixel_y(Pixels*, int32_t y);
void move_pixel_x(Pixels*, int32_t columns);
void next_pixel_x(Pixels*);
void next_pixel_line(Pixels*, int32_t x);         // one row down, at x
int32_t get_pixel_x(const Pixels*);
int32_t get_pixel_y(const Pixels*);
uint32_t get_pixel_color(const Pixels*);
uint32_t set_pixel_color(Pixels*, uint32_t color); // these return the color
uint32_t get_pixel_color_at(Pixels*, int32_t x, int32_t y); // and selects it
uint32_t set_pixel_color_at(Pixels*, int32_t x, int32_t y, uint32_t color);

// Nothing below cuts at the edges of the graphic: the program does that itself.
void next_line(Pixels*, int32_t columns, int32_t lines, uint32_t color); // from the selected pixel, and selects the end
void fill_next_rectangle(Pixels*, int32_t width, int32_t height, uint32_t color); // from the selected pixel, which stays

// Rectangles from the selected pixels to the right and down (below 0: to the left and up). Afterwards both have moved to the end of theirs.
// Share: how much of "from" is seen, 0 to 255.
void blend_pixel(Pixels* to, const Pixels* from, uint8_t share);
void blend_plain(Pixels* to, Pixels* from, uint8_t share, int32_t width, int32_t height);
void blend_transparent(Pixels* to, Pixels* from, uint8_t share, uint32_t key, int32_t width, int32_t height); // not the pixels of this color
void blend_alpha(Pixels* to, Pixels* from, const Alpha*, int32_t width, int32_t height); // the table has the size of "from"
void blend_mask(Pixels* to, const Alpha*, uint32_t color, int32_t width, int32_t height);
void replace_ink_and_paper(Pixels*, uint32_t ink, uint32_t new_ink, uint32_t paper, uint32_t new_paper, int32_t width, int32_t height);
int32_t scaled(int32_t value, int32_t multiplier, int32_t divisor); // MatrixInt
void replace_paper(Pixels*, uint32_t paper, uint32_t new_paper, uint32_t new_ink, int32_t width, int32_t height); // every other color becomes the ink
} // namespace hgn::platform
