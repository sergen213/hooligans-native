#pragma once
// Where the game's picture lies in the window, in physical pixels. One mapping for drawing, mouse, controller and warps.
#include <algorithm>
#include <cmath>

namespace hgn::app {
struct Layout {
    double scale = 1, x = 0, y = 0;
    double view_x = 0, view_y = 0, view_w = 800, view_h = 600; // the part of the picture that is shown

    static Layout fit(int win_w, int win_h, int view_x, int view_w, int view_h, bool whole_scale) {
        Layout l;
        l.view_x = view_x; l.view_w = view_w; l.view_h = view_h;
        l.scale = std::min(double(win_w) / view_w, double(win_h) / view_h);
        if (whole_scale && l.scale >= 1) l.scale = std::floor(l.scale);
        l.x = std::round((win_w - view_w * l.scale) / 2);
        l.y = std::round((win_h - view_h * l.scale) / 2);
        return l;
    }
    // Menus, films and loading pictures are 640x480 in the middle of the picture, however large that is. This makes them as large as the
    // window allows and shows as much of the picture around them as fits.
    static Layout page(int win_w, int win_h, int picture_w, int picture_h, bool whole_scale) {
        Layout l;
        l.scale = std::min(win_w / 640.0, win_h / 480.0);
        if (whole_scale && l.scale >= 1) l.scale = std::floor(l.scale);
        l.view_w = std::min(double(picture_w), win_w / l.scale);
        l.view_h = std::min(double(picture_h), win_h / l.scale);
        l.view_x = (picture_w - l.view_w) / 2;
        l.view_y = (picture_h - l.view_h) / 2;
        l.x = std::round((win_w - l.view_w * l.scale) / 2);
        l.y = std::round((win_h - l.view_h * l.scale) / 2);
        return l;
    }
    // The same place of the window, but only a part of the picture in it, which begins at left, top.
    Layout enlarged(double zoom, double left, double top) const {
        Layout l = *this;
        l.scale = scale * zoom;
        l.view_x = view_x + left; l.view_y = view_y + top;
        l.view_w = view_w / zoom; l.view_h = view_h / zoom;
        return l;
    }
    double right() const { return x + view_w * scale; }  // of the window
    double bottom() const { return y + view_h * scale; }
    double guest_x(double px) const { return (px - x) / scale + view_x; }
    double guest_y(double py) const { return (py - y) / scale + view_y; }
    double window_x(double gx) const { return x + (gx - view_x) * scale; }
    double window_y(double gy) const { return y + (gy - view_y) * scale; }
};
} // namespace hgn::app
