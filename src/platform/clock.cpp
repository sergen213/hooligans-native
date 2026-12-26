#include "platform/clock.h"
#include "platform/report.h"
#include <algorithm>
#include <ctime>

namespace hgn::platform {
namespace {
int64_t nanoseconds() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return int64_t(t.tv_sec) * 1'000'000'000 + t.tv_nsec; }
const int64_t g_start = nanoseconds() - 60'000'000'000; // a computer that has run for a minute
int64_t at(int64_t milliseconds) { return g_start + milliseconds * 1'000'000; }
int64_t now() { return (nanoseconds() - g_start) / 1'000'000; }
uint32_t step_of(uint32_t times, uint32_t period) { return period / std::max(times, 1u); } // the original divides by 0
} // namespace

uint32_t get_system_up_time() { return uint32_t(now()); }
double exact_up_time() { return double(nanoseconds() - g_start) / 1e6; }
void sleep_until(uint32_t due) {
    while (!guest::has_exited()) {
        const int64_t start = now(), left = int32_t(due - uint32_t(start));
        if (left <= 0) return;
        const int64_t target = at(start + std::min<int64_t>(left, 50));
        const timespec t{time_t(target / 1'000'000'000), long(target % 1'000'000'000)};
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, nullptr);
    }
}
bool get_local_clock(Clock* clock) {
    if (!clock) return false;
    timespec t;
    clock_gettime(CLOCK_REALTIME, &t);
    tm v;
    localtime_r(&t.tv_sec, &v);
    *clock = {uint16_t(v.tm_year + 1900), uint8_t(v.tm_mon + 1), uint8_t(v.tm_mday), uint8_t(v.tm_wday), uint8_t(v.tm_hour), uint8_t(v.tm_min), uint8_t(v.tm_sec), uint16_t(t.tv_nsec / 1'000'000)};
    return true;
}
void clock_to_stamp(const Clock* c, int32_t* milliseconds, int32_t* date) {
    if (!c) return;
    *milliseconds = ((c->hour * 60 + c->minute) * 60 + c->second) * 1000 + c->millisecond;
    *date = int32_t(uint32_t(c->year) << 16 | uint32_t(c->month) << 8 | c->day);
}

Timer* create_timer(addr function, uint32_t times, uint32_t period) {
    if (g_timer) { report("CreateTimer: there is a timer already"); return nullptr; }
    g_timer.value = allocate(sizeof(Timer));
    Timer* const t = g_timer.get();
    if (!t) return nullptr;
    t->function = function;
    set_timer(t, times, period);
    t->running = false;
    return t;
}
void destroy_timer(Timer* timer) {
    if (!timer || g_timer.get() != timer) { report("DestroyTimer: this is not the timer"); return; }
    release(g_timer);
}
void set_timer(Timer* timer, uint32_t times, uint32_t period) {
    if (!timer) { report("SetTimer: no timer"); return; }
    timer->times = times;
    timer->period = period;
    timer->step = step_of(times, period);
}
void start_timer(Timer* timer) {
    if (!timer || !timer->function) { report("StartTimer: no timer, or it has no function"); return; }
    timer->last = timer->due = 0;
    timer->running = true;
}
void stop_timer(Timer* timer) {
    if (!timer) { report("StopTimer: no timer"); return; }
    timer->running = false;
}
} // namespace hgn::platform
