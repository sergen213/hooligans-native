// Rules of the game (Logix.dll): players, things, orders, map, time. Where the rewritten functions sit in the original files.
#include "logic/bindings.h"

namespace hgn::logic {
std::span<const port::Binding> bindings() { return {}; }
} // namespace hgn::logic
