// The parts of the game by name: each module of the original has its own range of addresses, and functions that other modules use have names.
#include "core/log.h"
#include "runtime/internal.h"
#include <algorithm>
#include <cctype>
#include <deque>
#include <format>
#include <map>

namespace hgn::guest {
namespace {
struct ExportKey { std::string dll, name; auto operator<=>(const ExportKey&) const = default; };
std::map<ExportKey, addr> g_exports;
std::deque<Module> g_modules; // stable addresses; the program is first
std::vector<std::pair<addr, addr>> g_entries;

std::string norm(std::string_view dll) {
    std::string s(dll);
    std::ranges::transform(s, s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (s.ends_with(".dll")) s.resize(s.size() - 4);
    return s;
}
std::string ordinal_name(uint32_t o) { return "#" + std::to_string(o); }
} // namespace

void export_symbol(std::string_view dll, std::string_view name, addr thunk) { g_exports[{norm(dll), std::string(name)}] = thunk; }
void export_ordinal(std::string_view dll, uint32_t o, addr thunk) { g_exports[{norm(dll), ordinal_name(o)}] = thunk; }
addr find_export(std::string_view dll, std::string_view name) {
    auto it = g_exports.find({norm(dll), std::string(name)});
    // Names from C++ tell the types as well ("?GetRed@@YAII@Z"). None of ours exists twice with different types.
    if (it == g_exports.end() && name.starts_with('?')) it = g_exports.find({norm(dll), std::string(name.substr(1, name.find("@@") - 1))});
    return it == g_exports.end() ? 0 : it->second;
}
bool has_module(std::string_view dll) {
    const auto n = norm(dll);
    const auto it = g_exports.lower_bound({n, ""});
    return it != g_exports.end() && it->first.dll == n;
}
const Module* find_module(std::string_view name) {
    if (name.empty()) return g_modules.empty() ? nullptr : &g_modules.front();
    const auto n = norm(name);
    for (const auto& m : g_modules) if (m.name == n || m.name + ".exe" == n) return &m;
    return nullptr;
}
const Module* module_at(addr a) {
    for (const auto& m : g_modules) if (a >= m.base && a < m.base + m.size) return &m;
    return nullptr;
}
// Addresses are printed at the module's preferred base, as a disassembler shows them.
std::string describe(addr a) {
    const Module* m = module_at(a);
    return m ? std::format("{}:{:#x}", m->name, a - m->base + m->preferred) : std::format("{:#x}", a);
}

void add_module(Module m, bool is_program) {
    if (is_program) { g_modules.push_front(std::move(m)); return; }
    if (m.entry) g_entries.emplace_back(m.base, m.entry);
    g_modules.push_back(std::move(m));
}
const std::vector<std::pair<addr, addr>>& module_entries() { return g_entries; }
} // namespace hgn::guest
