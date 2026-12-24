// The engine's main loop (XIIIGame 0x1000d4a0) compares timeGetTime with the next tick in a busy loop and runs the
// whole game, drawing included, in that tick. Waiting here instead of spinning changes nothing the game can see.
#include "core/log.h"
#include "game/game.h"
#include "runtime/guest.h"
#include "win32/pacing.h"
#include <atomic>
#include <chrono>

namespace hgn::game {
using namespace guest;
namespace {
constexpr addr kTimer = 0x10047de4;                 // tTimer*: function, frequency, period, step, last, next due, running
std::atomic<double> g_ticks{0}, g_tick_ms{0};
addr g_tick = 0;                                    // the game's callback, replaced by ours while a timer exists

using clock = std::chrono::steady_clock;
// Called for every timeGetTime. In the main loop the caller's next tick is known, so sleep until then.
uint32_t pace(uint32_t now) {
    const addr from = caller_address();
    const Module* m = module_at(from);
    static const Module* engine = find_module("xiiigame");
    if (m != engine || !engine) return now;
    const addr at = from - engine->base + engine->preferred;
    if (at < 0x1000d4a0 || at > 0x1000d79c) return now;
    const addr timer = ref<addr>(engine->base + (kTimer - engine->preferred));
    if (!timer) return now;
    const uint32_t due = ref<uint32_t>(timer + 20);
    if (const int32_t left = int32_t(due - now); left > 0 && left < 2000) win32::sleep_until_ms(due);

    static clock::time_point window = clock::now(), tick_start{};
    static int ticks = 0;
    const auto t = clock::now();
    ++ticks;
    tick_start = t;
    if (const double s = std::chrono::duration<double>(t - window).count(); s >= 1) {
        g_ticks = ticks / s;
        log::trace(log::Cat::Timing, "{:.2f} ticks per second, step {} ms", ticks / s, ref<uint32_t>(timer + 12));
        ticks = 0; window = t;
    }
    return win32::clock_ms();
}
} // namespace

void install_timing(const Settings&) { win32::set_time_hook(&pace); }
Rates rates() { return {g_ticks, g_tick_ms}; }
} // namespace hgn::game
