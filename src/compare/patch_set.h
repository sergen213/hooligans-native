#pragma once
// Several changes that only make sense together: either every place holds the verified code and all are written, or none.
#include "core/log.h"
#include "compare/machine.h"
#include <algorithm>
#include <initializer_list>
#include <string_view>
#include <vector>

namespace hgn::game {
struct Site {
    std::string_view module;
    guest::addr at;                                   // as a disassembler shows it, at the module's preferred base
    std::vector<uint8_t> expected, bytes;             // bytes empty = only check
};

inline guest::addr mapped(std::string_view module, guest::addr at) {
    const guest::Module* m = guest::find_module(module);
    return m ? m->base + (at - m->preferred) : 0;
}
inline bool apply(std::string_view what, std::initializer_list<Site> sites) {
    // XIIIGame.dll is only there when the game runs without our functions.
    const auto gone = [](const Site& s) { return s.module == "xiiigame" && !guest::find_module(s.module); };
    for (const Site& s : sites) {
        if (gone(s)) continue;
        const guest::addr a = mapped(s.module, s.at);
        if (a && std::ranges::equal(s.expected, std::span(guest::ptr<uint8_t>(a), s.expected.size()))) continue;
        log::error(log::Cat::Compat, "{} left unchanged: {} at {:#x} is not the verified build", what, s.module, s.at);
        return false;
    }
    for (const Site& s : sites) if (!s.bytes.empty() && !gone(s)) guest::patch(mapped(s.module, s.at), s.expected, s.bytes);
    return true;
}
} // namespace hgn::game
