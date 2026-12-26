#include "compare/leftover.h"
#include "core/log.h"
#include "runtime/guest.h"
#include "compare/machine.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

namespace hgn::port {
namespace {
using guest::addr;
struct Function {
    addr first, last;                             // up to the next function: tables of jumps lie between them
    addr listed;                                  // address in the file
    size_t copy;                                  // its place in g_copy
    std::string module, kind, owner;
    std::atomic<uint32_t> order{0};               // 0: did not run
    addr caller = 0;
    addr entered = 0;                             // where it was entered
};
std::vector<uint8_t> g_copy;                      // of the code
addr g_first = 0, g_last = 0;
Function* g_functions = nullptr;
size_t g_count = 0;
std::atomic<uint32_t> g_order{0};

// Runs in the signal handler with the thread pointer of the game: nothing here may use thread-local data.
__attribute__((no_stack_protector, no_sanitize("address"))) bool on_stop(uint64_t where, uint64_t stack) {
    if (where < g_first || where >= g_last) return false;
    size_t low = 0, high = g_count;
    while (high - low > 1) {
        const size_t middle = (low + high) / 2;
        (g_functions[middle].first <= where ? low : high) = middle;
    }
    Function& f = g_functions[low];
    if (where < f.first || where >= f.last) return false;
    if (!f.order.load(std::memory_order_relaxed)) {
        f.caller = *reinterpret_cast<const addr*>(uintptr_t(stack));
        f.entered = addr(where);
        f.order.store(g_order.fetch_add(1) + 1, std::memory_order_relaxed);
    }
    for (addr a = f.first; a < f.last; ++a) *reinterpret_cast<volatile uint8_t*>(uintptr_t(a)) = g_copy[f.copy + (a - f.first)];
    return true;
}
} // namespace

void watch_leftovers() {
    const char *const out = std::getenv("HGN_LEFTOVER"), *const list = std::getenv("HGN_LEFTOVER_LIST");
    if (!out || !*out || !list) return;
    struct Row { addr at, listed; uint32_t size; std::string module, kind, owner; };
    std::vector<Row> rows;
    std::ifstream in(list);
    for (std::string line; std::getline(in, line);) {
        std::istringstream s(line);
        std::string module, address, size, kind, copies, owner;
        for (std::string* const part : {&module, &address, &size, &kind, &copies, &owner}) std::getline(s, *part, '\t');
        const guest::Module* const m = guest::find_module(module);
        if (!m || address.size() != 8) continue;
        const addr listed = addr(std::stoul(address, nullptr, 16));
        rows.push_back({m->base + (listed - m->preferred), listed, uint32_t(std::stoul(size)), module, kind, owner});
    }
    if (rows.empty()) { log::error(log::Cat::Compat, "HGN_LEFTOVER_LIST: no functions in {}", list); return; }
    std::ranges::sort(rows, {}, &Row::at);
    g_functions = new Function[rows.size()];
    g_count = rows.size();
    for (size_t i = 0; i < rows.size(); ++i) {
        Function& f = g_functions[i];
        const bool followed = i + 1 < rows.size() && rows[i + 1].module == rows[i].module;
        f.first = rows[i].at;
        f.last = followed ? rows[i + 1].at : rows[i].at + rows[i].size;
        f.listed = rows[i].listed;
        f.module = rows[i].module; f.kind = rows[i].kind; f.owner = rows[i].owner;
    }
    g_first = g_functions[0].first;
    g_last = g_functions[g_count - 1].last;
    for (size_t i = 0; i < g_count; ++i) {
        Function& f = g_functions[i];
        f.copy = g_copy.size();
        g_copy.insert(g_copy.end(), guest::ptr<uint8_t>(f.first), guest::ptr<uint8_t>(f.last));
        const bool is_ours = f.last - f.first >= 5 && guest::ref<uint8_t>(f.first) == 0xe9 && !guest::module_at(f.first + 5 + guest::ref<addr>(f.first + 1));
        const addr own = is_ours ? 5 : 0;
        if (f.first + own < f.last) std::memset(guest::ptr(f.first + own), 0xcc, f.last - f.first - own);
    }
    guest::set_stop_filter(&on_stop);
    log::info(log::Cat::Compat, "watching {} functions of the original", g_count);
}
void write_leftovers() {
    if (!g_count) return;
    std::vector<const Function*> found;
    for (size_t i = 0; i < g_count; ++i) if (g_functions[i].order) found.push_back(&g_functions[i]);
    std::ranges::sort(found, {}, [](const Function* f) { return f->order.load(); });
    std::FILE* const file = std::fopen(std::getenv("HGN_LEFTOVER"), "w");
    if (!file) return;
    for (const Function* f : found) {
        const guest::Module* const m = guest::module_at(f->caller);
        std::fprintf(file, "%s\t%08x\t%s\t%s\tentered +%x\tfrom %s:%08x\n", f->module.c_str(), f->listed, f->kind.c_str(), f->owner.c_str(), f->entered - f->first,
            m ? m->name.c_str() : "ours", m ? f->caller - m->base + m->preferred : f->caller);
    }
    std::fclose(file);
    log::info(log::Cat::Compat, "{} functions of the original still ran", found.size());
}
} // namespace hgn::port
