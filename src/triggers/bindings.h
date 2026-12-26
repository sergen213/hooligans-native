#pragma once
#include "port/port.h"

namespace hgn::triggers {
std::span<const port::Binding> bindings();
void open_editor_lists();                         // part of the start code of Logix.dll
}
