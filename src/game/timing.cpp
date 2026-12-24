// The engine's main loop (XIIIGame 0x1000d4a0) compares timeGetTime with the next tick in a busy loop and runs the
// whole game, drawing included, in that tick. Waiting here instead of spinning changes nothing the game can see.
#include "core/log.h"
#include "game/game.h"
#include "game/state.h"
#include "runtime/guest.h"
#include "win32/pacing.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <mutex>

namespace hgn::game {
using namespace guest;
namespace {
constexpr addr kTimer = 0x10047de4;                 // tTimer*: function, frequency, period, step, last, next due, running
std::atomic<double> g_ticks{0}, g_tick_ms{0};

using clock = std::chrono::steady_clock;

struct Gate {
    std::mutex mutex;
    std::condition_variable changed;
    std::atomic<bool> used{false}, fast{false};
    int allowed = -1;                               // steps until the next stop; -1 = no stop
    int stop_frame = -1;
    bool stopped = false;
    std::atomic<bool> paused{false};
} g_gate;
// Before every step, on the game's thread.
void pass_gate() {
    if (g_gate.paused) {
        std::unique_lock l(g_gate.mutex);
        while (g_gate.paused && !has_exited()) g_gate.changed.wait_for(l, std::chrono::milliseconds(20));
    }
    if (!g_gate.used) return;
    std::unique_lock l(g_gate.mutex);
    for (;;) { // the stop may be moved to this very step while the game stands here
        if (g_gate.stop_frame >= 0)
            if (const GameState s = read_state(); s.in_mission && s.frame >= g_gate.stop_frame) { g_gate.allowed = 0; g_gate.stop_frame = -1; }
        if (g_gate.allowed != 0 || has_exited()) break;
        g_gate.stopped = true;
        g_gate.changed.notify_all();
        g_gate.changed.wait_for(l, std::chrono::milliseconds(20));
    }
    g_gate.stopped = false;
    if (g_gate.allowed > 0) --g_gate.allowed;
}
bool wait_stopped(std::unique_lock<std::mutex>& l, int seconds) {
    g_gate.changed.wait_for(l, std::chrono::seconds(seconds), [] { return has_exited() || (g_gate.stopped && g_gate.allowed == 0); });
    return g_gate.stopped && g_gate.allowed == 0;
}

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
    const bool fast = g_gate.fast;
    if (const int32_t left = int32_t(due - now); !fast && left > 0 && left < 2000) win32::sleep_until_ms(due);
    // Before the time is due the engine runs no step, for example when it sets its timer back after a fast part. Such a call must not count.
    if (const uint32_t t = win32::clock_ms(); !fast && t < due) return t;
    pass_gate();

    static clock::time_point window = clock::now();
    static int ticks = 0;
    const auto t = clock::now();
    ++ticks;
    if (const double s = std::chrono::duration<double>(t - window).count(); s >= 1) {
        g_ticks = ticks / s;
        log::trace(log::Cat::Timing, "{:.2f} ticks per second, step {} ms", ticks / s, ref<uint32_t>(timer + 12));
        ticks = 0; window = t;
    }
    return fast ? due : win32::clock_ms(); // after a fast part the engine sets its timer to the real clock by itself
}
} // namespace

void install_timing(const Settings&) { win32::set_time_hook(&pace); }
bool stop_at(int frame, int seconds) {
    std::unique_lock l(g_gate.mutex);
    g_gate.used = true;
    g_gate.stop_frame = frame; g_gate.allowed = -1; g_gate.stopped = false;
    g_gate.changed.notify_all();
    return wait_stopped(l, seconds) && read_state().frame == frame;
}
bool advance(int steps, int seconds) {
    std::unique_lock l(g_gate.mutex);
    if (!g_gate.stopped || steps <= 0) return false;
    g_gate.allowed = steps; g_gate.stopped = false;
    g_gate.changed.notify_all();
    return wait_stopped(l, seconds);
}
void run_free() {
    std::lock_guard l(g_gate.mutex);
    g_gate.used = false; g_gate.allowed = -1; g_gate.stop_frame = -1; g_gate.stopped = false;
    g_gate.changed.notify_all();
}
void set_paused(bool on) { g_gate.paused = on; g_gate.changed.notify_all(); }
void set_fast(bool on) { g_gate.fast = on; }
Rates rates() { return {g_ticks, g_tick_ms}; }
} // namespace hgn::game
