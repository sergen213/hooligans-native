#pragma once
// Darkness on the ground, one byte for each pixel of the view. Knows nothing of the game: shadows.cpp says what stands where.
#include <cstdint>
#include <vector>

namespace hgn::play {
// Where the shadow of a point falls that is one pixel above the ground. It is that of the shadows which are painted on the ground under trees,
// lamps and benches, the same on every map: measured under almost 1,500 of them (docs/rendering-analysis.md, "Shadows").
inline constexpr float kShadowLeft = 0.07f, kShadowUp = 0.40f;

struct Outline {                                  // what can be seen of a thing: 1, else 0; by rows, relative to its place
    int left = 0, top = 0, width = 0, height = 0;
    std::vector<uint8_t> seen;
};
struct CastShadow {                                 // the same for its shadow, with the darkness of each pixel
    int left = 0, top = 0, width = 0, height = 0;
    std::vector<uint8_t> dark;
};
// Something flat that stands upright and has its feet on one row, for example a man.
CastShadow shadow_of_figure(const Outline&, float feet, uint8_t darkness);
// A house or a car. Where it touches the ground follows from its lower edge: walls run at most half as steep as they are long, so what lies
// higher, such as an awning or the arm of a crane, does not stand on the ground.
CastShadow shadow_of_body(const Outline&, uint8_t darkness);

class Shade {
public:
    void begin(int width, int height);            // no shadow anywhere
    void add(const CastShadow&, int x, int y);      // shadows that overlap do not become darker
    uint8_t at(int x, int y) const { return x < 0 || y < 0 || x >= width_ || y >= height_ ? 0 : dark_[size_t(y) * size_t(width_) + size_t(x)]; }
    void darken(uint16_t* view) const;            // rows without a gap; 5 bits red, 6 green, 5 blue
private:
    struct Span { int first, last; };             // columns with a shadow, last one outside
    int width_ = 0, height_ = 0;
    std::vector<uint8_t> dark_;
    std::vector<Span> rows_;
};
uint16_t darkened(uint16_t color, uint8_t darkness);
} // namespace hgn::play
