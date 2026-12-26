#pragma once
// Runs the original program beside our functions. Developer builds only (HGN_COMPARE); the game itself contains nothing of this.
//
// The user's own 32-bit files are mapped into this 64-bit process, and the CPU runs them through a 32-bit code segment. Every service of
// Windows that they import is a "thunk": it switches to 64-bit code and calls one of our functions (src/compare/win32).
#include "runtime/guest.h"
#include "runtime/internal.h"
#include <csignal>
#include <optional>
#include <ucontext.h>

namespace hgn::guest {
void use_machine_code();                                // before anything has got an address: from now on addresses are those of machine code

extern "C" {
void hgn_enter(Thread*, Regs*);          // runs the guest at r->eip until it reaches the return stub
[[noreturn]] void hgn_abandon(Thread*);  // unwinds straight to the outermost hgn_enter
void hgn_thunk_entry();
void hgn_leave_entry();
uint32_t hgn_dispatch(Thread*, Regs*, uint32_t index);
extern uint32_t hgn_has_fsgsbase;
}
constexpr uint32_t kTebThread = 0xf70;                           // TEB slot holding the Thread*

uint32_t last_error();
void set_last_error(uint32_t);
addr caller_address();                                  // return address of the host call being handled; 0 off guest threads
addr return_stub();

// ---- image and hooks --------------------------------------------------------------------------------
// Maps a PE32 file. The main module must land on its preferred base; DLLs are relocated when necessary.
std::optional<Module> load_module(const std::filesystem::path&, bool is_dll, std::string& error);
addr module_export(const Module&, std::string_view name, uint32_t ordinal = 0);
void patch(addr where, std::span<const uint8_t> expected, std::span<const uint8_t> bytes); // verifies, then writes code
// Replaces a guest function. The handler sees the original entry state (ecx for thiscall; args[0] is the first stack
// argument) and must know the callee's own stack cleanup. Returns an address that runs the unhooked original.
// Hooking the same function again chains: the newest handler runs first. prologue_bytes: whole instructions covering at least 5 bytes, containing no relative jumps or calls.
addr hook(addr function, const char* name, Handler, uint32_t arg_bytes, uint32_t prologue_bytes);

// ---- COM --------------------------------------------------------------------------------------------
// A guest object whose first word points at a shared vtable built from thunks. Host state hangs off `host`.
struct ComObject { addr vtable; uint32_t refs; uint64_t host; };
static_assert(sizeof(ComObject) == 16);
addr make_vtable(std::span<const addr> methods);
addr make_com_object(addr vtable, void* host);        // refs = 1
template <class T> T* host_of(addr object) { return reinterpret_cast<T*>(ref<ComObject>(object).host); }

// ---- exceptions of the guest (seh.cpp) ----------------------------------------------------------------
void init_seh();
bool dispatch_fault(Thread*, int sig, const siginfo_t*, ucontext_t*); // redirects the guest to its exception handlers

// ---- for the comparison -----------------------------------------------------------------------------
std::vector<Pages> pages_of_other_threads();                     // their thread blocks and stacks
void set_write_filter(bool (*)(uint64_t where));                 // asked first about every write fault, on any thread; true = go on. Must not use thread-local data
void set_stop_filter(bool (*)(uint64_t where, uint64_t stack));   // asked first about int3; true = the instruction is back, run it again. The same rule
void set_host_call_observer(void (*)(const char* name));         // sees every host call before it runs, and page allocations
addr argument_place(size_t count);                                // where a call would put that many arguments now
double take_float();                                              // the result that a function left on the x87 stack
} // namespace hgn::guest
