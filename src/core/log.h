#pragma once
#include <exception>
#include <filesystem>
#include <format>
#include <string_view>

namespace hgn::log {
enum class Level { Trace, Debug, Info, Warn, Error, Off };
enum class Cat { App, Installer, Filesystem, Compat, DirectDraw, Renderer, Input, Camera, Audio, Video, Resources, Timing, Simulation, Missions, Saves, Localization, Network, Performance };

void set_level(Level);
bool set_level(std::string_view name);
// Also append to this file; the previous log is kept as <file>.1.
void open_file(const std::filesystem::path&);
bool enabled(Level);
void write(Level, Cat, std::string_view);

template <class... A> void trace(Cat c, std::format_string<A...> f, A&&... a) { if (enabled(Level::Trace)) write(Level::Trace, c, std::format(f, std::forward<A>(a)...)); }
template <class... A> void debug(Cat c, std::format_string<A...> f, A&&... a) { if (enabled(Level::Debug)) write(Level::Debug, c, std::format(f, std::forward<A>(a)...)); }
template <class... A> void info(Cat c, std::format_string<A...> f, A&&... a) { if (enabled(Level::Info)) write(Level::Info, c, std::format(f, std::forward<A>(a)...)); }
template <class... A> void warn(Cat c, std::format_string<A...> f, A&&... a) { if (enabled(Level::Warn)) write(Level::Warn, c, std::format(f, std::forward<A>(a)...)); }
template <class... A> void error(Cat c, std::format_string<A...> f, A&&... a) { if (enabled(Level::Error)) write(Level::Error, c, std::format(f, std::forward<A>(a)...)); }
} // namespace hgn::log

namespace hgn {
// Replaces a catch that only notes the operation and rethrows. Never consumes the exception.
class LogOnUnwind {
public:
    explicit LogOnUnwind(const char* operation, const char* detail = nullptr) noexcept : operation_(operation), detail_(detail) {}
    LogOnUnwind(const LogOnUnwind&) = delete;
    LogOnUnwind& operator=(const LogOnUnwind&) = delete;
    ~LogOnUnwind() noexcept;

private:
    const char* operation_;
    const char* detail_;
    const int exceptions_ = std::uncaught_exceptions();
};
} // namespace hgn
