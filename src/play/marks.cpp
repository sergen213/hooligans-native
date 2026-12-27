#include "play/marks.h"
#include <algorithm>
#include <cmath>

namespace hgn::play {
namespace {
constexpr uint16_t kRim = 0x0841, kLost = 0x4208; // nearly black, and dark grey for the health that is gone

void fill(const Canvas& c, int left, int top, int width, int height, uint16_t color) {
    const int first = std::max(left, 0), last = std::min(left + width, c.width);
    if (first >= last) return;
    for (int y = std::max(top, 0); y < std::min(top + height, c.height); ++y) std::fill_n(c.pixels + ptrdiff_t(y) * c.width + first, last - first, color);
}
} // namespace

void draw_outline(const Canvas& c, const Outline& o, int x, int y, uint16_t color) {
    const int left = x + o.left, top = y + o.top;
    const auto seen = [&](int column, int row) { return column >= 0 && row >= 0 && column < o.width && row < o.height && o.seen[size_t(row) * size_t(o.width) + size_t(column)]; };
    const int first = std::max(-1, -left), last = std::min(o.width + 1, c.width - left);
    for (int row = std::max(-1, -top); row < std::min(o.height + 1, c.height - top); ++row) {
        uint16_t* const to = c.pixels + ptrdiff_t(top + row) * c.width;
        for (int column = first; column < last; ++column)
            if (!seen(column, row) && (seen(column - 1, row) || seen(column + 1, row) || seen(column, row - 1) || seen(column, row + 1))) to[left + column] = color;
    }
}

uint16_t health_color(float health) {
    const float h = std::clamp(health, 0.0f, 1.0f);
    const int red = int(std::lround(31 * std::min(2 - 2 * h, 1.0f))), green = int(std::lround(63 * std::min(2 * h, 1.0f)));
    return uint16_t(red << 11 | green << 5);
}

void draw_bar(const Canvas& c, int middle, int bottom, float health) {
    const int left = middle - kBarWidth / 2, top = bottom - kBarHeight;
    // Whoever lives has at least one column, and only who is unhurt has all of them.
    const int full = health >= 1 ? kBarWidth : std::clamp(int(std::ceil(double(health) * kBarWidth)), 0, kBarWidth - 1);
    fill(c, left - 1, top - 1, kBarWidth + 2, kBarHeight + 2, kRim);
    fill(c, left, top, full, kBarHeight, health_color(health));
    fill(c, left + full, top, kBarWidth - full, kBarHeight, kLost);
}
} // namespace hgn::play
