// The main loop runs the whole game, drawing included, in steps of a fixed length. Here it waits for the next one.
#include "core/log.h"
#include "game/game.h"
#include "game/state.h"
#include "platform/program.h"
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

// Waits for the next step of the main loop.
uint32_t pace(uint32_t now, uint32_t due, uint32_t step) {
    const bool fast = g_gate.fast;
    if (const int32_t left = int32_t(due - now); !fast && left > 0 && left < 2000) platform::sleep_until(due);
    // Before the time is due no step runs, for example when the loop sets its timer back after a fast part. Such a call must not count.
    if (const uint32_t t = platform::get_system_up_time(); !fast && t < due) return t;
    pass_gate();

    static clock::time_point window = clock::now();
    static int ticks = 0;
    const auto t = clock::now();
    ++ticks;
    if (const double s = std::chrono::duration<double>(t - window).count(); s >= 1) {
        g_ticks = ticks / s;
        log::trace(log::Cat::Timing, "{:.2f} ticks per second, step {} ms", ticks / s, step);
        ticks = 0; window = t;
    }
    return fast ? due : platform::get_system_up_time(); // after a fast part the loop sets its timer to the real clock by itself
}
// The main loop of the original asks for the time without a pause. Called for every timeGetTime.
uint32_t pace_original(uint32_t now) {
    const addr from = caller_address();
    const Module* m = module_at(from);
    static const Module* engine = find_module("xiiigame");
    if (m != engine || !engine) return now;
    const addr at = from - engine->base + engine->preferred;
    if (at < 0x1000d4a0 || at > 0x1000d79c) return now;
    const addr timer = ref<addr>(engine->base + (kTimer - engine->preferred));
    return timer ? pace(now, ref<uint32_t>(timer + 20), ref<uint32_t>(timer + 12)) : now;
}
} // namespace

void install_timing(const Settings&) {
    win32::set_time_hook(&pace_original);
    platform::set_pace(&pace);
}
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
