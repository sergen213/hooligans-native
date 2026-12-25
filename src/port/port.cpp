#include "port/port.h"
#include "core/log.h"
#include "port/journal.h"
#include "runtime/internal.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace hgn::port {
namespace {
using namespace guest;
struct Entry {
    std::array<char, 96> name;                             // first: Call::name points here
    Binding binding;
    addr where = 0;
    std::array<uint8_t, 5> original{}, jump{};
    uint32_t running = 0;                                  // how often the original is on the stack
    uint64_t calls = 0, compared = 0, outside = 0, foreign = 0, different = 0;
    std::string first_outside;
    uint64_t answers = 0, yes = 0, no = 0;                 // only without a declared result: runs of the original, and al after them
    // The original may return a bool that the C++ function does not know about. Garbage would not always be 0 or 1.
    bool looks_like_bool() const { return answers >= 2 && yes && yes + no == answers; }
};
std::deque<Entry> g_entries;                               // stable addresses
std::unordered_set<addr> g_bound;
std::unordered_set<const char*> g_names;                   // Call::name of our own entries
enum class Phase : uint8_t { None, Original, Native };
Phase g_phase = Phase::None;                               // only the thread that checks changes it
std::atomic<Thread*> g_checking{nullptr};
struct Comparison {
    const char* outside = nullptr;                         // host call of the original that ended it
    const char* extra = nullptr;                           // host call of the C++ function, although the original made none
};
Comparison* g_comparison = nullptr;

Entry& entry_of(const Call& c) { return *reinterpret_cast<Entry*>(const_cast<char*>(c.name)); }

// Host calls that change nothing but guest memory and the heap, which a comparison restores.
bool harmless(std::string_view name) {
    static constexpr std::string_view kNames[] = {"EnterCriticalSection", "LeaveCriticalSection", "HeapAlloc", "HeapFree", "HeapReAlloc", "HeapSize", "GetLastError",
        "SetLastError", "TlsGetValue", "TlsSetValue", "GetCurrentThreadId", "InterlockedIncrement", "InterlockedDecrement", "InterlockedExchange", "GetACP", "GetOEMCP", "GetCPInfo"};
    return std::ranges::find(kNames, name) != std::end(kNames);
}
// A function may begin with a jump of its own, but that stays inside the module. Hooks and patches jump to our code.
bool changed(addr where) {
    if (ref<uint8_t>(where) != 0xe9) return false;
    return module_at(where + 5 + ref<uint32_t>(where + 1)) != module_at(where);
}
void on_host_call(const char* name) {
    if (g_checking.load(std::memory_order_relaxed) != current() || g_phase == Phase::None || harmless(name) || g_names.contains(name)) return;
    if (g_phase == Phase::Native) {
        if (!g_comparison->extra) g_comparison->extra = name;
        return;
    }
    g_comparison->outside = name;                          // before the call: it may write to guest memory from the kernel, and it cannot be undone
    Journal::stop();
    g_phase = Phase::None;
    g_checking = nullptr;                                  // the function goes on, perhaps to the end of the game; what it calls can be compared
}

Answer run_original(Entry& e, const Call& c) {
    if (e.running++ == 0) std::memcpy(ptr(e.where), e.original.data(), 5);
    const Answer a = invoke(e.where, c.r.ecx, {c.args, e.binding.slots}, e.binding.result == Result::Float);
    if (--e.running == 0) std::memcpy(ptr(e.where), e.jump.data(), 5);
    if (e.binding.result == Result::None) {
        ++e.answers;
        e.yes += uint8_t(a.eax) == 1;
        e.no += uint8_t(a.eax) == 0;
    }
    return a;
}
void give(Call& c, const Entry& e, const Answer& a) {
    c.r.eax = a.eax;
    c.r.edx = a.edx;
    if (e.binding.result == Result::Float) detail::return_float(a.st0);
}
double take_float() { double v; asm volatile("fstpl %0" : "=m"(v)); return v; }

// All of the first calls, then fewer and fewer: about g_samples for every doubling of the count.
uint64_t g_samples = 64;                                   // a power of two
bool wanted(uint64_t call) { return call <= 4 * g_samples || call % (uint64_t(1) << (std::bit_width(call) - std::bit_width(g_samples))) == 0; }

bool same(Result r, const Answer& a, const Answer& b) {
    switch (r) {
    case Result::None: return true;
    case Result::Byte: return uint8_t(a.eax) == uint8_t(b.eax);
    case Result::Word: return uint16_t(a.eax) == uint16_t(b.eax);
    case Result::Dword: return a.eax == b.eax;
    case Result::Qword: return a.eax == b.eax && a.edx == b.edx;
    case Result::Float: return std::memcmp(&a.st0, &b.st0, 8) == 0;
    }
    return false;
}
void tell(Entry& e, const Call& c, const Answer& a, const Answer& b, const std::vector<Difference>& memory, const char* extra) {
    if (++e.different > 5) return;
    std::string text = std::format("{} differs in call {} from {}: this {:#x}, arguments", e.name.data(), e.calls, describe(c.r.eip), c.r.ecx);
    for (uint32_t i = 0; i < e.binding.slots; ++i) text += std::format(" {:#x}", c.args[i]);
    if (e.binding.result == Result::Float) text += std::format("; result {} instead of {}", b.st0, a.st0);
    else if (e.binding.result != Result::None) text += std::format("; result {:#x} instead of {:#x}", b.eax, a.eax);
    if (extra) text += std::format("; calls {}, the original does not", extra);
    for (const Difference& d : memory) text += std::format("\n  {:#x}: {:02x} instead of {:02x}", d.at, d.native, d.original);
    log::error(log::Cat::Compat, "{}", text);
}

void native(Call& c) { Entry& e = entry_of(c); ++e.calls; e.binding.run(c); }

void check(Call& c) {
    Entry& e = entry_of(c);
    Thread* const self = current();
    if (g_checking.load(std::memory_order_relaxed) == self) { // called by a function that is being compared
        if (g_phase == Phase::Native) e.binding.run(c);
        else give(c, e, run_original(e, c));
        return;
    }
    ++e.calls;
    Thread* nobody = nullptr;
    if (!wanted(e.calls) || !g_checking.compare_exchange_strong(nobody, self)) { e.binding.run(c); return; }
    const HeapMark heap = mark_heap();
    const Range unused{self->stack_base, c.r.esp};         // up to the arguments: the return address is spent
    const uint32_t eax = c.r.eax, edx = c.r.edx;
    Comparison comparison;
    g_comparison = &comparison;
    g_phase = Phase::Original;
    if (!Journal::begin(unused)) { g_phase = Phase::None; g_checking = nullptr; e.binding.run(c); return; }
    const Answer first = run_original(e, c);
    if (comparison.outside) {
        ++e.outside;
        if (e.first_outside.empty()) e.first_outside = comparison.outside;
        give(c, e, first);
        return;
    }
    const HeapMark heap_after = mark_heap();
    Journal::rewind();
    restore_heap(heap);
    c.r.eax = eax; c.r.edx = edx;
    g_phase = Phase::Native;
    const addr esp = std::exchange(c.r.esp, argument_place(e.binding.slots)); // locals whose address stays somewhere are then where the original had them
    e.binding.run(c);
    c.r.esp = esp;
    Answer second{c.r.eax, c.r.edx, 0};
    if (e.binding.result == Result::Float) second.st0 = take_float();
    g_phase = Phase::None;
    const bool foreign = Journal::foreign_write();
    const std::vector<Difference> memory = Journal::finish(24);
    restore_heap(heap_after);
    if (foreign) ++e.foreign;
    else {
        ++e.compared;
        if (!same(e.binding.result, first, second) || !memory.empty() || comparison.extra) tell(e, c, first, second, memory, comparison.extra);
    }
    g_checking = nullptr;
    give(c, e, first);
}
} // namespace

namespace detail { void return_float(double v) { asm volatile("fldl %0" : : "m"(v)); } }

Answer invoke(addr function, uint32_t ecx, std::span<const uint32_t> args, bool is_float) {
    Answer a;
    const uint64_t r = thiscall64(function, ecx, args);
    if (is_float) a.st0 = take_float();
    a.eax = uint32_t(r);
    a.edx = uint32_t(r >> 32);
    return a;
}
namespace { Regs& interrupted() { return *reinterpret_cast<Regs*>(current()->host_rsp - 48); } }
addr push_stack(uint32_t bytes) { return interrupted().esp -= bytes; }
void pop_stack(uint32_t bytes) { interrupted().esp += bytes; }
namespace {
std::unordered_map<std::string_view, std::unordered_map<addr, addr>> g_provided; // by module and old address
const std::unordered_map<addr, addr>* provided(const char* module) {
    const auto it = module ? g_provided.find(module) : g_provided.end();
    return it == g_provided.end() ? nullptr : &it->second;
}
} // namespace
void provide(std::span<const Binding> table) {
    for (const Binding& b : table) {
        const addr thunk = make_thunk(b.name, b.run, b.convention == Convention::Cdecl ? 0u : b.slots * 4u);
        g_provided[b.module][b.at] = thunk;
        export_symbol(b.module, b.name, thunk);
        if (!b.library) g_names.insert(b.name);
    }
}
addr place(const char* module, addr at) {
    if (!module) return at;
    if (const auto* const functions = provided(module)) {
        const auto it = functions->find(at);
        if (it != functions->end()) return it->second;
        log::error(log::Cat::Compat, "{} is gone, and nothing of ours takes the place of {:#x}", module, at);
        return 0;
    }
    const Module* const m = find_module(module);
    return m ? m->base + (at - m->preferred) : 0;
}
Mode mode_from_environment() {
    const char* const v = std::getenv("HGN_PORT");
    const std::string_view s = v ? v : "";
    return s == "check" ? Mode::Check : s == "original" ? Mode::Original : Mode::Native;
}
void install(std::span<const Binding> table, Mode mode) {
    if (mode == Mode::Original) return;
    const char* const samples = std::getenv("HGN_PORT_SAMPLES");
    g_samples = samples ? std::bit_floor(uint64_t(std::clamp(std::atoi(samples), 1, 1 << 20))) : 64;
    const char* const only = std::getenv("HGN_PORT_ONLY");
    const std::string list = only ? "," + std::string(only) + "," : "";
    for (const Binding& b : table) {
        if (only && !b.library && list.find("," + std::string(b.name) + ",") == std::string::npos) continue; // both sides need the same library
        if (provided(b.module)) continue;         // inner functions of a module that is gone
        const addr where = place(b.module, b.at);
        if (!where) { log::error(log::Cat::Compat, "{}: module {} is not loaded", b.name, b.module ? b.module : "-"); continue; }
        if (g_bound.contains(where)) { log::error(log::Cat::Compat, "{}: {:#x} is bound twice", b.name, b.at); continue; }
        if (changed(where)) { log::error(log::Cat::Compat, "{}: something else already changed {:#x}", b.name, b.at); continue; }
        Entry& e = g_entries.emplace_back();
        std::snprintf(e.name.data(), e.name.size(), "%s", b.name);
        e.binding = b;
        e.where = where;
        g_bound.insert(where);
        g_names.insert(e.name.data());
        const addr thunk = make_thunk(e.name.data(), mode == Mode::Check && !b.library ? &check : &native, b.convention == Convention::Cdecl ? 0u : b.slots * 4u);
        const uint32_t distance = thunk - (where + 5);
        std::memcpy(e.original.data(), ptr(where), 5);
        e.jump[0] = 0xe9;
        std::memcpy(e.jump.data() + 1, &distance, 4);
        std::memcpy(ptr(where), e.jump.data(), 5);
    }
    if (mode == Mode::Check) set_host_call_observer(&on_host_call);
}
Total report() {
    Total t;
    const char* const path = std::getenv("HGN_PORT_REPORT");
    std::FILE* const f = path ? std::fopen(path, "w") : nullptr;
    for (const Entry& e : g_entries) {
        if (f) std::fprintf(f, "%s %08x %s library=%d calls=%llu compared=%llu different=%llu outside=%llu foreign=%llu stack=%d result=%c %s\n", e.binding.module ? e.binding.module : "-", e.binding.at, e.name.data(), int(e.binding.library),
            static_cast<unsigned long long>(e.calls), static_cast<unsigned long long>(e.compared), static_cast<unsigned long long>(e.different),
            static_cast<unsigned long long>(e.outside), static_cast<unsigned long long>(e.foreign),
            e.binding.convention == Convention::Cdecl ? 0 : e.binding.slots, "-bwdqf"[size_t(e.binding.result)], e.first_outside.c_str()); // for tools/port_audit.py
        if (e.binding.library) { ++t.library; continue; }
        ++t.functions;
        t.compared += e.compared > 0;
        t.different += e.different > 0;
        t.never_compared += e.compared == 0;
        t.never_called += e.calls == 0;
        if (e.looks_like_bool()) {
            ++t.undeclared;
            log::warn(log::Cat::Compat, "{} ({:#x}) is declared without a result, but the original left {} times 1 and {} times 0 in al: does a caller use it?", e.name.data(), e.binding.at, e.yes, e.no);
        }
    }
    if (f) std::fclose(f);
    if (mode_from_environment() == Mode::Check)
        log::info(log::Cat::Compat, "rewritten functions: {}, compared with the original: {}, different: {}, never compared: {}, of these never called: {}", t.functions, t.compared, t.different, t.never_compared, t.never_called);
    return t;
}
} // namespace hgn::port
