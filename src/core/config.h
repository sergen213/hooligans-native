#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace hgn {
// Flat "section.key" -> value store in INI form. Unknown keys survive a load/save round trip, a damaged
// line is dropped with a warning, and save() replaces the file atomically. Both the launcher and the game
// use the typed Settings below; add new options there, never as ad-hoc string keys.
class IniFile {
public:
    bool load(const std::filesystem::path&);
    bool save(const std::filesystem::path&) const;
    std::string get(std::string_view key, std::string_view fallback = {}) const;
    void set(std::string_view key, std::string value) { values_[std::string(key)] = std::move(value); }
private:
    std::map<std::string, std::string, std::less<>> values_;
};

enum class Backend { Auto, Vulkan, OpenGL };
enum class WindowMode { Windowed, Borderless, Fullscreen };
enum class Aspect { Original, Wide };            // Original = pillarboxed 4:3; Wide = fill any aspect ratio, never stretched
enum class Filter { Nearest, Smooth, Integer };
enum class Cursor { Original, Native };          // Original = drawn by the game; Native = the desktop's hardware pointer

struct Settings {
    std::filesystem::path game_dir;               // imported or user-selected installation
    std::filesystem::path save_dir;               // empty = Paths::saves()

    Backend renderer = Backend::Auto;
    WindowMode window_mode = WindowMode::Borderless;
    int width = 0, height = 0;                    // windowed size; 0 = pick from the desktop
    int display = 0;
    Aspect aspect = Aspect::Original;             // shape of the game's picture: 4:3, or that of the window
    int game_height = 600;                        // lines of the game's picture, 480 to 960 because the smallest map has 960; the width follows from aspect
    Filter filter = Filter::Nearest;
    bool repair_scenery = false;                  // show buildings and benches that the original loses after loading a game
    bool cast_shadows = false;                    // of houses, vehicles and people; the original has only dark spots under people
    bool smooth_movement = false;                 // people and vehicles glide between two steps
    bool health_bars = false;                     // for who is under the mouse, and for all while Tab is held; with an outline
    bool action_names = false;                    // beside the icons of the menu that the right button opens
    bool vsync = true;
    int fps_limit = 0;                            // 0 = uncapped (vsync still applies)
    int background_fps = 30;

    int master_volume = 100, music_volume = 100, effects_volume = 100;
    std::string audio_device;                     // empty = system default

    Cursor cursor = Cursor::Original;
    bool confine_cursor = true;                   // keep the pointer in the game window while it has the focus
    double mouse_sensitivity = 1.0;
    bool edge_scroll = true;                      // the original always scrolls at the edge
    bool smooth_scroll = false;                   // the city moves with every picture of the screen, not 12 times a second
    bool wheel_zoom = false;                      // the wheel enlarges the city, not the panels
    bool easy_selection = false;                  // a left click beside a person takes him
    int scroll_speed = 100;                       // percent of the speed set inside the game
    bool controller = false;

    bool tutorial_hint = false;                   // when the tutorial refuses an order: that F8 ends it
    bool speed_keys = false;                      // pause, faster, slower; alone only
    bool quick_save = false;                      // F5 and F9 in a mission
    int autosave_minutes = 0;                     // of play; 0 = off
    bool skip_intro = false;
    bool skip_launcher = false;
    std::string launcher_language;                // "en", "de", "tr"; empty = desktop locale
    std::string launcher_theme;                   // "light", "dark"; empty = follow the desktop
    std::string log_level = "info";
    bool overlay = false;

    static Settings load(const std::filesystem::path&);
    bool save(const std::filesystem::path&) const; // keeps unknown keys already in the file
    // Presentation only: neither touches anything the simulation or a saved game depends on.
    void apply_classic();
    void apply_enhanced();
};
} // namespace hgn
