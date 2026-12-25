#pragma once
#include "runtime/guest.h"
#include <csignal>
#include <span>
#include <ucontext.h>
#include <vector>

namespace hgn::guest {
// Layout shared with switch.S.
struct Thread {
    uint64_t host_rsp = 0;      // 0   host stack to use when the guest calls out
    uint64_t host_fs = 0;       // 8   glibc's FS base
    uint64_t teb = 0;           // 16  guest FS base
    uint16_t host_cw = 0x37f;   // 24
    uint16_t guest_cw = 0x27f;  // 26  Windows starts threads with 53-bit x87 precision
    uint32_t selector = 0;      // 28  LDT selector for the TEB
    uint64_t base_rsp = 0;      // 32  host_rsp of the outermost entry, for exit_thread
    uint32_t id = 0;
    addr entry = 0, param = 0;
    addr stack_base = 0;
    uint32_t stack_size = 0;
    uint32_t exit_code = 0;
    bool is_main = false;
    const char* last_call = "";
    void* altstack = nullptr;
};
static_assert(offsetof(Thread, base_rsp) == 32 && offsetof(Thread, selector) == 28);

extern "C" {
void hgn_enter(Thread*, Regs*);          // runs the guest at r->eip until it reaches the return stub
[[noreturn]] void hgn_abandon(Thread*);  // unwinds straight to the outermost hgn_enter
void hgn_thunk_entry();
void hgn_leave_entry();
uint32_t hgn_dispatch(Thread*, Regs*, uint32_t index);
extern uint32_t hgn_has_fsgsbase;
}

constexpr addr kImageBase = 0x00400000;                          // up to kCodeBase: reserved for the main executable
constexpr addr kCodeBase = 0x08000000, kCodeSize = 0x02000000;   // thunks, hook trampolines
constexpr addr kArenaBase = 0x10000000, kArenaEnd = 0x7f000000;  // heap, stacks, TEBs, relocated DLLs
constexpr addr kDllEnd = 0x11000000;                             // [kArenaBase, kDllEnd) is only given out on request: DLLs prefer 0x10000000
constexpr uint32_t kTebThread = 0xf70;                           // TEB slot holding the Thread*

addr alloc_code(size_t bytes);
addr return_stub();
void init_thunks();
Thread* current();
void install_signal_handlers();
void setup_altstack(Thread*);
void init_seh();                                                 // seh.cpp
bool dispatch_fault(Thread*, int sig, const siginfo_t*, ucontext_t*); // redirects the guest to its exception handlers
void report_unhandled(uint32_t code, addr where);

// ---- for the comparison of rewritten functions (src/port) ----
struct Pages { addr first, last; };
std::vector<Pages> executable_pages();                           // given out by alloc_pages with execute permission
constexpr addr arena_end() { return kArenaEnd; }
void set_write_filter(bool (*)(uint64_t where));                 // asked first about every write fault, on any thread; true = go on. Must not use thread-local data
void set_stop_filter(bool (*)(uint64_t where, uint64_t stack));   // asked first about int3; true = the instruction is back, run it again. The same rule
void set_host_call_observer(void (*)(const char* name));         // sees every host call before it runs, and page allocations
struct HeapMark { addr free[64 + 8 * 11], bump, bump_end; };     // what the heap keeps outside guest memory
HeapMark mark_heap();
void restore_heap(const HeapMark&);
void watch_released_blocks(std::vector<Pages>*);                  // while set, collects every block given back to the heap
bool is_released(addr block);
uint64_t thiscall64(addr fn, uint32_t ecx, std::span<const uint32_t> args); // edx:eax; a float result stays on the x87 stack
addr argument_place(size_t count);                                                // where thiscall64() would put that many arguments now
} // namespace hgn::guest
