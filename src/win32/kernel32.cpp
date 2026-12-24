#include "win32/internal.h"
#include "win32/pacing.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <ctime>
#include <fstream>
#include <linux/futex.h>
#include <map>
#include <mutex>
#include <strings.h>
#include <sys/syscall.h>
#include <thread>
#include <unistd.h>
#include <vector>

namespace hgn::win32 {
Options g_options;
Host* g_host = nullptr;

namespace {
int64_t monotonic_ns() { timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec * 1'000'000'000LL + t.tv_nsec; }
const int64_t g_epoch = monotonic_ns();

// ---- process and environment --------------------------------------------------------------------------
uint32_t GetVersion() { return 0x08930005; }                    // Windows 2000: the CRT then uses HeapAlloc directly
uint32_t GetVersionExA(uint32_t* v) { v[1] = 5; v[2] = 0; v[3] = 2195; v[4] = 2; ptr<char>(to_guest(v + 5))[0] = 0; return 1; }
addr GetCommandLineA() { static const addr a = guest::strdup(std::format("\"{}\\{}\"", kGuestDir, kExeName)); return a; }
void GetStartupInfoA(uint32_t* s) { std::memset(s, 0, 68); s[0] = 68; }
uint32_t GetModuleHandleA(const char* name) {
    if (!name) return find_module("")->base;
    if (const Module* m = find_module(name)) return m->base;
    if (!has_module(name)) { set_last_error(126); return 0; }
    // System modules have no image; the handle only needs to be stable and to work with GetProcAddress.
    static std::mutex mutex;
    static std::map<std::string, addr, std::less<>> fake;
    std::lock_guard l(mutex);
    auto [it, fresh] = fake.try_emplace(name, 0);
    if (fresh) it->second = guest::strdup(name);
    return it->second;
}
uint32_t LoadLibraryA(const char* name) { return GetModuleHandleA(name); }
uint32_t FreeLibrary(uint32_t) { return 1; }
uint32_t GetProcAddress(uint32_t module, const char* name) {
    const uint32_t key = to_guest(name);
    if (const Module* m = module_at(module)) return key < 0x10000 ? module_export(*m, "", key) : module_export(*m, name);
    const addr f = key < 0x10000 ? find_export(ptr<char>(module), "#" + std::to_string(key)) : find_export(ptr<char>(module), name);
    if (!f) set_last_error(127);
    return f;
}
uint32_t GetModuleFileNameA(uint32_t module, char* out, uint32_t size) {
    const Module* m = module ? module_at(module) : nullptr;
    const std::string s = std::format("{}\\{}", kGuestDir, m && m != find_module("") ? m->path.filename().string() : kExeName);
    if (!size) return 0;
    const uint32_t n = std::min<uint32_t>(uint32_t(s.size()), size - 1);
    std::memcpy(out, s.data(), n); out[n] = 0;
    return n;
}
addr GetEnvironmentStrings() { return alloc(4); }
addr GetEnvironmentStringsW() { return alloc(4); }
uint32_t FreeEnvironmentStringsA(uint32_t a) { guest::free(a); return 1; }
uint32_t FreeEnvironmentStringsW(uint32_t a) { guest::free(a); return 1; }
uint32_t GetEnvironmentVariableA(const char*, char* out, uint32_t n) { if (n) out[0] = 0; set_last_error(203); return 0; }
uint32_t SetEnvironmentVariableA(const char*, const char*) { return 1; }
uint32_t GetCurrentProcess() { return 0xffffffff; }
uint32_t GetCurrentThread() { return 0xfffffffe; }
uint32_t GetCurrentProcessId() { return uint32_t(getpid()); }
uint32_t GetCurrentThreadId() { return current_thread_id(); }
void ExitProcess(uint32_t code) { request_exit(code); exit_thread(code); }
uint32_t TerminateProcess(uint32_t, uint32_t code) { ExitProcess(code); return 1; }
uint32_t GetLastError() { return last_error(); }
void SetLastError(uint32_t e) { set_last_error(e); }
uint32_t SetErrorMode(uint32_t) { return 0; }
uint32_t SetUnhandledExceptionFilter(uint32_t) { return 0; }
uint32_t UnhandledExceptionFilter(uint32_t) { return 1; }
uint32_t IsBadCodePtr(uint32_t p) { return p < 0x10000 || p >= 0x7fff0000; }
// The same answer for a pointer with a length, as 32-bit code: the game's type checks ask it more than ten thousand times in a
// step of a long mission, and leaving the guest for it took a quarter of the processor time.
addr bad_pointer_code() {
    static constexpr uint8_t code[] = {
        0x8b, 0x44, 0x24, 0x04,       // mov eax, [esp+4]
        0x2d, 0x00, 0x00, 0x01, 0x00, // sub eax, 0x10000
        0x3d, 0x00, 0x00, 0xfe, 0x7f, // cmp eax, 0x7ffe0000
        0x19, 0xc0,                   // sbb eax, eax   ; -1 inside the range, else 0
        0x40,                         // inc eax
        0xc2, 0x08, 0x00};            // ret 8
    const addr a = alloc_pages(0x1000, true);
    if (a) std::memcpy(ptr(a), code, sizeof code);
    return a;
}
void GlobalMemoryStatus(uint32_t* m) {
    // Fixed plausible values: the original treats sizes as signed 32-bit numbers.
    constexpr uint32_t MiB = 1u << 20;
    const uint32_t v[8] = {32, 25, 512 * MiB, 384 * MiB, 1024 * MiB, 896 * MiB, 0x7ffe0000, 0x70000000};
    std::memcpy(m, v, sizeof v);
}
uint32_t IsProcessorFeaturePresent(uint32_t f) { return f == 3 /* MMX */ || f == 8 /* RDTSC */; }

// ---- memory ---------------------------------------------------------------------------------------------
uint32_t HeapCreate(uint32_t, uint32_t, uint32_t) { return 0x00a70000; }
uint32_t HeapDestroy(uint32_t) { return 1; }
addr HeapAlloc(uint32_t, uint32_t flags, uint32_t n) { return alloc(n, flags & 8); }
addr HeapReAlloc(uint32_t, uint32_t flags, addr p, uint32_t n) {
    if (flags & 0x10) { const size_t have = alloc_size(p); if (have == size_t(-1) || n > have) return 0; }
    return guest::realloc(p, n, flags & 8);
}
uint32_t HeapFree(uint32_t, uint32_t, addr p) { guest::free(p); return 1; }
uint32_t HeapSize(uint32_t, uint32_t, addr p) { return uint32_t(alloc_size(p)); }
addr VirtualAlloc(addr where, uint32_t n, uint32_t type, uint32_t) {
    if (where && !(type & 0x2000)) return where;                // commit inside a reservation: already usable
    return alloc_pages(n, false, where & ~0xffffu);
}
uint32_t VirtualFree(addr, uint32_t, uint32_t) { return 1; }    // sizes are unknown here; only the CRT's small-block heap would call it

// ---- threads and synchronisation -----------------------------------------------------------------------
uint32_t CreateThread(uint32_t, uint32_t stack, addr entry, addr param, uint32_t flags, uint32_t* id) {
    return create_thread(entry, param, stack ? stack : 0x100000, flags & 4, id);
}
uint32_t ResumeThread(uint32_t h) { auto t = handles().as<ThreadObject>(h); return t ? t->resume() : ~0u; }
void ExitThread(uint32_t code) { exit_thread(code); }
uint32_t CloseHandle(uint32_t h) { if (handles().close(h)) return 1; set_last_error(6); return 0; }
void Sleep(uint32_t ms) {
    if (!ms) { sched_yield(); return; }
    if (ms > 50) { const std::array<uint32_t, 0> none{}; wait_objects(none, false, ms); return; } // interruptible at exit
    timespec t{time_t(ms / 1000), long(ms % 1000) * 1'000'000};
    clock_nanosleep(CLOCK_MONOTONIC, 0, &t, nullptr);
}
std::mutex g_event_mutex;
std::map<std::string, EventObject*, std::less<>> g_named_events; // kept for the process lifetime
uint32_t CreateEventA(uint32_t, uint32_t manual, uint32_t initial, const char* name) {
    set_last_error(0);
    if (!name) return handles().add(new EventObject(manual, initial));
    std::lock_guard l(g_event_mutex);
    auto [it, fresh] = g_named_events.try_emplace(name, nullptr);
    if (fresh) it->second = new EventObject(manual, initial);
    else set_last_error(183);
    it->second->retain();
    return handles().add(it->second);
}
uint32_t CreateMutexA(uint32_t, uint32_t owned, const char* name) { // one process, so a new name never exists already
    set_last_error(0);
    log::debug(Cat::Compat, "mutex {}", name ? name : "");
    return handles().add(new MutexObject(owned ? current_thread_id() : 0));
}
uint32_t ReleaseMutex(uint32_t h) { auto m = handles().as<MutexObject>(h); return m && m->unlock(current_thread_id()); }
uint32_t TerminateThread(uint32_t, uint32_t) { return 1; }      // the network threads end by themselves when their sockets close
uint32_t SetEvent(uint32_t h) { auto e = handles().as<EventObject>(h); if (!e) return 0; e->set(); return 1; }
uint32_t ResetEvent(uint32_t h) { auto e = handles().as<EventObject>(h); if (!e) return 0; e->reset(); return 1; }
uint32_t WaitForSingleObject(uint32_t h, uint32_t ms) { return wait_objects({&h, 1}, false, ms); }
uint32_t WaitForMultipleObjects(uint32_t n, const uint32_t* h, uint32_t all, uint32_t ms) { return wait_objects({h, n}, all, ms); }

// A fair ticket lock. Windows 2000 handed critical sections over in arrival order; with an unfair lock the drawing
// thread re-acquires the menu lock for whole frames and starves the window thread, which delays mouse input.
struct CriticalSection { uint32_t debug, reserved, recursion, owner, next, serving; };
static_assert(sizeof(CriticalSection) == 24);
void InitializeCriticalSection(CriticalSection* c) { *c = {}; }
void DeleteCriticalSection(CriticalSection* c) { *c = {}; }
void EnterCriticalSection(CriticalSection* c) {
    const uint32_t me = current_thread_id();
    if (std::atomic_ref(c->owner).load(std::memory_order_relaxed) == me) { ++c->recursion; return; }
    const uint32_t ticket = std::atomic_ref(c->next).fetch_add(1);
    for (uint32_t s; (s = std::atomic_ref(c->serving).load(std::memory_order_acquire)) != ticket;)
        syscall(SYS_futex, &c->serving, FUTEX_WAIT_PRIVATE, s, nullptr, nullptr, 0);
    std::atomic_ref(c->owner).store(me, std::memory_order_relaxed);
    c->recursion = 1;
}
void LeaveCriticalSection(CriticalSection* c) {
    if (std::atomic_ref(c->owner).load(std::memory_order_relaxed) != current_thread_id()) return;
    if (--c->recursion) return;
    std::atomic_ref(c->owner).store(0, std::memory_order_relaxed);
    const uint32_t now = std::atomic_ref(c->serving).fetch_add(1, std::memory_order_seq_cst) + 1;
    if (std::atomic_ref(c->next).load(std::memory_order_seq_cst) != now) syscall(SYS_futex, &c->serving, FUTEX_WAKE_PRIVATE, 1 << 30, nullptr, nullptr, 0);
}
int32_t InterlockedIncrement(int32_t* v) { return std::atomic_ref(*v).fetch_add(1) + 1; }
int32_t InterlockedDecrement(int32_t* v) { return std::atomic_ref(*v).fetch_sub(1) - 1; }

std::mutex g_tls_mutex;
uint32_t g_tls_next = 0;
thread_local std::array<uint32_t, 64> t_tls{};
uint32_t TlsAlloc() { std::lock_guard l(g_tls_mutex); return g_tls_next < 64 ? g_tls_next++ : ~0u; }
uint32_t TlsGetValue(uint32_t i) { set_last_error(0); return i < 64 ? t_tls[i] : 0; }
uint32_t TlsSetValue(uint32_t i, uint32_t v) { if (i >= 64) return 0; t_tls[i] = v; return 1; }
uint32_t TlsFree(uint32_t) { return 1; }

// ---- time ------------------------------------------------------------------------------------------------
constexpr int64_t kFrequency = 3'579'545; // the ACPI timer every contemporary machine reported
uint32_t QueryPerformanceFrequency(int64_t* f) { *f = kFrequency; return 1; }
uint32_t QueryPerformanceCounter(int64_t* c) {
    const int64_t ns = monotonic_ns() - g_epoch + 60'000'000'000LL;
    *c = ns / 1'000'000'000 * kFrequency + ns % 1'000'000'000 * kFrequency / 1'000'000'000;
    return 1;
}
struct SystemTime { uint16_t year, month, weekday, day, hour, minute, second, ms; };
void GetLocalTime(SystemTime* s) {
    timespec t; clock_gettime(CLOCK_REALTIME, &t);
    tm v; localtime_r(&t.tv_sec, &v);
    *s = {uint16_t(v.tm_year + 1900), uint16_t(v.tm_mon + 1), uint16_t(v.tm_wday), uint16_t(v.tm_mday), uint16_t(v.tm_hour), uint16_t(v.tm_min), uint16_t(v.tm_sec), uint16_t(t.tv_nsec / 1'000'000)};
}
void GetSystemTime(SystemTime* s) {
    timespec t; clock_gettime(CLOCK_REALTIME, &t);
    tm v; gmtime_r(&t.tv_sec, &v);
    *s = {uint16_t(v.tm_year + 1900), uint16_t(v.tm_mon + 1), uint16_t(v.tm_wday), uint16_t(v.tm_mday), uint16_t(v.tm_hour), uint16_t(v.tm_min), uint16_t(v.tm_sec), uint16_t(t.tv_nsec / 1'000'000)};
}
uint32_t SetSystemTime(const SystemTime*) { set_last_error(1314); return 0; }  // the game never gets to change the clock
uint32_t SetLocalTime(const SystemTime*) { set_last_error(1314); return 0; }
uint32_t GetTimeZoneInformation(uint8_t* z) {
    std::memset(z, 0, 172);
    const time_t now = time(nullptr);
    tm v; localtime_r(&now, &v);
    const int32_t bias = int32_t(-v.tm_gmtoff / 60);
    std::memcpy(z, &bias, 4);
    return 0;
}

// ---- resources -------------------------------------------------------------------------------------------
// Handles are the address of the 16-byte resource data entry.
uint32_t find_resource_dir(addr base, addr dir, const char* key) {
    const uint32_t named = ref<uint16_t>(dir + 12), ids = ref<uint16_t>(dir + 14);
    const uint32_t id = to_guest(key);
    for (uint32_t i = 0; i < named + ids; ++i) {
        const uint32_t name = ref<uint32_t>(dir + 16 + i * 8), child = ref<uint32_t>(dir + 20 + i * 8);
        bool match = !key;
        if (key && id < 0x10000) match = name == id;
        else if (key && (name >> 31)) {
            const addr s = base + (name & 0x7fffffff);
            const uint32_t n = ref<uint16_t>(s);
            match = std::strlen(key) == n;
            for (uint32_t k = 0; match && k < n; ++k) match = toupper(key[k]) == toupper(ref<uint16_t>(s + 2 + k * 2));
        }
        if (match) return child;
    }
    return 0;
}
uint32_t FindResourceA(uint32_t module, const char* name, const char* type) {
    const addr image = module ? module : find_module("")->base;
    const addr nt = image + ref<uint32_t>(image + 0x3c);
    const addr base = image + ref<uint32_t>(nt + 24 + 96 + 16);
    uint32_t at = find_resource_dir(base, base, type);
    if (at >> 31) at = find_resource_dir(base, base + (at & 0x7fffffff), name);
    if (at >> 31) at = find_resource_dir(base, base + (at & 0x7fffffff), nullptr);
    if (!at) { set_last_error(1814); return 0; }
    return base + at;
}
uint32_t LoadResource(uint32_t module, uint32_t res) { return res ? (module ? module : find_module("")->base) + ref<uint32_t>(res) : 0; }
uint32_t LockResource(uint32_t data) { return data; }
uint32_t SizeofResource(uint32_t, uint32_t res) { return res ? ref<uint32_t>(res + 4) : 0; }


// ---- drives and configuration files -----------------------------------------------------------------------
// C: holds the game, D: is its disc.
uint32_t GetDriveTypeA(const char* root) { const char c = root && root[0] ? char(root[0] | 32) : 'c'; return c == 'c' ? 3 : c == 'd' ? 5 : 1; }
uint32_t GetVolumeInformationA(const char* root, char* name, uint32_t room, uint32_t* serial, uint32_t* component, uint32_t* flags, char* system, uint32_t system_room) {
    const uint32_t type = GetDriveTypeA(root);
    if (type == 1) { set_last_error(3); return 0; }
    const auto give = [](char* out, uint32_t n, const char* s) { if (out && n) { std::strncpy(out, s, n - 1); out[n - 1] = 0; } };
    give(name, room, type == 5 ? "Hooligans" : "");
    give(system, system_room, type == 5 ? "CDFS" : "NTFS");
    if (serial) *serial = 0x13131313;
    if (component) *component = 255;
    if (flags) *flags = 0;
    return 1;
}
struct Ini { std::vector<std::string> lines; };
std::mutex g_ini_mutex;
std::string trim(std::string_view s) { while (!s.empty() && isspace(uint8_t(s.front()))) s.remove_prefix(1); while (!s.empty() && isspace(uint8_t(s.back()))) s.remove_suffix(1); return std::string(s); }
bool same(std::string_view a, std::string_view b) { return a.size() == b.size() && strncasecmp(a.data(), b.data(), a.size()) == 0; }
Ini read_ini(const char* file) {
    Ini ini;
    std::ifstream in(host_path(file, false), std::ios::binary);
    for (std::string line; std::getline(in, line);) { if (line.ends_with('\r')) line.pop_back(); ini.lines.push_back(std::move(line)); }
    return ini;
}
// Index of the key's line, or of the line where it belongs; found tells which. npos: no such section.
size_t find_key(const Ini& ini, std::string_view section, std::string_view key, bool& found) {
    found = false;
    for (size_t i = 0; i < ini.lines.size(); ++i) {
        const std::string head = trim(ini.lines[i]);
        if (head.size() < 2 || head.front() != '[' || head.back() != ']' || !same(trim(std::string_view(head).substr(1, head.size() - 2)), section)) continue;
        size_t last = i + 1;
        for (size_t k = i + 1; k < ini.lines.size(); ++k) {
            const std::string line = trim(ini.lines[k]);
            if (line.starts_with('[')) break;
            if (!line.empty()) last = k + 1;
            const auto eq = line.find('=');
            if (eq != line.npos && !line.starts_with(';') && same(trim(std::string_view(line).substr(0, eq)), key)) { found = true; return k; }
        }
        return last;
    }
    return std::string::npos;
}
uint32_t give_string(const std::string& s, char* out, uint32_t room) {
    if (!room) return 0;
    const uint32_t n = std::min(uint32_t(s.size()), room - 1);
    std::memcpy(out, s.data(), n);
    out[n] = 0;
    return n;
}
uint32_t GetPrivateProfileStringA(const char* section, const char* key, const char* fallback, char* out, uint32_t room, const char* file) {
    std::lock_guard l(g_ini_mutex);
    std::string v = fallback ? fallback : "";
    if (!section || !key) return give_string("", out, room); // listing is not used by the game
    const Ini ini = read_ini(file);
    bool found;
    const size_t at = find_key(ini, section, key, found);
    if (found) {
        v = trim(std::string_view(ini.lines[at]).substr(ini.lines[at].find('=') + 1));
        if (v.size() >= 2 && (v.front() == '"' || v.front() == '\'') && v.back() == v.front()) v = v.substr(1, v.size() - 2);
    }
    return give_string(v, out, room);
}
uint32_t WritePrivateProfileStringA(const char* section, const char* key, const char* value, const char* file) {
    std::lock_guard l(g_ini_mutex);
    if (!section || !key) return 1;
    Ini ini = read_ini(file);
    bool found;
    size_t at = find_key(ini, section, key, found);
    if (!value) { if (found) ini.lines.erase(ini.lines.begin() + ptrdiff_t(at)); }
    else {
        const std::string line = std::string(key) + "=" + value;
        if (found) ini.lines[at] = line;
        else if (at == std::string::npos) { ini.lines.push_back("[" + std::string(section) + "]"); ini.lines.push_back(line); }
        else ini.lines.insert(ini.lines.begin() + ptrdiff_t(at), line);
    }
    const auto path = host_path(file, true);
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    for (const auto& s : ini.lines) out << s << "\r\n";
    out.flush();
    if (path.empty() || !out) { set_last_error(5); return 0; }
    return 1;
}
uint32_t GetProfileStringA(const char*, const char*, const char* fallback, char* out, uint32_t room) { return give_string(fallback ? fallback : "", out, room); } // only asks for a printer

// ---- movable memory: a handle is the block itself -------------------------------------------------------------
addr GlobalAlloc(uint32_t flags, uint32_t n) { return alloc(n, flags & 0x40); }
uint32_t GlobalFree(addr p) { guest::free(p); return 0; }
uint32_t GlobalSize(addr p) { return uint32_t(alloc_size(p)); }
uint32_t GlobalUnlock(addr) { return 0; }

void OutputDebugStringA(const char* s) { log::debug(Cat::Compat, "debug output: {}", s); }
} // namespace

std::span<const uint8_t> find_resource(uint32_t module, const char* name, const char* type) {
    const uint32_t r = FindResourceA(module, name, type);
    return r ? std::span<const uint8_t>(ptr<uint8_t>(LoadResource(module, r)), SizeofResource(module, r)) : std::span<const uint8_t>{};
}
uint32_t now_ms() { return uint32_t((monotonic_ns() - g_epoch) / 1'000'000 + 60'000); }
uint32_t clock_ms() { return now_ms(); }
void sleep_until_ms(uint32_t due) {
    while (!has_exited()) {
        const int64_t left = int32_t(due - now_ms());
        if (left <= 0) return;
        const int64_t target = left > 50 ? monotonic_ns() + 50'000'000 : g_epoch + (int64_t((monotonic_ns() - g_epoch) / 1'000'000) + left) * 1'000'000;
        const timespec t{time_t(target / 1'000'000'000), long(target % 1'000'000'000)};
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &t, nullptr);
    }
}

void register_kernel32() {
    constexpr const char* k = "kernel32";
    HGN_EXPORT(k, GetVersion); HGN_EXPORT(k, GetVersionExA); HGN_EXPORT(k, GetCommandLineA); HGN_EXPORT(k, GetStartupInfoA);
    HGN_EXPORT(k, GetModuleHandleA); HGN_EXPORT(k, LoadLibraryA); HGN_EXPORT(k, FreeLibrary); HGN_EXPORT(k, GetProcAddress); HGN_EXPORT(k, GetModuleFileNameA);
    HGN_EXPORT(k, GetEnvironmentStrings); HGN_EXPORT(k, GetEnvironmentStringsW); HGN_EXPORT(k, FreeEnvironmentStringsA); HGN_EXPORT(k, FreeEnvironmentStringsW);
    HGN_EXPORT(k, GetEnvironmentVariableA); HGN_EXPORT(k, SetEnvironmentVariableA);
    HGN_EXPORT(k, GetCurrentProcess); HGN_EXPORT(k, GetCurrentThread); HGN_EXPORT(k, GetCurrentProcessId); HGN_EXPORT(k, GetCurrentThreadId);
    HGN_EXPORT(k, ExitProcess); HGN_EXPORT(k, TerminateProcess); HGN_EXPORT(k, GetLastError); HGN_EXPORT(k, SetLastError); HGN_EXPORT(k, SetErrorMode);
    HGN_EXPORT(k, SetUnhandledExceptionFilter); HGN_EXPORT(k, UnhandledExceptionFilter); HGN_EXPORT(k, IsBadCodePtr);
    { const addr check = bad_pointer_code(); export_symbol(k, "IsBadReadPtr", check); export_symbol(k, "IsBadWritePtr", check); }
    HGN_EXPORT(k, GlobalMemoryStatus); HGN_EXPORT(k, IsProcessorFeaturePresent);
    HGN_EXPORT(k, HeapCreate); HGN_EXPORT(k, HeapDestroy); HGN_EXPORT(k, HeapAlloc); HGN_EXPORT(k, HeapReAlloc); HGN_EXPORT(k, HeapFree); HGN_EXPORT(k, HeapSize);
    HGN_EXPORT(k, VirtualAlloc); HGN_EXPORT(k, VirtualFree);
    HGN_EXPORT(k, CreateThread); HGN_EXPORT(k, ResumeThread); HGN_EXPORT(k, ExitThread); HGN_EXPORT(k, CloseHandle); HGN_EXPORT(k, Sleep);
    HGN_EXPORT(k, CreateEventA); HGN_EXPORT(k, SetEvent); HGN_EXPORT(k, ResetEvent); HGN_EXPORT(k, WaitForSingleObject); HGN_EXPORT(k, WaitForMultipleObjects);
    HGN_EXPORT(k, InitializeCriticalSection); HGN_EXPORT(k, DeleteCriticalSection); HGN_EXPORT(k, EnterCriticalSection); HGN_EXPORT(k, LeaveCriticalSection);
    HGN_EXPORT(k, InterlockedIncrement); HGN_EXPORT(k, InterlockedDecrement);
    HGN_EXPORT(k, TlsAlloc); HGN_EXPORT(k, TlsGetValue); HGN_EXPORT(k, TlsSetValue); HGN_EXPORT(k, TlsFree);
    HGN_EXPORT(k, QueryPerformanceFrequency); HGN_EXPORT(k, QueryPerformanceCounter); HGN_EXPORT(k, GetLocalTime); HGN_EXPORT(k, GetTimeZoneInformation);
    HGN_EXPORT(k, FindResourceA); HGN_EXPORT(k, LoadResource); HGN_EXPORT(k, LockResource); HGN_EXPORT(k, SizeofResource);
    HGN_EXPORT(k, OutputDebugStringA); HGN_EXPORT(k, CreateMutexA); HGN_EXPORT(k, ReleaseMutex); HGN_EXPORT(k, TerminateThread);
    HGN_EXPORT(k, GetSystemTime); HGN_EXPORT(k, SetSystemTime); HGN_EXPORT(k, SetLocalTime); HGN_EXPORT(k, GetDriveTypeA); HGN_EXPORT(k, GetVolumeInformationA);
    HGN_EXPORT(k, GetPrivateProfileStringA); HGN_EXPORT(k, WritePrivateProfileStringA); HGN_EXPORT(k, GetProfileStringA);
    HGN_EXPORT(k, GlobalAlloc); HGN_EXPORT(k, GlobalFree); HGN_EXPORT(k, GlobalSize); HGN_EXPORT(k, GlobalUnlock);
}

void install(const Options& o, Host& host) {
    init_memory();
    g_options = o;
    g_host = &host;
    register_kernel32();
    register_files();
    register_locale();
    register_user32();
    register_gdi32();
    register_misc();
    register_winmm();
    register_winsock();
    register_ddraw();
    register_dsound();
}
void shutdown() { shutdown_audio(); }
} // namespace hgn::win32
