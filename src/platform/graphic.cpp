#include "platform/graphic.h"
#include "platform/archive.h"
#include "platform/film.h"
#include "platform/names.h"
#include "platform/picture_file.h"
#include "platform/report.h"
#include "platform/screen.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace hgn::platform {
namespace {
struct KeyRange { Pixel low, high; };
KeyRange range_of(const ColorKey& key) {
    const auto a = Pixel(convert_rgb(&key.first)), b = key.mode == ColorKey::One ? a : Pixel(convert_rgb(&key.last));
    return {std::min(a, b), std::max(a, b)};
}
void copy_row(Pixel* to, const Pixel* from, int32_t count, const KeyRange* key) {
    if (!key) std::memmove(to, from, size_t(count) * sizeof(Pixel));
    else if (key->low == key->high) {             // the usual case, so that the compiler can use wide registers
        const Pixel clear = key->low;
        for (int32_t i = 0; i < count; ++i) to[i] = from[i] == clear ? to[i] : from[i];
    } else
        for (int32_t i = 0; i < count; ++i) if (from[i] < key->low || from[i] > key->high) to[i] = from[i];
}
void copy_same_size(const Graphic& from, const Rect& area, Graphic& to, const Rect& target, const KeyRange* key) {
    const Rect all = target.in(to.area()).in(from.area().moved(target.left - area.left, target.top - area.top));
    if (all.empty()) return;
    const int32_t left = all.left - target.left + area.left, top = all.top - target.top + area.top;
    const bool same = from.pixels.value == to.pixels.value, upwards = same && top < all.top;
    // A row over itself, to the right: the colour key needs the old pixels.
    std::vector<Pixel> old(key && same && top == all.top && left < all.left ? size_t(all.width()) : 0);
    for (int32_t i = 0; i < all.height(); ++i) {
        const int32_t y = upwards ? all.height() - 1 - i : i;
        const Pixel* source = from.row(top + y) + left;
        if (!old.empty()) { std::copy_n(source, old.size(), old.data()); source = old.data(); }
        copy_row(to.row(all.top + y) + all.left, source, all.width(), key);
    }
}
int32_t nearest(int32_t i, int32_t to_size, int32_t from_size) { return int32_t((int64_t(i) * 2 + 1) * from_size / (2 * int64_t(to_size))); }
} // namespace

uint32_t get_color(uint32_t red, uint32_t green, uint32_t blue) { return (red & 0xf8) << 8 | (green & 0xfc) << 3 | (blue & 0xf8) >> 3; }
uint32_t get_red(uint32_t pixel) { return pixel >> 8 & 0xf8; }
uint32_t get_green(uint32_t pixel) { return pixel >> 3 & 0xfc; }
uint32_t get_blue(uint32_t pixel) { return pixel << 3 & 0xf8; }
uint32_t convert_rgb(const Color* c) { return get_color(c->red, c->green, c->blue); }

Graphic* make_graphic(int32_t width, int32_t height) {
    constexpr int32_t kLargest = 32768;
    if (width < 1 || height < 1 || width > kLargest || height > kLargest) { report("a graphic of {}x{} pixels is not possible", width, height); return nullptr; }
    addr pixels = allocate(uint32_t(width) * uint32_t(height) * sizeof(Pixel) + 64); // the blend functions of the program read a little further
    Graphic* const g = pixels ? make<Graphic>() : nullptr;
    if (!g) { release(pixels); report("no memory for a graphic of {}x{} pixels", width, height); return nullptr; }
    g->pixels.value = pixels;
    g->width = width;
    g->height = height;
    g->memory = g_graphic_memory == 2 ? 2 : 0;
    return g;
}
Graphic* create_graphic(int32_t width, int32_t height, const Color* color) {
    Graphic* const g = make_graphic(width, height);
    if (g) fill_graphic(g, color);
    return g;
}
void destroy_graphic(Graphic* g) {
    if (!g || g == get_background()) { report("DestroyGraphic: no graphic, or the background"); return; }
    forget_movie_display(g);
    release(g->pixels);
    addr block = guest::to_guest(g);
    release(block);
}
Graphic* load_graphic(const char* name) {
    if (!name) { report("LoadGraphic: no name"); return nullptr; }
    PictureFile picture(name);
    const std::string file = with_ending(name, name, ".bmp");
    if (!is_complete(name) && g_archive && g_archive->file) {
        Archive* const archive = g_archive.get();
        const int32_t position = seek_file(archive->file, 0, kFromHere);
        if (position != -1) {
            Graphic* g = nullptr;
            int32_t at;
            uint32_t bytes;
            if (const addr f = lookup_compound(archive, file.c_str(), &at, &bytes); f && picture.read(f)) g = picture.graphic();
            seek_file(archive->file, position, kFromStart);
            if (g) return g;
        }
    }
    const std::string path = in_folder(FolderType::Graphic, file.c_str());
    const addr f = open_file(path.c_str(), kRead, kExisting, 1);
    if (!f) { report("LoadGraphic: {} cannot be opened", path); return nullptr; }
    const bool good = picture.read(f);
    close_file(f);
    return good ? picture.graphic() : nullptr;
}
void get_graphic_size(const Graphic* g, int32_t* width, int32_t* height) {
    if (!g) report("GetGraphicSize: no graphic");
    *width = g ? g->width : 0;
    *height = g ? g->height : 0;
}
void fill_graphic(Graphic* g, const Color* color) {
    if (!g) { report("FillGraphic: no graphic"); return; }
    std::fill_n(g->pixels.get(), g->count(), Pixel(convert_rgb(color)));
}
uint32_t get_graphic_pixel(const Graphic* g, int32_t x, int32_t y) {
    if (!g) { report("GetGraphicPixel: no graphic"); return 0; }
    return x >= 0 && y >= 0 && x < g->width && y < g->height ? g->row(y)[x] : 0;
}
Graphic* select_graphic(Graphic*) { return nullptr; }
void unselect_graphic(Graphic*) {}
uint32_t get_graphic_memory() { return g_graphic_memory; }
uint32_t set_graphic_memory(uint32_t memory) { return g_graphic_memory = memory; }
void reset_graphic_memory() { g_graphic_memory = 0; }
bool volatile_graphic(const Graphic* g) { return g && g->memory == 2; }
bool lost_graphic(const Graphic*) { return false; }
bool safe_to_lock_graphic(const Graphic* g) { return g_draw_in_video_memory || (g_blend_directly && g && g->memory != 2); }

void copy_pixels(const Graphic& from, const Rect& area, Graphic& to, const Rect& target, const ColorKey* key) {
    if (area.empty() || target.empty()) return;
    const bool with_key = key && (key->mode == ColorKey::One || key->mode == ColorKey::Range);
    const KeyRange range = with_key ? range_of(*key) : KeyRange{};
    if (area.width() == target.width() && area.height() == target.height()) { copy_same_size(from, area, to, target, with_key ? &range : nullptr); return; }
    const Rect all = target.in(to.area());
    for (int32_t y = all.top; y < all.bottom; ++y) {
        const int32_t v = area.top + nearest(y - target.top, target.height(), area.height());
        if (v < 0 || v >= from.height) continue;
        Pixel* const row = to.row(y);
        const Pixel* const source = from.row(v);
        for (int32_t x = all.left; x < all.right; ++x) {
            const int32_t u = area.left + nearest(x - target.left, target.width(), area.width());
            if (u < 0 || u >= from.width) continue;
            const Pixel p = source[u];
            if (!with_key || p < range.low || p > range.high) row[x] = p;
        }
    }
}
void copy_at(const Graphic& from, Graphic& to, const Rect& bounds, int32_t left, int32_t top, const ColorKey& key) {
    const Rect target = from.area().moved(left, top), seen = target.in(bounds);
    if (!seen.empty()) copy_pixels(from, seen.moved(-left, -top), to, seen, &key);
}
void graphic_to_graphic(const Graphic* from, Graphic* to, const Blit* blit) {
    if (!from || !to || !blit) { report("GraphicToGraphic: a graphic or the place is missing"); return; }
    copy_at(*from, *to, to->area(), blit->left, blit->top, blit->key);
}
void partial_graphic_to_graphic(const Graphic* from, Graphic* to, const Copy* c, const ColorKey*, bool cut) {
    if (!from || !to || !c) { report("PartialGraphicToGraphic: a graphic or the place is missing"); return; }
    // A fault of the original: the colour key is never used.
    Rect area = Rect{0, 0, c->width, c->height}.moved(c->from_left, c->from_top), target = Rect{0, 0, c->width, c->height}.moved(c->to_left, c->to_top);
    if (cut) {
        // Another one: when a rectangle begins outside, it is moved inside instead of cut, and the other one stays where it is.
        const auto put_inside = [&](Rect& r, const Rect& limits) {
            r.left = std::max(r.left, 0);
            r.top = std::max(r.top, 0);
            r = Rect{r.left, r.top, r.left + c->width, r.top + c->height}.in(limits);
            return !r.empty();
        };
        if (!put_inside(area, from->area()) || !put_inside(target, to->area())) return;
        const int32_t width = std::min(area.width(), target.width()), height = std::min(area.height(), target.height());
        area = {area.left, area.top, area.left + width, area.top + height};
        target = {target.left, target.top, target.left + width, target.top + height};
    }
    copy_pixels(*from, area, *to, target);
}
void stretch_graphic_to_graphic(const Graphic* from, Graphic* to, const ColorKey* key) {
    if (!from || !to || !key) { report("StretchGraphicToGraphic: a graphic or the colour key is missing"); return; }
    copy_pixels(*from, from->area(), *to, to->area(), key);
}
} // namespace hgn::platform
