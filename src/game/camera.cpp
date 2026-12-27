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
#include "play/motion.h"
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
bool g_glides = false;                            // people and vehicles, too
double g_begun = 0;                               // the last picture, on the clock of the steps

bool go_to(double part) {                         // true: the picture becomes another one
    const play::Point at{part_of_way(g_whole.x, part), part_of_way(g_whole.y, part)}, by{at.x - g_done.x, at.y - g_done.y};
    g_done = at;
    const bool scrolls = by.x || by.y;
    if (scrolls) play::mission::move_view(play::the_mission(), by.x, by.y);
    return (g_glides && play::motion::set_part(part)) || scrolls;
}
bool go_to_time(double now) {
    const platform::Timer& t = *platform::g_timer;
    return go_to(std::clamp((now - t.last) / std::max(t.step, 1u), 0.0, 1.0));
}
bool something_moves() {
    g_whole = std::exchange(play::mission::way.left, {});
    g_done = {};
    const auto* const engine = play::engine();
    if (!play::the_mission() || engine->level.get() != play::the_mission()) return false;
    const bool glides = g_glides && play::motion::begin_step();
    if (!g_whole.x && !g_whole.y && !glides) return false;
    if (engine->next_level || !plays_freely() || !platform::host().wait_until_taken({})) {
        go_to(1);
        return false;
    }
    g_begun = platform::exact_up_time();
    go_to_time(g_begun);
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
    for (double now = g_begun;;) {
        std::this_thread::sleep_for(wait(std::min(latest, now + kShortest)));
        now = platform::exact_up_time();
        if (now >= latest || guest::has_exited()) {
            go_to(1);
            return false;
        }
        if (!go_to_time(now)) continue;           // who walks slowly is still on the same pixel
        g_begun = now;
        return true;
    }
}
void install_more_pictures() { base::between_steps = {&something_moves, &platform::show_screen, &wait_for_picture, &platform::tell_new_regions}; }
} // namespace
void install_smooth_scroll() {
    play::mission::way.in_parts = true;
    install_more_pictures();
}
void install_smooth_movement() {
    g_glides = true;
    install_more_pictures();
}
void install_camera(const Settings& s) {
    base::ScrollField::is_used = s.edge_scroll;
    static int percent;
    percent = std::clamp(s.scroll_speed, 10, 1000);
    if (percent != 100) play::running::scaled_scroll = [](int32_t speed) { return int32_t(scaled_scroll(speed, percent)); };
}
} // namespace hgn::game
