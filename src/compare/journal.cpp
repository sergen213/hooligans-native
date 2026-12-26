#include "compare/journal.h"
#include "core/log.h"
#include "compare/machine.h"
#include <algorithm>
#include <atomic>
#include <linux/futex.h>
#include <memory>
#include <sched.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace hgn::port {
namespace {
using namespace guest;
constexpr addr kPage = 4096;
constexpr uint32_t kMost = 8192;                           // pages one call may write: 32 MiB
struct Slot { addr page; bool second; };                   // second: written after rewind()
struct Memory { uint8_t before[kMost][kPage], first[kMost][kPage]; };
Memory* g_memory;
Slot g_slots[kMost];
std::atomic<uint32_t> g_used{0};
std::atomic<bool> g_active{false}, g_foreign{false};
std::atomic<bool> g_again{false};                          // the second function runs
std::atomic<uint32_t> g_inside{0};                         // threads that are in on_write()
pid_t g_thread;
Range g_ignored;
std::vector<Pages> g_released;                             // blocks the code gave back: nobody may read them any more
std::vector<Range> g_ranges;                               // writable memory that is watched
constexpr uint32_t kBusy = ~0u;                            // another thread is just copying this page
std::atomic<uint32_t> g_index[0x80000];                    // page number -> slot + 1

// Used by the fault handler, which may run with the guest's thread pointer: no errno, no thread-local data.
__attribute__((always_inline)) inline long raw(long n, long a, long b = 0, long c = 0) {
    long r;
    asm volatile("syscall" : "=a"(r) : "0"(n), "D"(a), "S"(b), "d"(c) : "rcx", "r11", "memory");
    return r;
}
void protect(Range r, int prot) { if (r.last > r.first) raw(SYS_mprotect, r.first, r.last - r.first, prot); }

// Adds 0 to the word: it says whether the page can be written to, and changes nothing.
__attribute__((always_inline)) inline bool is_writable(uint64_t where) {
    const long at = long(where & ~uint64_t(3));
    long r;
    register long op asm("r10") = 0;
    register long second asm("r8") = at;
    register long add_nothing asm("r9") = FUTEX_OP(FUTEX_OP_ADD, 0, FUTEX_OP_CMP_EQ, 0);
    asm volatile("syscall" : "=a"(r) : "0"(long(SYS_futex)), "D"(at), "S"(long(FUTEX_WAKE_OP | FUTEX_PRIVATE_FLAG)), "d"(0L), "r"(op), "r"(second), "r"(add_nothing) : "rcx", "r11", "memory");
    return r >= 0;
}
__attribute__((no_stack_protector, no_sanitize("address"))) bool record(uint64_t where) {
    if (!g_active.load(std::memory_order_acquire)) return false;
    const addr page = addr(where) & ~(kPage - 1);
    bool watched = false;
    for (const Range& r : g_ranges) watched |= page >= r.first && page < r.last;
    if (!watched) return false;
    if (raw(SYS_gettid, 0) != g_thread) g_foreign.store(true, std::memory_order_relaxed);
    const bool again = g_again.load();
    std::atomic<uint32_t>& index = g_index[page / kPage];
    uint32_t known = 0;
    if (index.compare_exchange_strong(known, kBusy, std::memory_order_acq_rel)) { // the first write to this page
        const uint32_t i = g_used.fetch_add(1);
        if (i >= kMost) {
            g_foreign = true;
            known = 0;
        } else {
            __builtin_memcpy(g_memory->before[i], reinterpret_cast<const void*>(uintptr_t(page)), kPage);
            if (again) __builtin_memcpy(g_memory->first[i], g_memory->before[i], kPage); // the original did not touch it
            g_slots[i] = {page, again};
            known = i + 1;
        }
        index.store(known, std::memory_order_release);
    } else {
        while (known == kBusy) known = index.load(std::memory_order_acquire);
        if (again && known && known != kBusy) g_slots[known - 1].second = true;
    }
    raw(SYS_mprotect, page, kPage, PROT_READ | PROT_WRITE);
    return true;
}
__attribute__((no_stack_protector, no_sanitize("address"))) bool on_write(uint64_t where) {
    if (where >= 0x80000000) return false;
    g_inside.fetch_add(1);
    const bool recorded = record(where);
    g_inside.fetch_sub(1);
    // Another thread can come here when the comparison has just ended. The page can be written to again then, and it only has to try once more.
    return recorded || is_writable(where);
}
// Other threads (network, sound) write whenever they like. While one of them fills a slot, that slot still names a page of an earlier comparison.
void wait_for_others() { while (g_inside.load()) sched_yield(); }
void collect_ranges() {
    g_ranges.clear();
    std::vector<Range> modules;
    for (const char* name : {"hooligans", "logix", "xiiiconnection", "xiiigame"})
        if (const Module* m = find_module(name)) {
            modules.push_back({m->base, m->base + ((m->size + kPage - 1) & ~(kPage - 1))});
            const addr pe = m->base + ref<uint32_t>(m->base + 0x3c);
            const uint32_t sections = ref<uint16_t>(pe + 6);
            for (uint32_t i = 0; i < sections; ++i) {
                const addr s = pe + 24 + ref<uint16_t>(pe + 20) + i * 40;
                if (!(ref<uint32_t>(s + 36) & 0x80000000)) continue; // IMAGE_SCN_MEM_WRITE
                const addr first = m->base + ref<uint32_t>(s + 12);
                g_ranges.push_back({first, first + ((std::max(ref<uint32_t>(s + 8), ref<uint32_t>(s + 16)) + kPage - 1) & ~(kPage - 1))});
            }
        }
    for (const Pages& p : executable_pages()) modules.push_back({p.first, p.last});
    for (const Pages& p : pages_of_other_threads()) modules.push_back({p.first, p.last}); // they go on meanwhile, rewind() must not take that back
    std::ranges::sort(modules, {}, &Range::first);
    addr at = kArenaBase;
    for (const Range& m : modules) {
        if (m.last <= kArenaBase) continue;
        if (m.first > at) g_ranges.push_back({at, m.first});
        at = std::max(at, m.last);
    }
    g_ranges.push_back({at, arena_end()});
}
} // namespace

bool Journal::active() { return g_active; }
bool Journal::foreign_write() { return g_foreign; }
bool Journal::begin(Range ignored) {
    if (!g_memory) {
        void* const p = mmap(nullptr, sizeof(Memory), PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
        if (p == MAP_FAILED) return false;
        g_memory = static_cast<Memory*>(p);
        set_write_filter(&on_write);
    }
    collect_ranges();
    g_ignored = ignored;
    // Pages that lie completely in the ignored part stay writable.
    const Range quiet{(ignored.first + kPage - 1) & ~(kPage - 1), ignored.last & ~(kPage - 1)};
    std::vector<Range> cut;
    for (const Range& r : g_ranges) {
        if (quiet.first >= r.last || quiet.last <= r.first) { cut.push_back(r); continue; }
        if (quiet.first > r.first) cut.push_back({r.first, quiet.first});
        if (quiet.last < r.last) cut.push_back({quiet.last, r.last});
    }
    g_ranges = std::move(cut);
    g_released.clear();
    g_released.reserve(4096);
    watch_released_blocks(&g_released);
    g_thread = gettid();
    g_again = false;
    g_foreign = false;
    g_active.store(true, std::memory_order_release);
    for (const Range& r : g_ranges) protect(r, PROT_READ);
    return true;
}
void Journal::rewind() {
    g_again = true;                                        // before the slots are counted: whoever comes later fills `first` himself
    wait_for_others();
    const uint32_t n = std::min(g_used.load(), kMost);
    for (uint32_t i = 0; i < n; ++i) {
        std::memcpy(g_memory->first[i], ptr(g_slots[i].page), kPage);
        std::memcpy(ptr(g_slots[i].page), g_memory->before[i], kPage);
    }
    for (uint32_t i = 0; i < n; ++i) protect({g_slots[i].page, g_slots[i].page + kPage}, PROT_READ);
}
void Journal::stop() {
    watch_released_blocks(nullptr);
    for (const Range& r : g_ranges) protect(r, PROT_READ | PROT_WRITE);
    g_active.store(false, std::memory_order_release);
    wait_for_others();
    const uint32_t n = std::min(g_used.load(), kMost);
    for (uint32_t i = 0; i < n; ++i) g_index[g_slots[i].page / kPage] = 0;
    g_used = 0;
}
std::vector<Difference> Journal::finish(size_t limit) {
    std::vector<Difference> found;
    for (const Range& r : g_ranges) protect(r, PROT_READ | PROT_WRITE);
    watch_released_blocks(nullptr);
    std::erase_if(g_released, [](const Pages& p) { return !is_released(p.first); });
    const auto matters = [](addr a) {
        return !(a >= g_ignored.first && a < g_ignored.last) && std::ranges::none_of(g_released, [&](const Pages& p) { return a >= p.first && a < p.last; });
    };
    wait_for_others();
    const uint32_t n = std::min(g_used.load(), kMost);
    for (uint32_t i = 0; i < n; ++i) {
        const addr page = g_slots[i].page;
        uint8_t* const now = ptr<uint8_t>(page);
        const uint8_t* const want = g_memory->first[i];
        if (std::memcmp(now, want, kPage) == 0) continue;
        for (addr k = 0; k < kPage && found.size() < limit; ++k)
            if (now[k] != want[k] && matters(page + k)) found.push_back({page + k, want[k], now[k]});
        std::memcpy(now, want, kPage);
    }
    stop();
    return found;
}
} // namespace hgn::port
