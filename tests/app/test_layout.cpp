// Window pixels <-> game pixels: what the player points at must be what the game is told, at every window size, desktop
// scale and picture shape.
#include "app/layout.h"
#include <gtest/gtest.h>
#include <array>
#include <cmath>

namespace {
using hgn::app::Layout;
struct Size { int w, h; };

constexpr std::array kWindows{Size{800, 600}, Size{1024, 768}, Size{1280, 720}, Size{1280, 800}, Size{1920, 1080}, Size{1920, 1200},
                              Size{2560, 1080}, Size{2560, 1440}, Size{2560, 1600}, Size{3440, 1440}, Size{3840, 1600}, Size{3840, 2160},
                              Size{5120, 1440}, Size{720, 1280}};
constexpr std::array kPictures{Size{640, 480}, Size{800, 600}, Size{1024, 768}, Size{1280, 720}, Size{1152, 720}, Size{1720, 720}, Size{1280, 960}, Size{2096, 590}};
constexpr std::array kDesktopScales{1.0, 1.25, 1.5, 1.75, 2.0};

template <class F> void each_layout(F&& f) {
    for (const Size w : kWindows) for (const Size p : kPictures) for (const bool whole : {false, true})
        f(w, p, Layout::fit(w.w, w.h, 0, p.w, p.h, whole));
}
// The way of a pointer event: logical window units times the desktop's pixel density, then down to the game's pixel.
int game_pixel(double logical, double density, double (Layout::*to)(double) const, const Layout& l) {
    return int(std::floor((l.*to)(double(float(logical)) * density)));
}
} // namespace

TEST(Layout, PictureKeepsItsShapeAndLiesCentredInTheWindow) {
    each_layout([](Size w, Size p, const Layout& l) {
        SCOPED_TRACE(testing::Message() << w.w << "x" << w.h << " picture " << p.w << "x" << p.h);
        const double left = l.window_x(0), right = w.w - l.window_x(p.w), top = l.window_y(0), bottom = w.h - l.window_y(p.h);
        EXPECT_NEAR(left, right, 1.01);
        EXPECT_NEAR(top, bottom, 1.01);
        EXPECT_NEAR((l.window_x(p.w) - l.window_x(0)) / p.w, (l.window_y(p.h) - l.window_y(0)) / p.h, 1e-9);
        EXPECT_GE(left, -0.5);
        EXPECT_GE(top, -0.5);
    });
}

TEST(Layout, EveryGamePixelIsHitByThePointerInItsMiddle) {
    each_layout([](Size w, Size p, const Layout& l) {
        for (const double density : kDesktopScales) {
            SCOPED_TRACE(testing::Message() << w.w << "x" << w.h << " picture " << p.w << "x" << p.h << " at " << density);
            for (int x = 0; x < p.w; x += x < 8 || x > p.w - 9 ? 1 : 7) {
                const int got = game_pixel(l.window_x(x + 0.5) / density, density, &Layout::guest_x, l);
                if (got != x) { ADD_FAILURE() << "column " << x << " became " << got; return; }
            }
            for (int y = 0; y < p.h; y += y < 8 || y > p.h - 9 ? 1 : 7) {
                const int got = game_pixel(l.window_y(y + 0.5) / density, density, &Layout::guest_y, l);
                if (got != y) { ADD_FAILURE() << "row " << y << " became " << got; return; }
            }
        }
    });
}

TEST(Layout, WindowPositionsComeBackWithinOnePixelOfTheGame) {
    each_layout([](Size w, Size p, const Layout& l) {
        for (int px = int(std::ceil(l.window_x(0))); px < l.window_x(p.w); px += 13) {
            const double back = l.window_x(std::floor(l.guest_x(px + 0.5)));
            if (back > px + 0.5 + 1e-6 || back + l.scale < px + 0.5 - 1e-6) { ADD_FAILURE() << w.w << "x" << w.h << " picture " << p.w << ": " << px << " -> " << back; return; }
        }
    });
}

TEST(Layout, WholeScalesNeverMixPixelSizes) {
    each_layout([](Size w, Size p, const Layout&) {
        const Layout l = Layout::fit(w.w, w.h, 0, p.w, p.h, true);
        if (l.scale >= 1) { EXPECT_EQ(l.scale, std::floor(l.scale)) << w.w << "x" << w.h; }
        EXPECT_EQ(l.x, std::floor(l.x));
        EXPECT_EQ(l.y, std::floor(l.y));
    });
}

// A widescreen picture in a window of the same shape has no bars, so the pointer reaches the scroll strips at the edge.
TEST(Layout, PointerReachesAllFourEdges) {
    const Layout l = Layout::fit(3440, 1440, 0, 1720, 720, false);
    EXPECT_EQ(int(std::floor(l.guest_x(0))), 0);
    EXPECT_EQ(int(std::floor(l.guest_y(0))), 0);
    EXPECT_EQ(int(std::floor(l.guest_x(3439))), 1719);
    EXPECT_EQ(int(std::floor(l.guest_y(1439))), 719);
}
