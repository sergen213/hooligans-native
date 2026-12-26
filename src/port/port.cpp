#include "port/port.h"
#include "core/log.h"
#include "runtime/internal.h"
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace hgn::port {
using namespace guest;
namespace {
thread_local double t_float = 0;                           // result of the function that has just ended
void (*g_machine_float)(double) = nullptr;                 // where 32-bit code expects it
double (*g_take_machine_float)() = nullptr;
std::unordered_map<std::string_view, std::unordered_map<addr, addr>> g_provided; // by module and old address
std::unordered_set<const char*> g_provided_names;
const std::unordered_map<addr, addr>* provided(const char* module) {
    const auto it = module ? g_provided.find(module) : g_provided.end();
    return it == g_provided.end() ? nullptr : &it->second;
}
} // namespace

namespace detail {
void return_float(double v) { if (g_machine_float) g_machine_float(v); else t_float = v; }
uint32_t stack_bytes(const Binding& b) { return b.convention == Convention::Cdecl ? 0u : b.slots * 4u; }
}
void set_machine_float(void (*give)(double), double (*take)()) { g_machine_float = give; g_take_machine_float = take; }

Answer invoke(addr function, uint32_t ecx, std::span<const uint32_t> args, bool is_float) {
    Answer a;
    const uint64_t r = thiscall64(function, ecx, args);
    if (is_float) a.st0 = g_take_machine_float ? g_take_machine_float() : t_float;
    a.eax = uint32_t(r);
    a.edx = uint32_t(r >> 32);
    return a;
}
addr push_stack(uint32_t bytes) { return stack_top() -= bytes; }
void pop_stack(uint32_t bytes) { stack_top() += bytes; }

void provide(std::span<const Binding> table) {
    for (const Binding& b : table) {
        const addr thunk = make_thunk(b.name, b.run, detail::stack_bytes(b));
        g_provided[b.module][b.at] = thunk;
        export_symbol(b.module, b.name, thunk);
        if (!b.library) g_provided_names.insert(b.name);
    }
}
bool is_provided(const char* module) { return provided(module); }
bool is_provided_name(const char* name) { return g_provided_names.contains(name); }
addr place(const char* module, addr at) {
    if (!module) return at;
    if (const auto* const functions = provided(module)) {
        const auto it = functions->find(at);
        return it == functions->end() ? 0 : it->second;
    }
    const Module* const m = find_module(module);
    return m ? m->base + (at - m->preferred) : 0;
}
void install(std::span<const Binding> table) {
    for (const Binding& b : table) {
        if (provided(b.module)) continue;                  // functions inside of a module that others only use by name
        const addr where = place(b.module, b.at);
        if (!where) log::error(log::Cat::Compat, "{}: there is no module {}", b.name, b.module ? b.module : "-");
        else if (!set_function(where, b.name, b.run, detail::stack_bytes(b))) log::error(log::Cat::Compat, "{}: {:#x} is bound twice", b.name, b.at);
    }
}
} // namespace hgn::port
