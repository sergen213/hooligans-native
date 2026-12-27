#include "app/city_view.h"

namespace hgn::app {
void CityView::set_picture(double width, double height) {
    width_ = width;
    height_ = height;
    stay_inside();
}
void CityView::stay_inside() {
    left_ = std::clamp(left_, 0.0, width_ - width_ / zoom_);
    top_ = std::clamp(top_, 0.0, height_ - height_ / zoom_);
}
void CityView::aim_at(double target) {
    target = std::clamp(target, 1.0, kMost);
    if (target == target_) return;
    from_ = zoom_;
    target_ = target;
    passed_ = 0;
}
void CityView::turn(int notches, double scale, bool whole_scale) {
    if (!whole_scale || scale < 1) return aim_at(target_ + notches * kStep);
    aim_at(std::clamp(std::round(target_ * scale) + notches, scale, std::floor(kMost * scale)) / scale);
}
void CityView::glide(double ms, double x, double y) {
    if (!glides()) return;
    passed_ += ms;
    const double rest = std::max(1 - passed_ / kGlide, 0.0), before = zoom_;
    zoom_ = rest > 0 ? target_ + (from_ - target_) * rest * rest : target_;
    left_ += x * width_ * (1 / before - 1 / zoom_);
    top_ += y * height_ * (1 / before - 1 / zoom_);
    stay_inside();
}
void CityView::move(double dx, double dy) {
    left_ += dx;
    top_ += dy;
    stay_inside();
}
void CityView::show(double x, double y) {
    left_ = x - width_ / zoom_ / 2;
    top_ = y - height_ / zoom_ / 2;
    stay_inside();
}
} // namespace hgn::app
