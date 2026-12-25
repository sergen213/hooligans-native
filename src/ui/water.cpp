#include "ui/water.h"
#include "base/random.h"
#include "ui/tables.h"

namespace hgn::ui::water {
namespace {
// The original keeps the numbers it works with here. Nothing else reads them, but they are part of what is compared.
struct Work { int32_t blue, line, green, line_above, left, height, line_below, right, red; };
Work& work() { return guest::ref<Work>(kProgram.at(0x547868)); }
int32_t around(int32_t i, int32_t count) { return i < 0 ? i + count : i >= count ? i - count : i; } // the picture can be put side by side
} // namespace

HGWater* construct(HGWater* w, int32_t width, int32_t height) {
    construct_xiii_object(kProgram, w);
    use_table(w, tables::kWater);
    w->old = 0;
    w->current = 1;
    w->heights.value = allocate(2 * sizeof(Ptr<int32_t>));
    const uint32_t size = uint32_t(width * height) * 4;
    for (const int32_t i : {w->old, w->current}) w->heights.get()[i].value = allocate(size);
    for (const int32_t i : {w->old, w->current}) std::memset(w->heights_of(i), 0, size);
    w->picture.value = guest::to_guest(the_engine()->level->graphics->add_empty(width, height));
    set_movement(w, 0.125f, 4, 4);
    set_color(w, platform::get_color(128, 128, 128), 128);
    return w;
}
void set_movement(HGWater* w, float loss, int32_t drop_size, int32_t drop_height) {
    w->damping = loss < 0 || loss > 0 ? int32_t(1.0 / loss) : 0;
    w->drop_size = drop_size;
    w->drop_height = drop_height;
}
void set_color(HGWater* w, uint32_t color, uint32_t unknown) {
    w->red = int32_t(platform::get_red(color));
    w->green = int32_t(platform::get_green(color));
    w->blue = int32_t(platform::get_blue(color));
    w->unknown = unknown;
}
void advance_by(HGWater* w, int32_t steps) { while (steps-- > 0) advance(w); }
void advance(HGWater* w) {
    drop(w, w->drop_size, w->drop_height);
    drop(w, w->drop_size, -w->drop_height);
    w->old = w->current;
    w->current = !w->current;
    const int32_t width = w->picture->width, height = w->picture->height;
    const int32_t* const old = w->heights_of(w->old);
    int32_t* const now = w->heights_of(w->current);
    Work& last = work();
    for (int32_t y = 0; y < height; ++y) {
        const int32_t line = y * width, above = around(y - 1, height) * width, below = around(y + 1, height) * width;
        last.line = line;
        last.line_above = above;
        last.line_below = below;
        for (int32_t x = 0; x < width; ++x) {
            const int32_t left = around(x - 1, width), right = around(x + 1, width);
            int32_t value = (old[below + x] + old[above + x] + old[line + left] + old[line + right]) / 2 - now[line + x];
            if (w->damping) value -= value / w->damping;
            now[line + x] = value;
            last.left = left;
            last.right = right;
            last.height = value;
        }
    }
}
XIIIGraphicNode* draw(HGWater* w) {
    const addr pixels = w->picture->create_lock();
    Work& last = work();
    uint32_t i = 0;
    for (int32_t y = 0; y < w->picture->height; ++y) {
        for (int32_t x = 0; x < w->picture->width; ++x, ++i) {
            const int32_t height = w->heights_of(w->current)[i];
            const int32_t uneven = int32_t(i % 11 + 10), glitter = uneven % 2 ? 0 : uneven;
            const auto part = [&](int32_t calm) {
                const int32_t value = calm ? calm + height : 0;
                return value > calm + 5 ? value + glitter : value;
            };
            last.red = part(w->red);
            last.green = part(w->green);
            last.blue = part(w->blue);
            platform::set_pixel_color(pixels, platform::get_color(uint32_t(last.red), uint32_t(last.green), uint32_t(last.blue)));
            platform::next_pixel(pixels);
        }
        platform::next_pixel_line(pixels, 0);
    }
    w->picture->release_lock();
    return w->picture.get();
}
void drop(HGWater* w, int32_t size, int32_t height) {
    Random random(kProgram);
    const int32_t left = random.up_to(w->picture->width - 1), top = random.up_to(w->picture->height - 1);
    const int32_t width = w->picture->width;
    int32_t* const now = w->heights_of(w->current);
    for (int32_t y = top; y < top + size; ++y)
        for (int32_t x = left; x < left + size; ++x) now[y % w->picture->height * width + x % width] -= height;
}
} // namespace hgn::ui::water
