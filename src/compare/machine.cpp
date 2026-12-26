#include "compare/machine.h"
#include "core/log.h"
#include "runtime/sync.h"
#include <asm/ldt.h>
#include <asm/prctl.h>
#include <atomic>
#include <cstdlib>
#include <ctime>
#include <mutex>
#include <sys/auxv.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>

namespace hgn::guest {
extern "C" { __attribute__((visibility("hidden"))) extern uint32_t hgn_has_fsgsbase; }
namespace {
addr g_tramp_thunk = 0, g_return_stub = 0;
std::mutex g_ldt_mutex;
std::vector<int> g_ldt_free;
int g_ldt_next = 0;
addr g_peb = 0;
bool g_trace = false;
thread_local uint32_t t_host_error = 0;
bool (*g_write_filter)(uint64_t) = nullptr;
bool (*g_stop_filter)(uint64_t, uint64_t) = nullptr;
void (*g_call_observer)(const char*) = nullptr;

int set_ldt(int index, addr base) {
    user_desc d{};
    d.entry_number = unsigned(index);
    d.base_addr = base; d.limit = 0xfffff; d.seg_32bit = 1; d.limit_in_pages = 1; d.useable = 1;
    if (syscall(SYS_modify_ldt, 0x11, &d, sizeof d) != 0) return -1;
    return (index << 3) | 7;
}

void emit_far_jump(uint8_t*& p, addr target) {
    *p++ = 0xea; std::memcpy(p, &target, 4); p += 4;
    *p++ = 0x33; *p++ = 0;
}
addr make_long_trampoline(void (*fn)()) { // 64-bit: movabs r11, fn; jmp r11
    const addr a = alloc_code(16);
    uint8_t* p = ptr<uint8_t>(a);
    p[0] = 0x49; p[1] = 0xbb;
    const uint64_t f = uint64_t(reinterpret_cast<uintptr_t>(fn));
    std::memcpy(p + 2, &f, 8);
    p[10] = 0x41; p[11] = 0xff; p[12] = 0xe3;
    return a;
}

std::mutex g_attached_mutex;
std::vector<const Thread*> g_attached;

constexpr size_t kAltSize = 64 * 1024;
void setup_altstack(Thread* t) {
    t->altstack = std::aligned_alloc(kAltSize, kAltSize);
    *static_cast<Thread**>(t->altstack) = t;
    stack_t ss{};
    ss.ss_sp = static_cast<char*>(t->altstack) + 64;
    ss.ss_size = kAltSize - 64;
    sigaltstack(&ss, nullptr);
}

bool attach(Thread* t) {
    setup_altstack(t);
    t->teb = alloc_pages(0x10000);
    if (!t->teb) return false;
    { std::lock_guard lock(g_attached_mutex); g_attached.push_back(t); }
    const addr teb = addr(t->teb);
    int index;
    {
        std::lock_guard lock(g_ldt_mutex);
        if (g_ldt_free.empty()) index = g_ldt_next++;
        else { index = g_ldt_free.back(); g_ldt_free.pop_back(); }
        const int sel = set_ldt(index, teb);
        if (sel < 0) {
            log::error(log::Cat::Compat, "modify_ldt failed ({}). 32-bit segments are required: check that the kernel has "
                       "CONFIG_MODIFY_LDT_SYSCALL and that no sandbox filters it.", std::strerror(errno));
            return false;
        }
        t->selector = uint32_t(sel);
    }
    ref<uint32_t>(teb + 0x00) = 0xffffffff;                      // end of the SEH chain
    ref<uint32_t>(teb + 0x04) = t->stack_base + t->stack_size;
    ref<uint32_t>(teb + 0x08) = t->stack_base;
    ref<uint32_t>(teb + 0x18) = teb;
    ref<uint32_t>(teb + 0x20) = uint32_t(getpid());
    ref<uint32_t>(teb + 0x24) = t->id;
    ref<uint32_t>(teb + 0x2c) = teb + 0x1000;
    ref<uint32_t>(teb + 0x30) = g_peb;
    ref<uint64_t>(teb + kTebThread) = uint64_t(reinterpret_cast<uintptr_t>(t));
    syscall(SYS_arch_prctl, ARCH_GET_FS, &t->host_fs);
    if (!hgn_has_fsgsbase) return true;
    // Load the selector once so its limit and type are valid; afterwards only the base is switched.
    asm volatile("mov %0, %%fs\n wrfsbase %1" : : "r"(t->selector), "r"(t->host_fs));
    return true;
}
void detach(Thread* t) {
    asm volatile("mov %0, %%fs" : : "r"(0));
    syscall(SYS_arch_prctl, ARCH_SET_FS, t->host_fs);
    { std::lock_guard lock(g_ldt_mutex); g_ldt_free.push_back(int(t->selector >> 3)); }
    { std::lock_guard lock(g_attached_mutex); std::erase(g_attached, t); }
    if (t->teb) free_pages(addr(t->teb), 0x10000);
    if (t->altstack) {
        stack_t off{}; off.ss_flags = SS_DISABLE;
        sigaltstack(&off, nullptr);
        std::free(t->altstack);
    }
}

void run(Thread* t) {
    if (t->is_main) for (const auto& [base, entry] : module_entries()) call(entry, {base, 1, 1});
    Regs r{};
    r.eip = t->entry;
    r.esp = t->stack_base + t->stack_size - 64;
    ref<uint32_t>(r.esp) = return_stub();
    ref<uint32_t>(r.esp + 4) = t->param;
    r.eflags = 0x202;
    // exit_thread() resumes right after this call with t->exit_code already set.
    t->base_rsp = 0;
    r.ecx = 0x5eed;
    hgn_enter(t, &r);
    if (!t->base_rsp || r.ecx != 0) t->exit_code = r.eax;
}
[[noreturn]] void leave(Thread* t) {
    // The outermost host_rsp is found by following the chain hgn_enter pushed (saved value 16 bytes above).
    uint64_t rsp = t->host_rsp;
    while (const uint64_t outer = *reinterpret_cast<const uint64_t*>(rsp + 16)) rsp = outer;
    t->base_rsp = rsp;
    (*reinterpret_cast<Regs**>(rsp + 8))->ecx = 0;
    hgn_abandon(t);
}

// ---- faults ------------------------------------------------------------------------------------------
struct sigaction g_previous[65];

// Runs with the guest's FS base when the fault happened in guest code, so nothing here may touch TLS
// (including the stack protector) until the host base is back.
__attribute__((no_stack_protector, no_sanitize("address"))) bool on_signal(int sig, siginfo_t* info, void* uc_void) {
    Thread* t = *reinterpret_cast<Thread**>(reinterpret_cast<uintptr_t>(__builtin_frame_address(0)) & ~(kAltSize - 1));
    asm volatile("syscall" : : "a"(158), "D"(0x1002), "S"(t->host_fs) : "rcx", "r11", "memory");
    auto* uc = static_cast<ucontext_t*>(uc_void);
    const auto& g = uc->uc_mcontext.gregs;
    const uint16_t cs = uint16_t(g[REG_CSGSFS]);
    std::string report = std::format("signal {} ({}) at {:#x}, address {:#x}, thread {:#x}, {} code, last host call {}\n", sig, sigabbrev_np(sig),
        uint64_t(g[REG_RIP]), uint64_t(reinterpret_cast<uintptr_t>(info->si_addr)), t->id, cs == 0x23 ? "guest" : "host", t->last_call);
    addr esp = 0;
    if (cs == 0x23) {
        esp = addr(g[REG_RSP]);
        report += std::format("  eip {}\n  eax {:08x} ebx {:08x} ecx {:08x} edx {:08x} esi {:08x} edi {:08x} ebp {:08x} esp {:08x}\n", describe(addr(g[REG_RIP])),
            uint32_t(g[REG_RAX]), uint32_t(g[REG_RBX]), uint32_t(g[REG_RCX]), uint32_t(g[REG_RDX]), uint32_t(g[REG_RSI]), uint32_t(g[REG_RDI]), uint32_t(g[REG_RBP]), esp);
    } else if (t->host_rsp) {
        const Regs& r = *reinterpret_cast<const Regs*>(t->host_rsp - 48);
        esp = r.esp;
        report += std::format("  called from {}\n", describe(r.eip));
    }
    if (esp >= t->stack_base && esp < t->stack_base + t->stack_size) {
        report += "  stack:";
        int shown = 0;
        for (addr a = esp & ~3u; a < t->stack_base + t->stack_size && shown < 24; a += 4) {
            const addr v = ref<addr>(a);
            const Module* m = module_at(v);
            if (!m || v < m->base + 0x1006) continue;
            const uint8_t* c = ptr<uint8_t>(v);
            if (c[-5] == 0xe8 || c[-6] == 0xff || c[-3] == 0xff || c[-2] == 0xff) { report += " " + describe(v); ++shown; }
        }
        report += '\n';
    }
    if (cs == 0x23 && !has_exited() && dispatch_fault(t, sig, info, uc)) { // the game's own handlers may deal with it
        static std::atomic<int> count{0};
        if (count.fetch_add(1) < 50) log::warn(log::Cat::Compat, "the game raised a fault: {}", report);
        return true;
    }
    if (crashed()) { signal(sig, SIG_DFL); return false; }
    crash(0xc0000005, report);
    if (cs == 0x23) { // stop this guest thread, keep the host alive to show the message and exit cleanly
        sigset_t none; sigemptyset(&none);
        for (;;) sigsuspend(&none);
    }
    sigaction(sig, &g_previous[sig], nullptr); // a host bug: let the default action produce a core
    return false;
}
void install_handlers() {
    static std::once_flag once;
    std::call_once(once, [] {
        // The handler is only correct on guest threads; others keep the previous disposition through the wrapper.
        struct sigaction sa{};
        sa.sa_sigaction = [](int s, siginfo_t* i, void* u) __attribute__((no_stack_protector, no_sanitize("address"))) {
            if (s == SIGSEGV && g_write_filter && static_cast<ucontext_t*>(u)->uc_mcontext.gregs[REG_ERR] & 2 && g_write_filter(uint64_t(reinterpret_cast<uintptr_t>(i->si_addr)))) return;
            if (auto& g = static_cast<ucontext_t*>(u)->uc_mcontext.gregs; s == SIGTRAP && g_stop_filter && g_stop_filter(uint64_t(g[REG_RIP]) - 1, uint64_t(g[REG_RSP]))) {
                --g[REG_RIP];                     // the instruction is there again
                return;
            }
            const auto sp = reinterpret_cast<uintptr_t>(__builtin_frame_address(0));
            stack_t ss;
            long rc;
            asm volatile("syscall" : "=a"(rc) : "0"(131L), "D"(0L), "S"(&ss) : "rcx", "r11", "memory");
            const auto lo = reinterpret_cast<uintptr_t>(ss.ss_sp);
            if (rc == 0 && ss.ss_size == kAltSize - 64 && sp >= lo && sp < lo + ss.ss_size) {
                if (on_signal(s, i, u)) { // after on_signal's locals are gone: their destructors need the host's TLS
                    const Thread* t = *reinterpret_cast<Thread**>(sp & ~(kAltSize - 1));
                    asm volatile("mov %0, %%fs" : : "r"(t->selector)); // ARCH_SET_FS cleared the selector; the LDT entry has the TEB's base
                }
            }
            else sigaction(s, &g_previous[s], nullptr);
        };
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_NODEFER;
        for (int s : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGTRAP}) sigaction(s, &sa, &g_previous[s]);
    });
}

addr make_machine_thunk(uint32_t i) {
    const addr a = alloc_code(12);
    if (!a) return 0;
    uint8_t* p = ptr<uint8_t>(a);
    *p++ = 0x68; std::memcpy(p, &i, 4); p += 4;
    emit_far_jump(p, g_tramp_thunk);
    return a;
}
uint64_t call_machine(Thread* t, addr fn, uint32_t ecx, std::span<const uint32_t> args) {
    Regs r{};
    addr sp = argument_place(args.size());
    uint32_t* a = ptr<uint32_t>(sp);
    for (uint32_t v : args) *a++ = v;
    sp -= 4;
    ref<uint32_t>(sp) = g_return_stub;
    r.esp = sp; r.eip = fn; r.ecx = ecx;
    hgn_enter(t, &r);
    return uint64_t(r.edx) << 32 | r.eax;
}
addr& machine_stack_top(Thread* t) { return reinterpret_cast<Regs*>(t->host_rsp - 48)->esp; } // of the interrupted function
constexpr Machine kMachine{&make_machine_thunk, [](Thread* t) { if (!attach(t)) request_exit(3); }, &detach, &run, &leave, &call_machine, &machine_stack_top, &install_handlers};
} // namespace

void use_machine_code() {
    static std::once_flag once;
    std::call_once(once, [] {
        if (!init_memory()) return;
        mprotect(ptr(kCodeBase), kCodeSize, PROT_READ | PROT_WRITE | PROT_EXEC);
        hgn_has_fsgsbase = (getauxval(AT_HWCAP2) & 2) != 0; // HWCAP2_FSGSBASE
        g_trace = std::getenv("HGN_TRACE") != nullptr;
        g_tramp_thunk = make_long_trampoline(&hgn_thunk_entry);
        const addr leave_guest = make_long_trampoline(&hgn_leave_entry);
        g_return_stub = alloc_code(16);
        uint8_t* p = ptr<uint8_t>(g_return_stub);
        emit_far_jump(p, leave_guest);
        g_peb = alloc_pages(0x10000);
        ref<uint32_t>(g_peb + 0x08) = 0x400000;
        set_machine(&kMachine);
    });
}
addr return_stub() { return g_return_stub; }
double take_float() { double v; asm volatile("fstpl %0" : "=m"(v)); return v; }

extern "C" uint32_t hgn_dispatch(Thread* t, Regs* r, uint32_t index) {
    const Function& info = function(index);
    t->last_call = info.name;
    if (uint32_t code = 0; has_exited(&code)) exit_thread(code); // the process is going away; stop at the next host call
    Call c{*r, ptr<uint32_t>(r->esp), info.name};
    if (g_call_observer) [[unlikely]] g_call_observer(info.name);
    if (g_trace) [[unlikely]] {
        const uint32_t from = r->eip;
        std::string args;
        for (uint32_t i = 0; i < std::max(info.arg_bytes / 4, 1u); ++i) args += std::format("{}{:x}", i ? "," : "", c.args[i]);
        info.run(c);
        std::fprintf(stderr, "%x:%s(%s)=%x from %x\n", t->id, info.name, args.c_str(), r->eax, from);
    } else info.run(c);
    return info.arg_bytes;
}

void set_host_call_observer(void (*o)(const char*)) { g_call_observer = o; set_page_observer(o); }
void set_write_filter(bool (*f)(uint64_t)) { g_write_filter = f; }
void set_stop_filter(bool (*f)(uint64_t, uint64_t)) { g_stop_filter = f; }
std::vector<Pages> pages_of_other_threads() {
    std::vector<Pages> pages;
    std::lock_guard lock(g_attached_mutex);
    for (const Thread* t : g_attached) {
        if (t == current()) continue;
        const addr teb = addr(t->teb);
        pages.push_back({teb, teb + 0x10000});
        pages.push_back({t->stack_base, t->stack_base + t->stack_size});
    }
    return pages;
}
addr caller_address() { const Thread* const t = current(); return t && t->host_rsp ? reinterpret_cast<const Regs*>(t->host_rsp - 48)->eip : 0; }
uint32_t last_error() { return current() ? ref<uint32_t>(addr(current()->teb) + 0x34) : t_host_error; }
void set_last_error(uint32_t e) { (current() ? ref<uint32_t>(addr(current()->teb) + 0x34) : t_host_error) = e; }
addr argument_place(size_t count) {
    // Below the interrupted guest frame, or at the top of a stack that has not run yet.
    const Thread* t = current();
    const addr top = t->host_rsp ? reinterpret_cast<const Regs*>(t->host_rsp - 48)->esp - 8 : t->stack_base + t->stack_size - 64;
    return ((top - 64) & ~15u) - addr(count * 4);
}
} // namespace hgn::guest
