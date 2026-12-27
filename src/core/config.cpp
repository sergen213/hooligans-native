#include "core/config.h"
#include "core/atomic_file.h"
#include "core/log.h"
#include <algorithm>
#include <charconv>
#include <cmath>
#include <fstream>
#include <type_traits>

namespace fs = std::filesystem;
namespace hgn {
namespace {
std::string_view trim(std::string_view s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    return a == s.npos ? std::string_view{} : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

template <class E> struct Names;
template <> struct Names<Backend> { static constexpr std::string_view v[] = {"auto", "vulkan", "opengl"}; };
template <> struct Names<WindowMode> { static constexpr std::string_view v[] = {"windowed", "borderless", "fullscreen"}; };
template <> struct Names<Aspect> { static constexpr std::string_view v[] = {"original", "wide"}; };
template <> struct Names<Filter> { static constexpr std::string_view v[] = {"nearest", "smooth", "integer"}; };
template <> struct Names<Cursor> { static constexpr std::string_view v[] = {"original", "native"}; };

struct Reader {
    const IniFile& ini;
    template <class T> void operator()(std::string_view key, T& out, double lo = 0, double hi = 0) const {
        const std::string text = ini.get(key, "\x01");
        if (text == "\x01") return;
        if constexpr (std::is_same_v<T, std::string>) out = text;
        else if constexpr (std::is_same_v<T, fs::path>) out = fs::path(text);
        else if constexpr (std::is_same_v<T, bool>) {
            if (text == "true" || text == "1" || text == "yes") out = true;
            else if (text == "false" || text == "0" || text == "no") out = false;
            else log::warn(log::Cat::App, "config: ignoring {}={}", key, text);
        }
        else if constexpr (std::is_enum_v<T>) {
            for (size_t i = 0; i < std::size(Names<T>::v); ++i)
                if (text == Names<T>::v[i]) { out = T(i); return; }
            log::warn(log::Cat::App, "config: ignoring {}={}", key, text);
        } else {
            T value{};
            const auto [p, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
            if (ec != std::errc{} || p != text.data() + text.size() || !std::isfinite(double(value))) { log::warn(log::Cat::App, "config: ignoring {}={}", key, text); return; }
            out = hi > lo ? std::clamp(value, T(lo), T(hi)) : value;
        }
    }
};
struct Writer {
    IniFile& ini;
    template <class T> void operator()(std::string_view key, const T& v, double = 0, double = 0) const {
        if constexpr (std::is_same_v<T, std::string>) ini.set(key, v);
        else if constexpr (std::is_same_v<T, fs::path>) ini.set(key, v.string());
        else if constexpr (std::is_same_v<T, bool>) ini.set(key, v ? "true" : "false");
        else if constexpr (std::is_enum_v<T>) ini.set(key, std::string(Names<T>::v[int(v)]));
        else ini.set(key, std::format("{}", v));
    }
};
constexpr int kAutosaveMinutes = 5;
template <class S, class V> void visit(S& s, V&& f) {
    f("game.directory", s.game_dir); f("game.saves", s.save_dir);
    f("display.renderer", s.renderer); f("display.window_mode", s.window_mode);
    f("display.width", s.width, 0, 16384); f("display.height", s.height, 0, 16384); f("display.display", s.display, 0, 64);
    f("display.aspect", s.aspect); f("display.game_height", s.game_height, 480, 960); f("display.filter", s.filter); f("display.repair_scenery", s.repair_scenery); f("display.cast_shadows", s.cast_shadows);
    f("display.smooth_movement", s.smooth_movement); f("display.health_bars", s.health_bars); f("display.action_names", s.action_names);
    f("display.vsync", s.vsync); f("display.fps_limit", s.fps_limit, 0, 1000); f("display.background_fps", s.background_fps, 1, 1000);
    f("audio.master", s.master_volume, 0, 100); f("audio.music", s.music_volume, 0, 100); f("audio.effects", s.effects_volume, 0, 100); f("audio.device", s.audio_device);
    f("input.cursor", s.cursor); f("input.confine_cursor", s.confine_cursor);
    f("input.mouse_sensitivity", s.mouse_sensitivity, 0.1, 10); f("input.edge_scroll", s.edge_scroll); f("input.smooth_scroll", s.smooth_scroll);
    f("input.wheel_zoom", s.wheel_zoom); f("input.easy_selection", s.easy_selection); f("gameplay.speed_keys", s.speed_keys);
    f("input.scroll_speed", s.scroll_speed, 10, 1000); f("input.controller", s.controller);
    f("gameplay.skip_intro", s.skip_intro); f("gameplay.tutorial_hint", s.tutorial_hint);
    f("gameplay.quick_save", s.quick_save); f("gameplay.autosave_minutes", s.autosave_minutes, 0, 60);
    f("launcher.skip", s.skip_launcher); f("launcher.language", s.launcher_language); f("launcher.theme", s.launcher_theme);
    f("debug.log_level", s.log_level); f("debug.overlay", s.overlay);
}
} // namespace

bool IniFile::load(const fs::path& p) {
    std::ifstream in(p);
    if (!in) return false;
    std::string line, section;
    while (std::getline(in, line)) {
        const auto t = trim(line);
        if (t.empty() || t[0] == '#' || t[0] == ';') continue;
        if (t.front() == '[' && t.back() == ']') { section = trim(t.substr(1, t.size() - 2)); continue; }
        const auto eq = t.find('=');
        if (eq == t.npos || eq == 0) { log::warn(log::Cat::App, "config: dropping damaged line '{}'", t); continue; }
        values_[section + "." + std::string(trim(t.substr(0, eq)))] = trim(t.substr(eq + 1));
    }
    return true;
}
bool IniFile::save(const fs::path& p) const {
    std::string out, section = "\x01";
    for (const auto& [key, value] : values_) {
        const auto dot = key.find('.');
        if (key.substr(0, dot) != section) { section = key.substr(0, dot); out += '[' + section + "]\n"; }
        out += key.substr(dot + 1) + " = " + value + '\n';
    }
    return write_file_atomic(p, out);
}
std::string IniFile::get(std::string_view key, std::string_view fallback) const {
    const auto it = values_.find(key);
    return it == values_.end() ? std::string(fallback) : it->second;
}

Settings Settings::load(const fs::path& p) {
    IniFile ini;
    ini.load(p);
    Settings s;
    visit(s, Reader{ini});
    // An older file: whoever chose the hardware pointer wants the improvements that came later, too.
    const auto add_later = [&](std::string_view key, bool& setting) { if (ini.get(key).empty()) setting = s.cursor == Cursor::Native; };
    add_later("input.smooth_scroll", s.smooth_scroll);
    add_later("display.cast_shadows", s.cast_shadows);
    add_later("gameplay.tutorial_hint", s.tutorial_hint);
    add_later("display.smooth_movement", s.smooth_movement);
    add_later("display.health_bars", s.health_bars);
    add_later("display.action_names", s.action_names);
    add_later("gameplay.quick_save", s.quick_save);
    add_later("gameplay.speed_keys", s.speed_keys);
    add_later("input.wheel_zoom", s.wheel_zoom);
    add_later("input.easy_selection", s.easy_selection);
    if (ini.get("gameplay.autosave_minutes").empty() && s.cursor == Cursor::Native) s.autosave_minutes = kAutosaveMinutes;
    return s;
}
bool Settings::save(const fs::path& p) const {
    IniFile ini;
    ini.load(p);
    visit(*this, Writer{ini});
    return ini.save(p);
}
void Settings::apply_classic() {
    aspect = Aspect::Original; game_height = 600; filter = Filter::Nearest; repair_scenery = false;
    cursor = Cursor::Original; edge_scroll = true; smooth_scroll = false; scroll_speed = 100; cast_shadows = tutorial_hint = false;
    smooth_movement = health_bars = action_names = quick_save = speed_keys = wheel_zoom = easy_selection = false; autosave_minutes = 0;
}
void Settings::apply_enhanced() {
    aspect = Aspect::Wide; game_height = 720; filter = Filter::Smooth; repair_scenery = true;
    cursor = Cursor::Native; smooth_scroll = true; cast_shadows = tutorial_hint = true;
    smooth_movement = health_bars = action_names = quick_save = speed_keys = wheel_zoom = easy_selection = true; autosave_minutes = kAutosaveMinutes;
}
} // namespace hgn
