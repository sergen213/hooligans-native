// Network games (XIIIConnection.dll). Where the rewritten functions sit in the original files.
#include "net/bindings.h"

namespace hgn::net {
std::span<const port::Binding> bindings() { return {}; }
} // namespace hgn::net
