#include "platform/pixels.h"
#include "platform/report.h"
#include <cstdlib>
#include <utility>

namespace hgn::platform {
namespace {
constexpr uint32_t kRed = 0xf800, kGreen = 0x7e0, kBlue = 0x1f;

// Each part of the pixel is cut down once, at the end.
Pixel mixed(uint32_t to, uint32_t from, uint32_t share) {
    const auto part = [&](uint32_t mask) { return ((from & mask) * share + (to & mask) * (255 - share)) >> 8 & mask; };
    return Pixel(part(kRed) | part(kGreen) | part(kBlue));
}
// Here both summands are cut down first. The result may be darker by one step.
Pixel mixed_parts(uint32_t to, uint32_t from, uint32_t share) {
    const auto part = [&](uint32_t (*of)(uint32_t)) { return (of(from) * share >> 8) + (of(to) * (255 - share) >> 8); };
    return Pixel(get_color(part(get_red), part(get_green), part(get_blue)));
}
struct Area {                                     // pixels from the selected one, always to the right and down
    int32_t width, height;
    template <class... P> Area(int32_t w, int32_t h, P*... pixels) : width(std::abs(w)), height(std::abs(h)) {
        (pixels->move(std::min(w, 0), std::min(h, 0)), ...);
    }
    template <class... P> void done(P*... pixels) const { (pixels->move(width, height), ...); }
    bool empty() const { return !width || !height; }
};
template <class Change> void change_pixels(Pixels* p, int32_t w, int32_t h, Change change) {
    if (!w || !h) return;
    const Area area(w, h, p);
    for (int32_t y = 0; y < area.height; ++y) {
        Pixel* const to = p->at(p->x, p->y + y);
        for (int32_t x = 0; x < area.width; ++x) to[x] = change(to[x]);
    }
    area.done(p);
}
template <class Change> void mix_pixels(Pixels* p, Pixels* q, int32_t w, int32_t h, Change change) {
    if (!w || !h) return;
    const Area area(w, h, p, q);
    for (int32_t y = 0; y < area.height; ++y) {
        Pixel* const to = p->at(p->x, p->y + y);
        const Pixel* const from = q->at(q->x, q->y + y);
        for (int32_t x = 0; x < area.width; ++x) to[x] = change(to[x], from[x]);
    }
    area.done(p, q);
}
} // namespace

void Pixels::select(int32_t column, int32_t line) {
    x = column;
    y = line;
    row.value = description.pixels.value + description.pitch * uint32_t(line);
    selected.value = row.value + uint32_t(column) * sizeof(Pixel);
}
Pixels* lock_graphic(Graphic* g) {
    if (!g) { report("LockGraphic: no graphic"); return nullptr; }
    Pixels* const p = make<Pixels>();
    if (!p) return nullptr;
    p->graphic.value = guest::to_guest(g);
    auto& d = p->description;
    d.bytes = sizeof d;
    d.valid = 0x100f;                             // memory, height, width, pitch, format
    d.height = uint32_t(g->height);
    d.width = uint32_t(g->width);
    d.pitch = uint32_t(g->width) * sizeof(Pixel);
    d.pixels.value = g->pixels.value;
    d.format_bytes = 32;
    d.format_flags = 0x40;                        // red, green and blue
    d.bits = 16;
    d.red = kRed;
    d.green = kGreen;
    d.blue = kBlue;
    p->select(0, 0);
    return p;
}
void unlock_graphic(Pixels* p) {
    addr block = guest::to_guest(p);
    release(block);
}
void get_pixel_format(const Pixels* p, uint32_t* red, uint32_t* green, uint32_t* blue, uint32_t* alpha, uint32_t* bits, uint32_t* first_row, int32_t* pitch) {
    const auto& d = p->description;
    *red = d.red;
    *green = d.green;
    *blue = d.blue;
    *alpha = d.alpha;
    *bits = d.bits;
    *first_row = 2;
    *pitch = int32_t(d.pitch);
}
uint8_t* get_pixel_address(const Pixels* p, int32_t x, int32_t y) { return reinterpret_cast<uint8_t*>(p->at(x, y)); }

void select_pixel_at(Pixels* p, int32_t x, int32_t y) { p->select(x, y); }
void select_pixel_x(Pixels* p, int32_t x) { p->select(x, p->y); }
void select_pixel_y(Pixels* p, int32_t y) { p->select(p->x, y); }
void move_pixel_x(Pixels* p, int32_t columns) { p->move(columns, 0); }
void next_pixel_x(Pixels* p) { p->move(1, 0); }
void next_pixel_line(Pixels* p, int32_t x) { p->select(x, p->y + 1); }
int32_t get_pixel_x(const Pixels* p) { return p->x; }
int32_t get_pixel_y(const Pixels* p) { return p->y; }
uint32_t get_pixel_color(const Pixels* p) { return *p->selected; }
uint32_t set_pixel_color(Pixels* p, uint32_t color) { *p->selected = Pixel(color); return color; }
uint32_t get_pixel_color_at(Pixels* p, int32_t x, int32_t y) { p->select(x, y); return get_pixel_color(p); }
uint32_t set_pixel_color_at(Pixels* p, int32_t x, int32_t y, uint32_t color) { p->select(x, y); return set_pixel_color(p, color); }

void next_line(Pixels* p, int32_t columns, int32_t lines, uint32_t color) {
    const int32_t end_x = p->x + columns, end_y = p->y + lines;
    if (!lines) {                                 // here the last pixel is not drawn, or, to the left or up, the first one
        const int32_t left = std::min(p->x, end_x);
        for (int32_t i = 0; i < std::abs(columns); ++i) *p->at(left + i, p->y) = Pixel(color);
    } else if (!columns) {
        const int32_t top = std::min(p->y, end_y);
        for (int32_t i = 0; i < std::abs(lines); ++i) *p->at(p->x, top + i) = Pixel(color);
    } else {                                      // Bresenham
        const int32_t across = std::abs(columns), down = std::abs(lines), step_x = columns < 0 ? -1 : 1, step_y = lines < 0 ? -1 : 1;
        const bool steep = across < down;
        const int32_t longer = std::max(across, down), shorter = std::min(across, down);
        int32_t rest = 2 * shorter - longer, x = p->x, y = p->y;
        for (int32_t i = 0; i <= longer; ++i) {
            *p->at(x, y) = Pixel(color);
            const bool both = rest >= 0;
            if (both || !steep) x += step_x;
            if (both || steep) y += step_y;
            rest += both ? 2 * (shorter - longer) : 2 * shorter;
        }
    }
    p->select(end_x, end_y);
}
void fill_next_rectangle(Pixels* p, int32_t width, int32_t height, uint32_t color) {
    const int32_t left = p->x + std::min(width, 0), top = p->y + std::min(height, 0);
    for (int32_t y = 0; y < std::abs(height); ++y) std::fill_n(p->at(left, top + y), std::abs(width), Pixel(color));
}

int32_t scaled(int32_t value, int32_t multiplier, int32_t divisor) { return divisor ? int32_t(int64_t(value) * multiplier / divisor) : 0; } // the original crashed for 0

void blend_pixel(Pixels* to, const Pixels* from, uint8_t share) {
    if (share) *to->selected = mixed_parts(*to->selected, *from->selected, share);
}
void blend_plain(Pixels* to, Pixels* from, uint8_t share, int32_t width, int32_t height) {
    mix_pixels(to, from, width, height, [share](Pixel a, Pixel b) { return share ? mixed(a, b, share) : a; });
}
void blend_transparent(Pixels* to, Pixels* from, uint8_t share, uint32_t key, int32_t width, int32_t height) {
    mix_pixels(to, from, width, height, [share, key](Pixel a, Pixel b) { return share && b != key ? mixed(a, b, share) : a; });
}
void blend_alpha(Pixels* to, Pixels* from, const Alpha* alpha, int32_t width, int32_t height) {
    if (!width || !height || !from || !alpha) return; // the original did not look whether there is something to blend
    const Area area(width, height, to, from);
    const uint32_t row_bytes = from->description.width;
    for (int32_t y = 0; y < area.height; ++y) {
        Pixel* const target = to->at(to->x, to->y + y);
        const Pixel* const source = from->at(from->x, from->y + y);
        const uint8_t* const shares = alpha->shares.get() + ptrdiff_t(from->y + y) * row_bytes + from->x;
        for (int32_t x = 0; x < area.width; ++x) if (shares[x]) target[x] = mixed(target[x], source[x], shares[x]);
    }
    area.done(to, from);
}
void blend_mask(Pixels* to, const Alpha* alpha, uint32_t color, int32_t width, int32_t height) {
    if (!alpha || !width || !height) return;
    // A fault of the original: the table is read as if it had the width of the rectangle, from the place of the rectangle in the graphic.
    const int32_t left = to->x + std::min(width, 0), top = to->y + std::min(height, 0);
    uint32_t i = uint32_t(top * std::abs(width) + left);
    change_pixels(to, width, height, [&](Pixel p) {
        const uint8_t share = i < alpha->bytes ? alpha->shares.get()[i] : 0; // the original read on behind the table
        ++i;
        return share ? mixed_parts(p, color, share) : p;
    });
}
void replace_ink_and_paper(Pixels* p, uint32_t ink, uint32_t new_ink, uint32_t paper, uint32_t new_paper, int32_t width, int32_t height) {
    change_pixels(p, width, height, [=](Pixel c) { return c == Pixel(ink) ? Pixel(new_ink) : c == Pixel(paper) ? Pixel(new_paper) : c; });
}
void replace_paper(Pixels* p, uint32_t paper, uint32_t new_paper, uint32_t new_ink, int32_t width, int32_t height) {
    change_pixels(p, width, height, [=](Pixel c) { return c == Pixel(paper) ? Pixel(new_paper) : Pixel(new_ink); });
}
} // namespace hgn::platform
