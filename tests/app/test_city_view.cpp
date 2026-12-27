// The enlarged city: what the pointer hits must be what is drawn there, and every corner of the picture can be shown.
#include "app/city_view.h"
#include <gtest/gtest.h>
#include <array>
#include <cmath>

namespace {
using hgn::app::CityView;
using hgn::app::Layout;
struct Size { int w, h; };
constexpr std::array kWindows{Size{800, 600}, Size{1024, 768}, Size{1280, 720}, Size{1280, 800}, Size{1920, 1080}, Size{1920, 1200},
                              Size{2560, 1080}, Size{2560, 1440}, Size{2560, 1600}, Size{3440, 1440}, Size{3840, 1600}, Size{3840, 2160},
                              Size{5120, 1440}, Size{720, 1280}};
constexpr std::array kPictures{Size{640, 480}, Size{800, 600}, Size{1024, 768}, Size{1280, 720}, Size{1152, 720}, Size{1720, 720}, Size{1280, 960}, Size{2096, 590}, Size{1706, 960}};

CityView at_zoom(double zoom, double x, double y, Size picture) { // the glide is over; (x, y): from 0 to 1 across the picture
    CityView v;
    v.set_picture(picture.w, picture.h);
    v.turn(int(std::lround((zoom - 1) / CityView::kStep)), 1, false);
    v.glide(CityView::kGlide, 0.5, 0.5);
    v.show(x * picture.w, y * picture.h);
    return v;
}
} // namespace

TEST(CityView, WindowAndPictureAgreeAtEveryZoomAndPlace) {
    for (const Size w : kWindows) for (const Size p : kPictures) for (const bool whole : {false, true}) for (const double zoom : {1.0, 1.25, 1.5, 2.0, 3.0}) for (const double x : {0.0, 0.37, 1.0}) {
        SCOPED_TRACE(testing::Message() << w.w << "x" << w.h << " picture " << p.w << "x" << p.h << " zoom " << zoom << " at " << x);
        const Layout base = Layout::fit(w.w, w.h, 0, p.w, p.h, whole), l = at_zoom(zoom, x, 1 - x, p).layout(base);
        // The part fills the place of the whole picture exactly and does not leave it.
        EXPECT_NEAR(l.right(), base.right(), 1e-6);
        EXPECT_NEAR(l.bottom(), base.bottom(), 1e-6);
        EXPECT_GE(l.view_x, 0); EXPECT_GE(l.view_y, 0);
        EXPECT_LE(l.view_x + l.view_w, p.w + 1e-9); EXPECT_LE(l.view_y + l.view_h, p.h + 1e-9);
        if (x == 0) { EXPECT_EQ(l.view_x, 0); EXPECT_NEAR(l.view_y + l.view_h, p.h, 1e-9); }
        if (x == 1) { EXPECT_NEAR(l.view_x + l.view_w, p.w, 1e-9); EXPECT_EQ(l.view_y, 0); }
        // Every pixel of the game that is in sight is hit by the pointer in its middle.
        for (int gx = int(std::ceil(l.view_x)); gx + 1 <= l.view_x + l.view_w; gx += 3) if (int(std::floor(l.guest_x(l.window_x(gx + 0.5)))) != gx) { ADD_FAILURE() << "column " << gx; break; }
        for (int gy = int(std::ceil(l.view_y)); gy + 1 <= l.view_y + l.view_h; gy += 3) if (int(std::floor(l.guest_y(l.window_y(gy + 0.5)))) != gy) { ADD_FAILURE() << "row " << gy; break; }
        // Every pixel of the window shows a pixel of the picture and comes back to itself.
        for (int px = int(std::ceil(l.x)); px + 0.5 < l.right(); px += 7) if (std::abs(l.window_x(l.guest_x(px + 0.5)) - px - 0.5) > 1e-6) { ADD_FAILURE() << "window column " << px; break; }
    }
}

TEST(CityView, AtZoomOneNothingIsDifferent) {
    const Layout base = Layout::fit(2560, 1440, 0, 1706, 960, false), l = at_zoom(1, 0.9, 0.1, {1706, 960}).layout(base);
    EXPECT_EQ(l.scale, base.scale);
    EXPECT_EQ(l.x, base.x); EXPECT_EQ(l.y, base.y);
    EXPECT_EQ(l.view_x, base.view_x); EXPECT_EQ(l.view_y, base.view_y);
    EXPECT_EQ(l.view_w, base.view_w); EXPECT_EQ(l.view_h, base.view_h);
}

TEST(CityView, WhatIsUnderThePointerStaysThereWhileItGlides) {
    const Layout base = Layout::fit(1920, 1080, 0, 1706, 960, false);
    for (const double at : {0.0, 0.21, 0.5, 0.93, 1.0}) {
        CityView v;
        v.set_picture(1706, 960);
        const double px = base.x + at * (base.right() - base.x), py = base.y + (1 - at) * (base.bottom() - base.y);
        const double x = base.guest_x(px), y = base.guest_y(py);
        v.turn(1, base.scale, false);
        int pictures = 0;
        for (; pictures < 100 && (v.glides() || pictures < 40); ++pictures) {
            if (pictures == 5) v.turn(3, base.scale, false); // more notches before the first has ended
            v.glide(7, at, 1 - at);
            EXPECT_NEAR(v.layout(base).guest_x(px), x, 1e-6);
            EXPECT_NEAR(v.layout(base).guest_y(py), y, 1e-6);
        }
        EXPECT_EQ(v.zoom(), 2);
    }
}

TEST(CityView, StaysBetweenOneAndThree) {
    CityView v;
    v.set_picture(800, 600);
    v.turn(-1, 1, false);
    EXPECT_FALSE(v.wants_zoom());                     // at 1 the wheel does nothing downwards
    v.turn(50, 1, false);
    EXPECT_TRUE(v.wants_zoom());
    v.glide(1000, 0.5, 0.5);
    EXPECT_EQ(v.zoom(), 3);
    v.turn(-50, 1, false);
    double last = 3;
    while (v.glides()) {
        v.glide(10, 1, 1);
        EXPECT_LE(v.zoom(), last);
        last = v.zoom();
    }
    EXPECT_EQ(v.zoom(), 1);                           // exactly, so that the picture is the usual one again
    EXPECT_FALSE(v.wants_zoom());
}

TEST(CityView, WholeScalesStayWhole) {
    for (const double scale : {1.0, 2.0, 3.0}) {
        CityView v;
        v.set_picture(800, 600);
        for (int i = 0; i < 12; ++i) {
            v.turn(i < 7 ? 1 : -1, scale, true);
            v.glide(1000, 0.5, 0.5);
            EXPECT_NEAR(v.zoom() * scale, std::round(v.zoom() * scale), 1e-9);
            EXPECT_GE(v.zoom(), 1);
            EXPECT_LE(v.zoom(), 3);
        }
    }
}

TEST(CityView, TheControllerSwitchesBetweenOneAndTwo) {
    CityView v;
    v.set_picture(800, 600);
    v.toggle();
    v.glide(1000, 0.5, 0.5);
    EXPECT_EQ(v.zoom(), 2);
    v.toggle();
    v.glide(1000, 0.5, 0.5);
    EXPECT_EQ(v.zoom(), 1);
}

TEST(CityView, GoesOnToEachBorderOfThePictureAndStopsThere) {
    CityView v = at_zoom(2, 0.5, 0.5, {1000, 600});
    const Layout base = Layout::fit(1000, 600, 0, 1000, 600, false);
    EXPECT_EQ(v.layout(base).view_x, 250);
    v.move(10, 0);
    EXPECT_EQ(v.layout(base).view_x, 260);
    v.move(5000, 5000);
    EXPECT_EQ(v.layout(base).view_x, 500);
    EXPECT_EQ(v.layout(base).view_y, 300);
    v.move(-5000, -5000);
    EXPECT_EQ(v.layout(base).view_x, 0);
    EXPECT_EQ(v.layout(base).view_y, 0);
}
