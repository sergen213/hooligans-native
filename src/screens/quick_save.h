#pragma once
// F5 saves the running mission, F9 loads it again, and every few minutes the game saves by itself. Not in the original. The files are ordinary
// saves of the present player (docs/save-compatibility.md).
#include <cstdint>

namespace hgn::screens::quick_save {
void install(bool keys, int autosave_minutes);    // false and 0: everything as in the original

// step: of the mission since its start or since loading. It stays while the mission waits for something, at the start also at 0. every: 0 is never.
constexpr bool autosave_is_due(int32_t step, int32_t last, int32_t every) { return every > 0 && step > 0 && step != last && step % every == 0; }
} // namespace hgn::screens::quick_save
