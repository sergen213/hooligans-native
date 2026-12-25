#pragma once
// The life of the program: it starts, runs one step after the other, and ends.
#include "platform/clock.h"
#include "platform/settings.h"
#include <functional>

namespace hgn::platform {
struct Information {                              // what the program tells before its start
    uint32_t bytes;
    char signature[4];                            // "XIII"
    uint32_t version, unused1;
    addr may_exit;                                // bool (*)(): asked before the program ends
    addr unused2, unused3;
    addr shown_again;                             // void (*)(): the player has come back from another program
};
static_assert(sizeof(Information) == 0x20);
enum class Result : int32_t { Success = 0, NoStart = 4, NoWindow = 7, Aborted = 13 };

// Waits until the next step is due and returns the time. A script may stop the game there, or let it run fast.
using Pace = uint32_t (*)(uint32_t now, uint32_t due, uint32_t step);
void set_pace(Pace);

void inform(Information*);
Result initialize(Program*, addr start, addr end); // bool start(), void end(): of the program
Result run();                                     // until the program ends
void handle_messages();                           // the program calls this once in each step
void exit_program();                              // when may_exit allows it. Does not return then
void error_message(const char* text);             // tells the player and ends the program

// Instead of XIIIGame.dll, which is not loaded then. Before the modules that use it.
void provide_exports();
} // namespace hgn::platform
