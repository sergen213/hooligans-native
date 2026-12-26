#pragma once
#include "port/port.h"

namespace hgn::play {
std::span<const port::Binding> bindings();
std::span<const port::Binding> message_bindings();
}
