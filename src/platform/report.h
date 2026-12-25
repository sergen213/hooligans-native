#pragma once
// The debug file of the game, Debug.txt. The settings file turns it on, or the program itself. It also tells why a function did nothing.
#include "platform/heap.h"
#include <format>
#include <string>
#include <string_view>

namespace hgn::platform {
enum class DebugMode : int32_t { Off, Overwrite, Append };
void open_debug_file(DebugMode standard);         // when the settings do not tell
void close_debug_file();
void write_debug(std::string_view text);
bool debug_file_open();
template <class... A> void report(std::format_string<A...> format, A&&... args) {
    if (debug_file_open()) write_debug(std::format(format, std::forward<A>(args)...) + "\n");
}

DebugMode get_debug_mode();
int32_t get_debug_level();                        // 0 to 4: how much the program writes
void debug_message(const char* text);
} // namespace hgn::platform
