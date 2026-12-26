#pragma once
// Time, and the one timer of the game: it tells the main loop when the next step is due.
#include "platform/heap.h"

namespace hgn::platform {
uint32_t get_system_up_time();                    // milliseconds, never goes back
double exact_up_time();                           // the same with fractions
void sleep_until(uint32_t due);                   // on that clock; ends early when the game is told to exit

struct Clock {
    uint16_t year;
    uint8_t month, day, weekday, hour, minute, second; // weekday: 0 is Sunday
    uint16_t millisecond;
};
static_assert(sizeof(Clock) == 10);
bool get_local_clock(Clock*);
void clock_to_stamp(const Clock*, int32_t* milliseconds, int32_t* date); // since midnight; one byte each for month and day

#pragma pack(push, 1)
struct Timer {
    addr function;
    uint32_t times, period;                       // so many calls in so many milliseconds
    uint32_t step;                                // milliseconds between two calls
    uint32_t last, due;
    bool running;
};
#pragma pack(pop)
static_assert(sizeof(Timer) == 0x19);
inline Ptr<Timer> g_timer;

Timer* create_timer(addr function, uint32_t times, uint32_t period); // nullptr when there is one already
void destroy_timer(Timer*);
void set_timer(Timer*, uint32_t times, uint32_t period);
void start_timer(Timer*);                         // the first call is due at once
void stop_timer(Timer*);
} // namespace hgn::platform
