#pragma once
// The settings file of the game, XIIIHooligans.ini. Names of sections and keys are compared without regard to case.
#include "platform/heap.h"
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hgn::platform {
struct Program {                                  // what the program tells about itself at the start
    port::addr module;
    uint32_t unused1, show;                       // show: how its window appears
    port::Ptr<char> window_class, title, settings; // settings: name of the file, without ending
    int32_t debug_mode;                           // when the file does not tell
};
static_assert(sizeof(Program) == 0x1c);
inline port::Ptr<Program> g_program;

class Settings {
public:
    Settings();                                   // reads the file; it may be missing
    std::optional<std::string> text(std::string_view section, std::string_view key) const; // none: also when it is empty
    std::optional<int> number(std::string_view section, std::string_view key) const;
    std::optional<bool> truth(std::string_view section, std::string_view key) const;
    static bool set(std::string_view section, std::string_view key, std::string_view value); // in the save folder
private:
    size_t find(std::string_view section, std::string_view key, bool& found) const; // the line, or the one where it belongs; npos: no such section
    std::vector<std::string> lines_;
};
} // namespace hgn::platform
