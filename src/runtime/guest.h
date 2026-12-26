#pragma once
// Memory, functions and threads of the game.
//
// The objects of the game keep the layout they had in 2002, so that saved games and network messages stay the same: pointers in them
// have 32 bits, and functions are found through tables of 32-bit words. Therefore the memory of the game lies below 4 GiB, where such a
// word is a plain address. Everything else is ordinary 64-bit C++. "Guest" means this memory and the threads of the game.
//
// Handlers run on the thread that made the call. They must not throw, and must not touch SDL video or the Canvas (main thread only).
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>

namespace hgn::guest {
using addr = uint32_t;

// ---- memory ---------------------------------------------------------------------------------------
template <class T = void> T* ptr(addr a) { return reinterpret_cast<T*>(uintptr_t(a)); }          // 0 -> nullptr
inline addr to_guest(const void* p) { return addr(reinterpret_cast<uintptr_t>(p)); }             // p must be guest memory
template <class T> T& ref(addr a) { return *ptr<T>(a); }

bool init_memory();                                   // reserves the guest address range; call it first in main(), before graphics drivers load
addr alloc(size_t bytes, bool zero = true);           // general heap, 16-byte aligned; 0 when exhausted
addr realloc(addr, size_t bytes, bool zero = true);
void free(addr);
size_t alloc_size(addr);
addr alloc_pages(size_t bytes, bool executable = false, addr wanted = 0); // page granular, zeroed
void free_pages(addr, size_t bytes);
addr strdup(std::string_view);                        // NUL-terminated copy on the guest heap

// Guest pointer with the guest's 4-byte layout, for use inside packed guest structs.
template <class T> struct Ptr {
    addr value = 0;
    T* get() const { return ptr<T>(value); }
    T* operator->() const { return get(); }
    T& operator*() const { return *get(); }
    explicit operator bool() const { return value != 0; }
};
static_assert(sizeof(Ptr<int>) == 4);

// ---- functions ---------------------------------------------------------------------------------------
// What a function gets and gives: ecx is the object, args are the arguments in 32-bit words, eax and edx are the result. The other registers
// only have a meaning when the original program runs beside ours (src/compare).
struct Regs { uint32_t eax, ecx, edx, ebx, esi, edi, ebp, esp, eflags, eip; };
struct Call { Regs& r; uint32_t* args; const char* name; };
using Handler = void (*)(Call&);

// Gives a function an address that fits into the tables of the game. arg_bytes: what it takes off the stack in 32-bit code (0 for cdecl).
addr make_thunk(const char* name, Handler, uint32_t arg_bytes);
bool set_function(addr at, const char* name, Handler, uint32_t arg_bytes); // the same at a given address; false: there is one already

namespace detail {
template <class T> constexpr uint32_t slots = std::is_pointer_v<T> || sizeof(T) <= 4 ? 1 : 2;
template <class T> T take(const uint32_t*& a) {
    if constexpr (std::is_pointer_v<T>) return reinterpret_cast<T>(uintptr_t(*a++));
    else { T v{}; std::memcpy(&v, a, sizeof(T)); a += slots<T>; return v; }
}
template <class R> void give(Regs& r, R v) {
    if constexpr (std::is_pointer_v<R>) r.eax = to_guest(v);
    else if constexpr (sizeof(R) == 8) { const uint64_t w = uint64_t(v); r.eax = uint32_t(w); r.edx = uint32_t(w >> 32); }
    else r.eax = uint32_t(v);
}
template <auto Fn> struct Bind;
template <class R, class... A, R (*Fn)(A...)> struct Bind<Fn> {
    static constexpr uint32_t bytes = 4 * (0 + ... + slots<A>);
    static void run(Call& c) {
        [[maybe_unused]] const uint32_t* a = c.args;
        // Braced init guarantees left-to-right evaluation of take().
        struct Pack { std::tuple<A...> t; } p{std::tuple<A...>{take<A>(a)...}};
        if constexpr (std::is_void_v<R>) std::apply(Fn, p.t);
        else give<R>(c.r, std::apply(Fn, p.t));
    }
};
} // namespace detail

// Binds a native function whose parameters mirror the 32-bit prototype: use uint32_t/int32_t, float/double,
// 64-bit integers, or raw pointers (which receive guest addresses). size_t, long and HANDLE-as-pointer are wrong here.
template <auto Fn> addr stdcall_thunk(const char* name) { return make_thunk(name, &detail::Bind<Fn>::run, detail::Bind<Fn>::bytes); }
template <auto Fn> addr cdecl_thunk(const char* name) { return make_thunk(name, &detail::Bind<Fn>::run, 0); }

// ---- imports ----------------------------------------------------------------------------------------
// Functions of one module that another uses, by the name of the module (without ".dll", capitals do not matter).
void export_symbol(std::string_view dll, std::string_view name, addr thunk);
void export_ordinal(std::string_view dll, uint32_t ordinal, addr thunk);
addr find_export(std::string_view dll, std::string_view name); // 0 when unknown
bool has_module(std::string_view dll);

// ---- calls by address -------------------------------------------------------------------------------
uint32_t call(addr fn, std::initializer_list<uint32_t> args = {});
uint32_t thiscall(addr fn, uint32_t ecx, std::initializer_list<uint32_t> args = {});

// ---- threads ----------------------------------------------------------------------------------------
struct Thread;                                          // one per guest thread
uint32_t create_thread(addr entry, addr param, uint32_t stack_bytes, bool suspended, uint32_t* id); // returns a handle
uint32_t current_thread_id();
bool on_guest_thread();
[[noreturn]] void exit_thread(uint32_t code);

// ---- modules ----------------------------------------------------------------------------------------
struct Module { std::string name; std::filesystem::path path; addr base = 0, preferred = 0; uint32_t size = 0; addr entry = 0; };
addr reserve_program(addr at, uint32_t bytes);        // the fixed place of the program; 0 when it is taken
void add_module(Module, bool is_program = false);
const Module* find_module(std::string_view name);     // "" is the program
const Module* module_at(addr inside);

// Starts the program's entry point, after those of the other modules, on a new thread and returns at once.
bool start_main(const Module&, uint32_t stack_bytes, std::string& error);
void request_exit(uint32_t code);                       // guest ExitProcess, or the host asking to stop
bool has_exited(uint32_t* code = nullptr);
bool crashed();                                         // the exit was caused by a fault; details are in the log
// Called once on the faulting thread after the report was logged.
void set_crash_hook(void (*)(const char* report));
std::string describe(addr code);                        // "hooligans+0x1234" style location
} // namespace hgn::guest
