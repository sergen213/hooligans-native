// The interface classes of the game's library: controls, buttons, fonts, sprites, sounds and films in the object tree. Where the
// rewritten functions sit in the original files.
#include "ui/bindings.h"

namespace hgn::ui {
std::span<const port::Binding> bindings() { return {}; }
} // namespace hgn::ui
