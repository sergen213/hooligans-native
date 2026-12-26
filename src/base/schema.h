#pragma once
// Functions that the compiler of the original made for every class and property alike, in all modules: registration, load and save of
// properties, destructors. One table (schema_table.inc) says where they are and what they differ in.
#include "port/port.h"
#include <string_view>
#include <vector>

namespace hgn::base {
struct Library;
port::addr text_of_module(const Library&, std::string_view text); // where the original program has this text
void add_schema(std::vector<port::Binding>& table);
void register_all(const Library&);                // what the start code of the original does; for a module that we build ourselves (src/image)
} // namespace hgn::base
