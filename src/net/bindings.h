#pragma once
#include "port/port.h"

namespace hgn::net {
std::span<const port::Binding> bindings();
}
