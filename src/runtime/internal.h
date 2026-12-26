#pragma once
#include "runtime/guest.h"
#include <csetjmp>
#include <span>
#include <utility>
#include <vector>

namespace hgn::guest {
struct Thread {
    // The first members are for src/compare/switch.S and the thread's 32-bit side; without it they stay as they are.
    uint64_t host_rsp = 0;      // 0   host stack to use when the guest calls out
    uint64_t host_fs = 0;       // 8   glibc's FS base
    uint64_t teb = 0;           // 16  guest FS base
    uint16_t host_cw = 0x37f;   // 24
    uint16_t guest_cw = 0x27f;  // 26  Windows starts threads with 53-bit x87 precision
    uint32_t selector = 0;      // 28  LDT selector for the TEB
    uint64_t base_rsp = 0;      // 32  host_rsp of the outermost entry, for exit_thread

    uint32_t id = 0;
    addr entry = 0, param = 0;
    addr stack_base = 0;        // of the memory for objects whose address the game keeps in 32 bits
    uint32_t stack_size = 0;
    addr stack_top = 0;         // it grows downwards
    uint32_t exit_code = 0;
    bool is_main = false;
    const char* last_call = "";
    void* altstack = nullptr;
    jmp_buf leave;              // for exit_thread
};
static_assert(offsetof(Thread, base_rsp) == 32 && offsetof(Thread, selector) == 28);

struct Function { const char* name; Handler run; uint32_t arg_bytes; };
const Function& function(uint32_t index);

// Developer builds (HGN_COMPARE) can run the original program beside our functions. Then a function's address is one of machine code, and
// src/compare does everything that has to do with it. The game itself never sets this.
struct Machine {
    addr (*make_thunk)(uint32_t function);
    void (*attach)(Thread*);                      // on the new thread, after its stack is there. Ends the program when it fails
    void (*detach)(Thread*);
    void (*run)(Thread*);
    void (*leave)(Thread*);                       // does not return
    uint64_t (*call)(Thread*, addr function, uint32_t ecx, std::span<const uint32_t>);
    addr& (*stack_top)(Thread*);
    void (*install_signal_handlers)();
};
void set_machine(const Machine*);
bool has_machine();

constexpr addr kImageBase = 0x00400000;                          // up to kCodeBase: reserved for the program
constexpr addr kCodeBase = 0x08000000, kCodeSize = 0x02000000;   // functions that lie outside of a module
constexpr addr kArenaBase = 0x10000000, kArenaEnd = 0x7f000000;  // heap, stacks, modules
constexpr addr kModulesEnd = 0x11000000;                         // [kArenaBase, kModulesEnd) is only given out on request: modules prefer 0x10000000

addr alloc_code(size_t bytes);
Thread* current();
addr& stack_top();                                               // of the running thread
void install_signal_handlers();
[[noreturn]] void leave_thread(Thread*);
// Ends the program because of a fault: keeps the code, writes the report and calls the crash hook.
void crash(uint32_t code, const std::string& report);

void restrict_pages(addr first, uint32_t bytes, bool executable);
const std::vector<std::pair<addr, addr>>& module_entries();      // base and entry of every module but the program
void set_page_observer(void (*)(const char*));                   // sees page allocations
constexpr addr arena_end() { return kArenaEnd; }
struct Pages { addr first, last; };
std::vector<Pages> executable_pages();                           // given out by alloc_pages with execute permission
struct HeapMark { addr free[64 + 8 * 11], bump, bump_end; };     // what the heap keeps outside guest memory
HeapMark mark_heap();
void restore_heap(const HeapMark&);
void watch_released_blocks(std::vector<Pages>*);                  // while set, collects every block given back to the heap
bool is_released(addr block);
uint64_t thiscall64(addr fn, uint32_t ecx, std::span<const uint32_t> args); // edx:eax
} // namespace hgn::guest
