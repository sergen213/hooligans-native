#pragma once
#include "port/port.h"
#include <functional>

namespace hgn::net {
// Gives the program the functions it imports from XIIIConnection.dll, so that the file is not needed. Call it before the program is
// loaded, and not together with the file. `post` runs a task on the thread of the game's window, in the order of its messages.
void provide_exports(std::function<void(std::function<void()>)> post);
} // namespace hgn::net
