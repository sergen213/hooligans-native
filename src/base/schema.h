#pragma once
// Functions that the compiler of the original made for every class and property alike, in all modules: registration, load and save of
// properties, destructors. One table (schema_table.inc) says where they are and what they differ in.
#include "port/port.h"
#include <vector>

namespace hgn::base {
void add_schema(std::vector<port::Binding>& table);
} // namespace hgn::base
