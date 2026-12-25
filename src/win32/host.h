#pragma once
// Boundary between the guest's Windows API (guest threads) and the application (main thread).
#include "platform/events.h"
#include "platform/text.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace hgn::win32 {
struct Frame { const uint8_t* pixels; int width, height, pitch /* bytes */, bpp /* 16: RGB565, 32: XRGB8888 */; };

// Implemented by the application. Called on guest threads; implementations copy what they keep and return quickly.
class Host {
public:
    virtual ~Host() = default;
    virtual void present(const Frame&) = 0;                   // the primary surface changed
    virtual void set_cursor(uint32_t cursor) = 0;             // 0 = hidden, 0x7f00 arrow, 0x7f02 hourglass
    virtual void warp_mouse(int x, int y) = 0;                // game coordinates
    virtual int message_box(std::string_view text, std::string_view caption, uint32_t flags) = 0; // blocks; UTF-8
};

struct Options {
    std::filesystem::path game_dir;    // read-only original data
    std::filesystem::path overlay_dir; // everything the game writes; shadows game_dir
    std::filesystem::path registry_file;
    int screen_width = 800, screen_height = 600;
    int master_volume = 100, music_volume = 100, effects_volume = 100;
    std::string audio_device;
};

void install(const Options&, Host&);   // registers every export; call before loading the executable
void shutdown();                       // stops audio and flushes the registry
void set_volumes(int master, int music, int effects);
void set_audio_paused(bool);

// Input from the application, in game coordinates. Safe from any thread.
using platform::Button;
using platform::post_mouse_move, platform::post_mouse_button, platform::post_mouse_wheel, platform::post_key, platform::post_text, platform::post_control_char;
using platform::post_focus, platform::post_close, platform::post_task, platform::key_down;
void receive_event(platform::Event&&);                       // for the original XIIIGame.dll: becomes a message of its window
bool window_ready();

// Text conversion between the game's code page 1252 and UTF-8.
using platform::to_utf8;
using platform::to_cp1252;

// Guest path ("save\\save0.x13", "C:\\Hooligans\\...") to a host path; empty when outside the game drive.
std::filesystem::path host_path(std::string_view guest_path, bool for_write);
} // namespace hgn::win32
