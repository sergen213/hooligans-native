#include "core/log.h"
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>

namespace hgn::log {
namespace {
std::atomic<Level> g_level{Level::Info};
std::mutex g_mutex;
std::FILE* g_file = nullptr;
const auto g_start = std::chrono::steady_clock::now();
constexpr const char* kLevels[] = {"trace", "debug", "info", "warn", "error", "off"};
constexpr const char* kCats[] = {"app", "installer", "filesystem", "compat", "directdraw", "renderer", "input", "camera", "audio", "video", "resources", "timing", "simulation", "missions", "saves", "localization", "network", "performance"};
} // namespace

void set_level(Level l) { g_level = l; }
bool set_level(std::string_view name) {
    for (int i = 0; i < 6; ++i)
        if (name == kLevels[i]) { g_level = Level(i); return true; }
    return false;
}
void open_file(const std::filesystem::path& p) {
    std::error_code ec;
    std::filesystem::create_directories(p.parent_path(), ec);
    std::filesystem::rename(p, p.string() + ".1", ec);
    std::lock_guard lock(g_mutex);
    if (g_file) std::fclose(g_file);
    g_file = std::fopen(p.c_str(), "we");
}
bool enabled(Level l) { return l >= g_level.load(std::memory_order_relaxed); }
void write(Level l, Cat c, std::string_view text) {
    const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count();
    const auto line = std::format("[{:10.4f}] {:5} {:12} {}\n", t, kLevels[int(l)], kCats[int(c)], text);
    std::lock_guard lock(g_mutex);
    std::fwrite(line.data(), 1, line.size(), stderr);
    if (g_file) { std::fwrite(line.data(), 1, line.size(), g_file); std::fflush(g_file); }
}
} // namespace hgn::log

hgn::LogOnUnwind::~LogOnUnwind() noexcept {
    if (std::uncaught_exceptions() <= exceptions_ || !log::enabled(log::Level::Error)) return;
    // The operation itself may have failed to allocate. Don't allocate a formatted string here.
    const double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - log::g_start).count();
    const auto report = [&](std::FILE* stream) {
        std::fprintf(stream, "[%10.4f] error compat       Exception while %s%s%s\n",
                     elapsed, operation_, detail_ ? ": " : "", detail_ ? detail_ : "");
    };
    std::lock_guard lock(log::g_mutex);
    report(stderr);
    if (log::g_file) {
        report(log::g_file);
        std::fflush(log::g_file);
    }
}
