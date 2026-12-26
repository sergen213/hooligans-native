// See docs/input-analysis.md, "Camera".
#include "game/camera.h"
#include "base/resources.h"
#include "play/running.h"
#include <algorithm>

namespace hgn::game {
void install_camera(const Settings& s) {
    base::ScrollField::is_used = s.edge_scroll;
    static int percent;
    percent = std::clamp(s.scroll_speed, 10, 1000);
    if (percent != 100) play::running::scaled_scroll = [](int32_t speed) { return int32_t(scaled_scroll(speed, percent)); };
}
} // namespace hgn::game
