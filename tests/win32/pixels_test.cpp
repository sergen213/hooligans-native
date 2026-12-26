// Blits against a slow model that works on whole pixels and a snapshot of the source.
#include "compare/win32/pixels.h"
#include <gtest/gtest.h>
#include <random>
#include <vector>
using namespace hgn::win32;

namespace {
struct Image {
    std::vector<uint8_t> bytes;
    Pixels p;
    Image(int w, int h, int bpp, bool bottom_up = false) {
        const int stride = (w * bpp + 31) / 32 * 4 + 4; // four bytes that no blit may touch
        bytes.assign(size_t(stride) * size_t(h), 0xa5);
        p.w = w; p.h = h; p.bpp = bpp;
        p.stride = bottom_up ? -stride : stride;
        p.bits = bottom_up ? bytes.data() + size_t(stride) * size_t(h - 1) : bytes.data();
    }
    Image(const Image&) = delete;
    uint32_t get(int x, int y) const {
        uint32_t v = 0;
        for (int i = p.bpp / 8; i-- > 0;) v = v << 8 | p.row(y)[x * p.bpp / 8 + i];
        return v;
    }
    void set(int x, int y, uint32_t v) { for (int i = 0; i < p.bpp / 8; ++i) p.row(y)[x * p.bpp / 8 + i] = uint8_t(v >> (8 * i)); }
    std::vector<uint32_t> all() const {
        std::vector<uint32_t> v;
        for (int y = 0; y < p.h; ++y) for (int x = 0; x < p.w; ++x) v.push_back(get(x, y));
        return v;
    }
    bool padding_intact() const {
        for (int y = 0; y < p.h; ++y) for (int i = p.w * p.bpp / 8; i < std::abs(p.stride); ++i) if (p.row(y)[i] != 0xa5) return false;
        return true;
    }
};
void noise(Image& image, unsigned seed, uint32_t colours = 0) { // few colours: keys hit often
    std::mt19937 r(seed);
    const uint32_t mask = image.p.bpp == 32 ? 0xffffff : (1u << image.p.bpp) - 1;
    for (int y = 0; y < image.p.h; ++y) for (int x = 0; x < image.p.w; ++x) image.set(x, y, colours ? r() % colours : r() & mask);
}
bool hit(const std::optional<ColorKey>& k, uint32_t v) { return k && v >= k->low && v <= k->high; }

// Same format, same size: what must be in `to` afterwards.
std::vector<uint32_t> expected(const Image& to, WinRect d, const Image& from, WinRect s, const BlitOptions& o) {
    std::vector<uint32_t> result = to.all();
    const std::vector<uint32_t> source = from.all();
    const int w = d.right - d.left, h = d.bottom - d.top;
    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) {
        const int x = d.left + i, y = d.top + j, u = s.left + (o.mirror_x ? w - 1 - i : i), v = s.top + (o.mirror_y ? h - 1 - j : j);
        if (x < 0 || y < 0 || x >= to.p.w || y >= to.p.h || u < 0 || v < 0 || u >= from.p.w || v >= from.p.h) continue;
        const uint32_t c = source[size_t(v * from.p.w + u)];
        uint32_t& target = result[size_t(y * to.p.w + x)];
        if (hit(o.source_key, c) || (o.dest_key && !hit(o.dest_key, target))) continue;
        target = c;
    }
    return result;
}
WinRect rect(int x, int y, int w, int h) { return {x, y, x + w, y + h}; }
} // namespace

TEST(Blit, KeysClippingAndMirrorsMatchTheModel) {
    std::mt19937 r(1);
    const auto pick = [&](int low, int high) { return low + int(r() % unsigned(high - low + 1)); };
    for (int round = 0; round < 3000; ++round) {
        const int bpp = std::array{16, 16, 24, 32}[r() % 4];
        Image to(pick(1, 40), pick(1, 12), bpp, r() % 2), from(pick(1, 40), pick(1, 12), bpp, r() % 2);
        noise(to, r(), 4); noise(from, r(), 4);
        const int w = pick(1, 50), h = pick(1, 16);
        const WinRect d = rect(pick(-20, 40), pick(-8, 12), w, h), s = rect(pick(-20, 40), pick(-8, 12), w, h);
        BlitOptions o;
        if (r() % 2) { const uint32_t low = r() % 4; o.source_key = ColorKey{low, low + (r() % 3 ? 0 : 1)}; }
        if (r() % 4 == 0) { const uint32_t low = r() % 4; o.dest_key = ColorKey{low, low}; }
        o.mirror_x = r() % 4 == 0; o.mirror_y = r() % 4 == 0;
        const auto want = expected(to, d, from, s, o);
        blit(to.p, d, from.p, s, o);
        ASSERT_EQ(to.all(), want) << "round " << round << ", " << bpp << " bit";
        ASSERT_TRUE(to.padding_intact()) << "round " << round;
    }
}
TEST(Blit, OverlapInOneSurfaceIsASnapshot) {
    for (int bpp : {16, 32}) for (int dy = -2; dy <= 2; ++dy) for (int dx = -3; dx <= 3; ++dx) {
        Image image(48, 12, bpp);
        noise(image, 7);
        const WinRect s = rect(4, 3, 40, 6), d = rect(4 + dx, 3 + dy, 40, 6);
        const auto want = expected(image, d, image, s, {});
        blit(image.p, d, image.p, s);
        EXPECT_EQ(image.all(), want) << bpp << " bit, moved by " << dx << "," << dy;
    }
}
TEST(Blit, OverlapWithAColourKeyIsASnapshot) {
    for (int bpp : {16, 32}) for (int dy = -2; dy <= 2; ++dy) for (int dx = -3; dx <= 3; ++dx) {
        Image image(48, 12, bpp);
        noise(image, 7, 4);
        const WinRect s = rect(4, 3, 40, 6), d = rect(4 + dx, 3 + dy, 40, 6);
        const BlitOptions o{.source_key = ColorKey{2, 2}, .dest_key = {}};
        const auto want = expected(image, d, image, s, o);
        blit(image.p, d, image.p, s, o);
        EXPECT_EQ(image.all(), want) << bpp << " bit, moved by " << dx << "," << dy;
    }
}
TEST(Blit, UnusedByteOf32BitPixelsIsNotCompared) {
    Image from(2, 1, 32), to(2, 1, 32);
    from.set(0, 0, 0xff00ff00); from.set(1, 0, 0xff112233);
    to.set(0, 0, 7); to.set(1, 0, 7);
    blit(to.p, rect(0, 0, 2, 1), from.p, rect(0, 0, 2, 1), {.source_key = ColorKey{0x00ff00, 0x00ff00}, .dest_key = {}});
    EXPECT_EQ(to.get(0, 0), 7u);
    EXPECT_EQ(to.get(1, 0) & 0xffffff, 0x112233u);
}
TEST(Blit, DoublingAndHalving) {
    Image small(5, 3, 16), big(10, 6, 16), back(5, 3, 16);
    noise(small, 3);
    blit(big.p, rect(0, 0, 10, 6), small.p, rect(0, 0, 5, 3));
    for (int y = 0; y < 6; ++y) for (int x = 0; x < 10; ++x) ASSERT_EQ(big.get(x, y), small.get(x / 2, y / 2)) << x << "," << y;
    blit(back.p, rect(0, 0, 5, 3), big.p, rect(0, 0, 10, 6));
    EXPECT_EQ(back.all(), small.all());
}
TEST(Blit, ScalingStaysInsideTheSourceRectangle) {
    std::mt19937 r(2);
    for (int round = 0; round < 500; ++round) {
        Image from(30, 20, 16), to(40, 30, 16);
        const WinRect s = rect(int(r() % 15), int(r() % 10), 1 + int(r() % 15), 1 + int(r() % 10));
        for (int y = 0; y < 20; ++y) for (int x = 0; x < 30; ++x)
            from.set(x, y, x >= s.left && x < s.right && y >= s.top && y < s.bottom ? uint32_t(0x100 + (y - s.top) * 16 + x - s.left) : 0xffff);
        const WinRect d = rect(int(r() % 50) - 10, int(r() % 40) - 10, 1 + int(r() % 60), 1 + int(r() % 40));
        const auto before = to.all();
        blit(to.p, d, from.p, s);
        const auto after = to.all();
        for (int y = 0; y < 30; ++y) for (int x = 0; x < 40; ++x) {
            const size_t i = size_t(y * 40 + x);
            if (x < d.left || x >= d.right || y < d.top || y >= d.bottom) { ASSERT_EQ(after[i], before[i]); continue; }
            ASSERT_NE(after[i], 0xffffu) << "a neighbour of the source rectangle";
            // Order is kept, so that no column or row is swapped.
            if (x > std::max(d.left, 0)) { ASSERT_GE(after[i] & 15, after[i - 1] & 15); }
            if (y > std::max(d.top, 0)) { ASSERT_GE(after[i] >> 4, after[i - 40] >> 4); }
        }
        ASSERT_TRUE(to.padding_intact());
    }
}
TEST(Blit, ScalingWithKeyAndClipping) {
    Image from(4, 1, 16), to(4, 1, 16);
    for (int x = 0; x < 4; ++x) { from.set(x, 0, x % 2 ? 0xf81f : uint32_t(x + 1)); to.set(x, 0, 0x77); }
    blit(to.p, rect(-4, 0, 8, 1), from.p, rect(0, 0, 4, 1), {.source_key = ColorKey{0xf81f, 0xf81f}, .dest_key = {}}); // the right half, doubled
    EXPECT_EQ(to.all(), (std::vector<uint32_t>{3, 3, 0x77, 0x77}));
}
TEST(Blit, EmptyRectanglesDoNothing) {
    Image from(4, 4, 16), to(4, 4, 16);
    noise(from, 1);
    const auto before = to.all();
    blit(to.p, rect(1, 1, 0, 2), from.p, rect(0, 0, 2, 2));
    blit(to.p, WinRect{3, 3, 1, 1}, from.p, rect(0, 0, 2, 2));
    blit(to.p, rect(9, 9, 2, 2), from.p, rect(0, 0, 2, 2));
    EXPECT_EQ(to.all(), before);
}
TEST(Blit, FormatsAreConverted) {
    std::array<uint32_t, 256> palette{};
    palette[1] = 0xff0000; palette[2] = 0x00ff00; palette[3] = 0x0000ff; palette[4] = 0xffffff;
    Image index(5, 1, 8), p565(5, 1, 16), p555(5, 1, 16), full(5, 1, 32), back(5, 1, 8);
    index.p.palette = back.p.palette = palette.data();
    p555.p.rgb555 = true;
    for (int x = 0; x < 5; ++x) index.set(x, 0, uint32_t(x));
    const WinRect all = rect(0, 0, 5, 1);
    blit(p565.p, all, index.p, all);
    EXPECT_EQ(p565.all(), (std::vector<uint32_t>{0, 0xf800, 0x07e0, 0x001f, 0xffff}));
    blit(p555.p, all, p565.p, all);
    EXPECT_EQ(p555.all(), (std::vector<uint32_t>{0, 0x7c00, 0x03e0, 0x001f, 0x7fff}));
    blit(full.p, all, p555.p, all);
    EXPECT_EQ(full.all(), (std::vector<uint32_t>{0, 0xff0000, 0x00ff00, 0x0000ff, 0xffffff}));
    blit(back.p, all, full.p, all);
    EXPECT_EQ(back.all(), index.all());
}
TEST(Blit, RgbSurvivesTheRoundTripThrough16Bit) {
    for (bool rgb555 : {false, true}) {
        Image image(1, 1, 16);
        image.p.rgb555 = rgb555;
        for (uint32_t v = 0; v < (rgb555 ? 0x8000u : 0x10000u); ++v) {
            image.set(0, 0, v);
            write_rgb(image.p, 0, 0, read_rgb(image.p, 0, 0));
            ASSERT_EQ(image.get(0, 0), v);
        }
    }
}
TEST(Fill, IsClippedInEveryDepth) {
    for (int bpp : {8, 16, 24, 32}) {
        Image image(9, 5, bpp, true);
        noise(image, 5);
        auto want = image.all();
        const uint32_t colour = bpp == 8 ? 0x5a : 0x5a5b;
        for (int y = 2; y < 5; ++y) for (int x = 0; x < 4; ++x) want[size_t(y * 9 + x)] = colour;
        fill(image.p, {-3, 2, 4, 50}, colour);
        fill(image.p, {5, 1, 5, 4}, colour);
        EXPECT_EQ(image.all(), want) << bpp;
        EXPECT_TRUE(image.padding_intact()) << bpp;
    }
}
TEST(Monochrome, PixelsShareBytes) {
    const std::array<uint32_t, 2> palette{0, 0xffffff};
    std::array<uint8_t, 4> bits{};
    const Pixels p{.bits = bits.data(), .w = 12, .h = 1, .bpp = 1, .stride = 4, .palette = palette.data()};
    write_rgb(p, 0, 0, 0xffffff); write_rgb(p, 9, 0, 0xffffff);
    EXPECT_EQ(bits[0], 0x80); EXPECT_EQ(bits[1], 0x40);
    write_rgb(p, 0, 0, 0);
    EXPECT_EQ(bits[0], 0);
    EXPECT_EQ(read_rgb(p, 9, 0), 0xffffffu);
}
