// See docs/input-analysis.md, "Camera".
#include "game/camera.h"
#include "base/engine.h"
#include "base/resources.h"
#include "game/game.h"
#include "platform/clock.h"
#include "platform/host.h"
#include "platform/input.h"
#include "platform/screen.h"
#include "play/game.h"
#include "play/running.h"
#include "play/world.h"
#include "runtime/guest.h"
#include <algorithm>
#include <chrono>
#include <thread>
#include <utility>

namespace hgn::game {
namespace {
constexpr double kShortest = 4;                   // milliseconds between two pictures when no screen sets the pace
play::Point g_whole{}, g_done{};                  // of the way of this step
double g_begun = 0;                               // the last picture, on the clock of the steps

void go_to(double part) {
    const play::Point at{part_of_way(g_whole.x, part), part_of_way(g_whole.y, part)}, by{at.x - g_done.x, at.y - g_done.y};
    g_done = at;
    if (by.x || by.y) play::mission::move_view(play::the_mission(), by.x, by.y);
}
void begin_picture(double now) {
    g_begun = now;
    const platform::Timer& t = *platform::g_timer;
    go_to(std::clamp((now - t.last) / std::max(t.step, 1u), 0.0, 1.0));
}
bool scrolls() {
    g_whole = std::exchange(play::mission::way.left, {});
    g_done = {};
    const auto* const engine = play::engine();
    if ((!g_whole.x && !g_whole.y) || !play::the_mission() || engine->level.get() != play::the_mission()) return false;
    if (engine->next_level || !plays_freely() || !platform::host().wait_until_taken({})) {
        go_to(1);
        return false;
    }
    begin_picture(platform::exact_up_time());
    return true;
}
bool wait_for_picture() {
    const platform::Timer& t = *platform::g_timer;
    const double latest = t.due - (platform::exact_up_time() - g_begun); // this one would take as long as the last one, and the next step must not wait
    const auto wait = [&](double until) {
        const double left = until - platform::exact_up_time();
        return std::chrono::microseconds(std::max<int64_t>(int64_t(left * 1000), 0));
    };
    platform::host().wait_until_taken(wait(latest));
    std::this_thread::sleep_for(wait(std::min(latest, g_begun + kShortest)));
    const double now = platform::exact_up_time();
    if (now >= latest || guest::has_exited()) {
        go_to(1);
        return false;
    }
    begin_picture(now);
    return true;
}
} // namespace
void install_smooth_scroll() {
    play::mission::way.in_parts = true;
    base::between_steps = {&scrolls, &platform::show_screen, &wait_for_picture, &platform::tell_new_regions};
}
void install_camera(const Settings& s) {
    base::ScrollField::is_used = s.edge_scroll;
    static int percent;
    percent = std::clamp(s.scroll_speed, 10, 1000);
    if (percent != 100) play::running::scaled_scroll = [](int32_t speed) { return int32_t(scaled_scroll(speed, percent)); };
}
} // namespace hgn::game
