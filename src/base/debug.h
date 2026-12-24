#pragma once
// Messages for the file Debug.txt, which the game writes in its debug mode.
#include "port/port.h"
#include <format>
#include <string>

namespace hgn::base {
bool debug_mode();
int debug_level();
void write_debug_text(const std::string& text);   // in every mode
void write_warning_text(const std::string& text);
void write_error_text(const std::string& text);
template <class... A> void debug(std::format_string<A...> format, A&&... args) {
    if (debug_mode()) write_debug_text(std::format(format, std::forward<A>(args)...));
}
struct Object;
std::string name_of(Object* object);              // "address:class", as the messages show an object
} // namespace hgn::base
