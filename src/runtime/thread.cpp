// Functions with 32-bit numbers, and the threads that run them.
//
// The objects of the game keep functions in tables of 32-bit words. Such a word is the address of a cell, and the cell holds the number of
// one of our C++ functions. So a call through a table looks up a pointer; nothing here is machine code.
#include "core/log.h"
#include "runtime/internal.h"
#include "runtime/sync.h"
#include <array>
#include <atomic>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <dlfcn.h>
#include <execinfo.h>
#include <format>
#include <memory>
#include <mutex>
#include <pthread.h>
#include <semaphore>

namespace hgn::guest {
namespace {
constexpr uint32_t kMostFunctions = 1u << 16, kMark = 0xf0ca0000; // of a cell; the lower half is the number
std::array<Function, kMostFunctions> g_functions;
std::atomic<uint32_t> g_function_count{0};
const Machine* g_machine = nullptr;
thread_local Thread* t_thread = nullptr;
std::atomic<uint32_t> g_next_id{0x100};

std::atomic<bool> g_exited{false}, g_crashed{false};
std::atomic<uint32_t> g_exit_code{0};
void (*g_crash_hook)(const char*) = nullptr;

constexpr size_t kAltSize = 64 * 1024;
constexpr size_t kHostStack = 8 << 20;

uint32_t add_function(const char* name, Handler run, uint32_t arg_bytes) {
    const uint32_t i = g_function_count.fetch_add(1);
    if (i >= kMostFunctions) { log::error(log::Cat::Compat, "too many functions"); std::abort(); }
    g_functions[i] = {name, run, arg_bytes};
    return i;
}
[[noreturn]] void no_function(addr at) {
    Thread* const t = t_thread;
    crash(0xc0000005, std::format("call of {}, where no function is, after {}", describe(at), t ? t->last_call : "-"));
    if (!t) std::abort();
    t->exit_code = 0xc0000005;
    leave_thread(t);
}

struct StartArgs { Thread* thread; ThreadObject* object; std::shared_ptr<std::binary_semaphore> attached; };

// Apart from thread_main: leave_thread() comes back here a second time.
[[gnu::noinline]] void run(Thread* t) {
    if (_setjmp(t->leave)) return;
    if (t->is_main) for (const auto& [base, entry] : module_entries()) call(entry, {base, 1, 1});
    t->exit_code = call(t->entry, {t->param});
}
void* thread_main(void* arg) {
    std::unique_ptr<StartArgs> start(static_cast<StartArgs*>(arg));
    Thread* t = start->thread;
    t_thread = t;
    stack_t signals{};
    if (g_machine) g_machine->attach(t);
    else {
        signals.ss_sp = t->altstack = std::malloc(kAltSize);
        signals.ss_size = kAltSize;
        sigaltstack(&signals, nullptr);
    }
    start->attached->release();
    start->object->wait_resumed();
    if (!g_exited) { if (g_machine) g_machine->run(t); else run(t); }
    const uint32_t code = t->exit_code;
    const bool main = t->is_main;
    if (g_machine) g_machine->detach(t);
    else {
        signals.ss_flags = SS_DISABLE;
        sigaltstack(&signals, nullptr);
        std::free(t->altstack);
    }
    free_pages(t->stack_base, t->stack_size);
    t_thread = nullptr;
    delete t;
    // Last, because whoever waits for this may end the process.
    if (main) request_exit(code);
    start->object->finish(code);
    start->object->release();
    return nullptr;
}

uint32_t spawn(addr entry, addr param, uint32_t stack, bool suspended, uint32_t* id, bool is_main) {
    if (!init_memory()) return 0;
    auto* t = new Thread;
    t->id = g_next_id.fetch_add(4);
    t->entry = entry; t->param = param;
    t->stack_size = std::max<uint32_t>((stack + 0xffff) & ~0xffffu, 0x100000);
    t->stack_base = alloc_pages(t->stack_size);
    t->stack_top = t->stack_base + t->stack_size - 64;
    t->is_main = is_main;
    if (!t->stack_base) { delete t; return 0; }
    if (id) *id = t->id;
    auto* object = new ThreadObject(suspended);
    object->id = t->id;
    const uint32_t handle = handles().add(object);     // takes one reference
    object->retain();                                  // the running thread's reference
    pthread_attr_t attr;
    pthread_attr_init(&attr);
    pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_DETACHED);
    pthread_attr_setstacksize(&attr, kHostStack);
    pthread_t p;
    const auto attached = std::make_shared<std::binary_semaphore>(0);
    const int rc = pthread_create(&p, &attr, thread_main, new StartArgs{t, object, attached});
    pthread_attr_destroy(&attr);
    if (rc) { log::error(log::Cat::Compat, "cannot start a thread of the game: {}", std::strerror(rc)); handles().close(handle); return 0; }
    attached->acquire();                               // a comparison that begins now knows the pages of the new thread
    return handle;
}

// ---- faults ------------------------------------------------------------------------------------------
struct sigaction g_previous[65];
std::string place_of(const void* code) {
    Dl_info info;
    if (!dladdr(code, &info) || !info.dli_fname) return std::format("{}", code);
    return std::format("{}+{:#x}", std::filesystem::path(info.dli_fname).filename().string(), reinterpret_cast<uintptr_t>(code) - reinterpret_cast<uintptr_t>(info.dli_fbase));
}
// A fault on a thread of the game stops that thread. The program stays alive, tells the player and ends in an orderly way.
void on_signal(int sig, siginfo_t* info, void* context) {
    Thread* const t = t_thread;
    if (!t || g_crashed) { sigaction(sig, &g_previous[sig], nullptr); return; } // not ours: the instruction runs again and the default action follows
    const auto where = reinterpret_cast<const void*>(static_cast<ucontext_t*>(context)->uc_mcontext.gregs[REG_RIP]);
    std::string report = std::format("signal {} ({}) at {}, address {}, thread {:#x}, last call {}\n  called from:", sig, sigabbrev_np(sig), place_of(where), info->si_addr, t->id, t->last_call);
    void* frames[32];
    for (int i = 2, n = backtrace(frames, 32); i < n; ++i) report += " " + place_of(frames[i]);
    crash(0xc0000005, report);
    sigset_t none;
    sigemptyset(&none);
    for (;;) sigsuspend(&none);
}
} // namespace

void crash(uint32_t code, const std::string& report) {
    g_exit_code = code;                                // request_exit() keeps the code of a crash
    g_crashed = true;
    log::error(log::Cat::Compat, "the game stopped: {}", report);
    if (g_crash_hook) g_crash_hook(report.c_str());
    g_exited = true;
}
void install_signal_handlers() {
    static std::once_flag once;
    std::call_once(once, [] {
        if (g_machine) return g_machine->install_signal_handlers();
        void* warm[1];
        backtrace(warm, 1);                            // loads what it needs now and not in the handler
        struct sigaction sa{};
        sa.sa_sigaction = &on_signal;
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
        for (const int s : {SIGSEGV, SIGBUS, SIGILL, SIGFPE}) sigaction(s, &sa, &g_previous[s]);
    });
}

// ---- functions ---------------------------------------------------------------------------------------
void set_machine(const Machine* m) { g_machine = m; }
bool has_machine() { return g_machine; }
const Function& function(uint32_t index) { return g_functions[index]; }
addr make_thunk(const char* name, Handler run, uint32_t arg_bytes) {
    if (!init_memory()) return 0;
    const uint32_t i = add_function(name, run, arg_bytes);
    if (g_machine) return g_machine->make_thunk(i);
    const addr a = alloc_code(4);
    if (a) ref<uint32_t>(a) = kMark | i;
    return a;
}
bool set_function(addr at, const char* name, Handler run, uint32_t arg_bytes) {
    if ((ref<uint32_t>(at) & 0xffff0000) == kMark) return false;
    ref<uint32_t>(at) = kMark | add_function(name, run, arg_bytes);
    return true;
}

Thread* current() { return t_thread; }
addr& stack_top() { return g_machine ? g_machine->stack_top(t_thread) : t_thread->stack_top; }
bool on_guest_thread() { return t_thread != nullptr; }
uint32_t current_thread_id() { return t_thread ? t_thread->id : 0; }

uint64_t thiscall64(addr fn, uint32_t ecx, std::span<const uint32_t> args) {
    Thread* const t = t_thread;
    if (g_machine) return g_machine->call(t, fn, ecx, args);
    if (g_exited.load(std::memory_order_relaxed) && t) exit_thread(g_exit_code); // the program ends: stop at the next call
    const uint32_t cell = fn >= kImageBase ? ref<uint32_t>(fn) : 0;
    if ((cell & 0xffff0000) != kMark) [[unlikely]] no_function(fn);
    const Function& f = g_functions[cell & 0xffff];
    if (t) t->last_call = f.name;
    Regs r{};
    r.ecx = ecx;
    Call c{r, const_cast<uint32_t*>(args.data()), f.name};
    f.run(c);
    return uint64_t(r.edx) << 32 | r.eax;
}
uint32_t thiscall(addr fn, uint32_t ecx, std::initializer_list<uint32_t> args) { return uint32_t(thiscall64(fn, ecx, {args.begin(), args.size()})); }
uint32_t call(addr fn, std::initializer_list<uint32_t> args) { return thiscall(fn, 0, args); }

// ---- threads -----------------------------------------------------------------------------------------
uint32_t create_thread(addr entry, addr param, uint32_t stack, bool suspended, uint32_t* id) { return spawn(entry, param, stack, suspended, id, false); }
void leave_thread(Thread* t) {
    if (g_machine) g_machine->leave(t);
    _longjmp(t->leave, 1);                             // without src/compare
}
void exit_thread(uint32_t code) {
    t_thread->exit_code = code;
    leave_thread(t_thread);
}

bool start_main(const Module& m, uint32_t stack, std::string& error) {
    install_signal_handlers();
    if (!spawn(m.entry, 0, stack, false, nullptr, true)) { error = "cannot start the game's main thread"; return false; }
    return true;
}
void request_exit(uint32_t code) {
    static std::atomic<bool> claimed{false};
    if (claimed.exchange(true)) return;
    if (!g_crashed) g_exit_code = code;               // before the flag: has_exited() reads both
    g_exited = true;
    wake_all_waiters();
}
bool has_exited(uint32_t* code) {
    if (!g_exited) return false;
    if (code) *code = g_exit_code;
    return true;
}
bool crashed() { return g_crashed; }
void set_crash_hook(void (*h)(const char*)) { g_crash_hook = h; }
} // namespace hgn::guest
