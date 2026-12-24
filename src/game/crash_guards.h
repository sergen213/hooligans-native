#pragma once

namespace hgn::game {
// Keeps the original from crashing where it forgets to check for "nothing found". Always on: nothing else changes.
bool install_crash_guards();
} // namespace hgn::game
