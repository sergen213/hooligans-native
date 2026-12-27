#include "play/shade.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace hgn::play {
namespace {
// Every pixel moves to where its shadow falls. The place lies between four pixels, which share it.
CastShadow cast(const Outline& o, const std::vector<float>& ground, uint8_t darkness) { // ground: row of the ground below each column
    CastShadow s;
    if (o.width <= 0 || o.height <= 0) return s;
    const auto each = [&](auto f) {
        for (int y = 0; y < o.height; ++y)
            for (int x = 0; x < o.width; ++x) {
                if (!o.seen[size_t(y) * size_t(o.width) + size_t(x)]) continue;
                const float bottom = ground[size_t(x)], up = std::max(bottom - float(y), 0.0f);
                f(float(x) - up * kShadowLeft, bottom - up * kShadowUp);
            }
    };
    float left = 1e9f, top = 1e9f, right = -1e9f, last = -1e9f;
    each([&](float x, float y) {
        left = std::min(left, x);
        right = std::max(right, x);
        top = std::min(top, y);
        last = std::max(last, y);
    });
    if (left > right) return s;
    const int first_x = int(std::floor(left)), first_y = int(std::floor(top));
    s.left = o.left + first_x;
    s.top = o.top + first_y;
    s.width = int(std::floor(right)) - first_x + 2;
    s.height = int(std::floor(last)) - first_y + 2;
    std::vector<float> parts(size_t(s.width) * size_t(s.height));
    each([&](float x, float y) {
        x -= float(first_x);
        y -= float(first_y);
        const int column = int(x), row = int(y);
        const float part_x = x - float(column), part_y = y - float(row);
        float* const at = &parts[size_t(row) * size_t(s.width) + size_t(column)];
        at[0] += (1 - part_x) * (1 - part_y);
        at[1] += part_x * (1 - part_y);
        at[s.width] += (1 - part_x) * part_y;
        at[s.width + 1] += part_x * part_y;
    });
    s.dark.resize(parts.size());
    std::ranges::transform(parts, s.dark.begin(), [&](float p) { return uint8_t(std::min(p, 1.0f) * float(darkness) + 0.5f); });
    return s;
}
} // namespace

CastShadow shadow_of_figure(const Outline& o, float feet, uint8_t darkness) { return cast(o, std::vector<float>(size_t(std::max(o.width, 0)), feet), darkness); }
CastShadow shadow_of_body(const Outline& o, uint8_t darkness) {
    constexpr float kNothing = -1e6f, kSteepest = 0.5f, kStep = 12; // a door step makes its neighbours not hang in the air
    std::vector<float> lowest(size_t(std::max(o.width, 0)), kNothing);
    for (int y = 0; y < o.height; ++y)
        for (int x = 0; x < o.width; ++x) if (o.seen[size_t(y) * size_t(o.width) + size_t(x)]) lowest[size_t(x)] = float(y);
    std::vector<float> ground = lowest;
    for (int x = 1; x < o.width; ++x) ground[size_t(x)] = std::max(ground[size_t(x)], ground[size_t(x) - 1] - kSteepest);
    for (int x = o.width - 2; x >= 0; --x) ground[size_t(x)] = std::max(ground[size_t(x)], ground[size_t(x) + 1] - kSteepest);
    for (size_t x = 0; x < ground.size(); ++x) if (ground[x] - lowest[x] < kStep) ground[x] = lowest[x];
    return cast(o, ground, darkness);
}

uint16_t darkened(uint16_t c, uint8_t darkness) {
    const uint32_t light = 256u - darkness;
    const auto part = [&](uint32_t v) { return (v * light + 128) >> 8; };
    return uint16_t(part(c >> 11) << 11 | part(c >> 5 & 63) << 5 | part(c & 31));
}

void Shade::begin(int width, int height) {
    if (width != width_ || height != height_) {
        width_ = width;
        height_ = height;
        dark_.assign(size_t(width) * size_t(height), 0);
        rows_.assign(size_t(height), {width, 0});
        return;
    }
    for (int y = 0; y < height_; ++y) {
        Span& s = rows_[size_t(y)];
        if (s.first < s.last) std::fill_n(dark_.data() + size_t(y) * size_t(width_) + s.first, s.last - s.first, uint8_t(0));
        s = {width_, 0};
    }
}
void Shade::add(const CastShadow& s, int x, int y) {
    const int left = x + s.left, top = y + s.top, first = std::max(left, 0), last = std::min(left + s.width, width_);
    if (first >= last) return;
    for (int row = std::max(top, 0); row < std::min(top + s.height, height_); ++row) {
        const uint8_t* const from = s.dark.data() + size_t(row - top) * size_t(s.width);
        uint8_t* const to = dark_.data() + size_t(row) * size_t(width_);
        for (int column = first; column < last; ++column) to[column] = std::max(to[column], from[column - left]);
        Span& span = rows_[size_t(row)];
        span = {std::min(span.first, first), std::max(span.last, last)};
    }
}
namespace {
// darkened() for eight pixels at once: the compiler finds that only with 16 bits and without a question for each pixel. 0 changes nothing.
void darken_eight(uint16_t* row, const uint8_t* dark) {
    uint16_t light[8], color[8];
    for (int i = 0; i < 8; ++i) light[i] = uint16_t(256 - dark[i]);
    std::memcpy(color, row, sizeof color);
    for (int i = 0; i < 8; ++i) {
        const uint16_t red = uint16_t(uint16_t((color[i] >> 11) * light[i] + 128) >> 8), green = uint16_t(uint16_t((color[i] >> 5 & 63) * light[i] + 128) >> 8),
                       blue = uint16_t(uint16_t((color[i] & 31) * light[i] + 128) >> 8);
        color[i] = uint16_t(red << 11 | green << 5 | blue);
    }
    std::memcpy(row, color, sizeof color);
}
} // namespace
void Shade::darken(uint16_t* view) const {
    for (int y = 0; y < height_; ++y) {
        const Span s = rows_[size_t(y)];
        const uint8_t* const dark = dark_.data() + size_t(y) * size_t(width_);
        uint16_t* const row = view + size_t(y) * size_t(width_);
        for (int x = s.first; x < s.last;) {
            uint64_t eight = 1;                   // most of a row lies between the shadows
            if (x + 8 <= s.last) std::memcpy(&eight, dark + x, sizeof eight);
            if (!eight) { x += 8; continue; }
            if (x + 8 <= s.last) {
                darken_eight(row + x, dark + x);
                x += 8;
            } else {
                for (; x < s.last; ++x) row[x] = darkened(row[x], dark[x]);
            }
        }
    }
}
} // namespace hgn::play
