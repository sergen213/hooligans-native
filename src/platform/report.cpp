#include "platform/report.h"
#include "platform/files.h"
#include "platform/settings.h"
#include "platform/text.h"
#include <array>
#include <cstdlib>

namespace hgn::platform {
namespace {
constexpr const char* kFile = "Debug.txt";
addr g_file = 0;
DebugMode g_mode = DebugMode::Off;
int32_t g_level = 1;
constexpr int32_t kAlways = -1;
int32_t g_flush = kAlways, g_until_flush = 0;     // after so many messages the file is really written; 0: only at the end

void read_settings(const Settings& settings) {
    if (const auto flush = settings.text("Debug", "Flush"); flush && !same_text(*flush, "Always")) {
        g_flush = same_text(*flush, "Off") || same_text(*flush, "False") ? 0 : std::max(std::atoi(flush->c_str()), kAlways);
        g_until_flush = std::max(g_flush, 0);
    }
    constexpr std::array kLevels = {"Minimum", "Standard", "Medium", "Extended", "Maximum"};
    const auto level = settings.text("Debug", "Level");
    for (size_t i = 0; level && i < kLevels.size(); ++i) if (same_text(*level, kLevels[i])) g_level = int32_t(i);
}
} // namespace

void open_debug_file(DebugMode standard) {
    const Settings settings;
    read_settings(settings);
    const auto mode = settings.text("Debug", "Mode");
    g_mode = mode && same_text(*mode, "Overwrite") ? DebugMode::Overwrite : mode && same_text(*mode, "Append") ? DebugMode::Append : standard;
    if (g_mode == DebugMode::Overwrite) g_file = open_file(kFile, kWrite, kCreate, 0);
    else if (g_mode == DebugMode::Append && (g_file = open_file(kFile, kWrite, kExistingOrCreate, 0))) seek_file(g_file, 0, kFromEnd);
    if (!g_file) g_mode = DebugMode::Off;
}
void close_debug_file() {
    if (g_file) close_file(g_file);
    g_file = 0;
}
bool debug_file_open() { return g_file != 0; }
void write_debug(std::string_view text) {
    if (!g_file) return;
    std::string lines;
    for (const char c : text) {
        if (c == '\n') lines += '\r';
        lines += c;
    }
    write_all(g_file, lines.data(), uint32_t(lines.size()));
    if (g_flush == 0) return;
    if (g_until_flush) { --g_until_flush; return; }
    flush_file(g_file);
    g_until_flush = std::max(g_flush, 0);
}
DebugMode get_debug_mode() { return g_mode; }
int32_t get_debug_level() { return g_level; }
void debug_message(const char* text) { if (text) write_debug(text); }
} // namespace hgn::platform
