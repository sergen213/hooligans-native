#pragma once
// Which part of the game's picture the window shows enlarged. See "Zoom" in docs/input-analysis.md.
#include "app/layout.h"

namespace hgn::app {
// The game scrolls its picture over the map; this part lies anywhere inside of the picture and stays there while the picture is scrolled.
// Only when the picture has come to the border of the map does the part go on to the border of the picture.
class CityView {
public:
    static constexpr double kMost = 3, kStep = 0.25, kGlide = 150; // kGlide: milliseconds

    double zoom() const { return zoom_; }
    bool wants_zoom() const { return zoom_ != 1 || target_ != 1; }
    bool glides() const { return zoom_ != target_; }
    void set_picture(double width, double height);
    // One notch of the wheel. With whole_scale a pixel of the game becomes a whole number of pixels of the window (scale: at zoom 1).
    void turn(int notches, double scale, bool whole_scale);
    void toggle() { aim_at(target_ > 1 ? 1 : 2); }
    void reset() { *this = {}; }
    // The time has passed. What is at (x, y), 0 to 1 across the window's picture, stays there as long as the picture has enough around it.
    void glide(double ms, double x, double y);
    void move(double dx, double dy);              // in pixels of the picture
    void show(double x, double y);                // this pixel of the picture in the middle
    Layout layout(const Layout& whole) const { return whole.enlarged(zoom_, left_, top_); }

private:
    void aim_at(double target);
    void stay_inside();

    double zoom_ = 1, from_ = 1, target_ = 1, passed_ = 0;
    double left_ = 0, top_ = 0, width_ = 800, height_ = 600;
};
} // namespace hgn::app
