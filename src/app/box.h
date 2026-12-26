#pragma once
// The rectangle around people, drawn by the window so that it follows the mouse at the rate of the screen.
#include <algorithm>
#include <array>
#include <cmath>
#include "app/layout.h"
#include "renderer/canvas.h"

namespace hgn::app {
// Four lines in window pixels, as thick as a pixel of the game. `from` is the pixel of the picture where the rectangle began, `to` the
// pointer, also between two pixels. Like the original, nothing is drawn while both are in the same column or row.
inline std::array<RectF, 4> box_lines(const Layout& l, int from_x, int from_y, double to_x, double to_y) {
    if (int(std::floor(to_x)) == from_x || int(std::floor(to_y)) == from_y) return {};
    const double thick = std::max(1.0, std::round(l.scale));
    struct Span { double start, end; };
    const auto span = [&](double from, double to, double (Layout::*window)(double) const) {
        // The pixel where it began belongs to the rectangle only when the mouse is right of it or below it.
        Span s = to > from ? Span{from, to + 0.5} : Span{to - 0.5, from};
        s = {std::round((l.*window)(s.start)), std::round((l.*window)(s.end))};
        return Span{std::min(s.start, s.end - thick), s.end};
    };
    const Span h = span(from_x, to_x, &Layout::window_x), v = span(from_y, to_y, &Layout::window_y);
    const auto line = [&](double left, double top, double right, double bottom) { // only on the picture: the start may be scrolled away
        left = std::max(left, l.x); top = std::max(top, l.y);
        right = std::min(right, l.x + l.view_w * l.scale); bottom = std::min(bottom, l.y + l.view_h * l.scale);
        return right > left && bottom > top ? RectF{float(left), float(top), float(right - left), float(bottom - top)} : RectF{};
    };
    return {line(h.start, v.start, h.end, v.start + thick), line(h.start, v.end - thick, h.end, v.end),
            line(h.start, v.start, h.start + thick, v.end), line(h.end - thick, v.start, h.end, v.end)};
}
} // namespace hgn::app
