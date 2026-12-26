#pragma once
// What the game needs from the application around it: a place for its pictures and sounds, and a way to tell the player something.
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace hgn::audio { class Mixer; }
namespace hgn::platform {
struct Frame { const uint8_t* pixels; int width, height, pitch /* bytes */, bpp /* 16: RGB565, 32: XRGB8888 */; };

// Implemented by the application. Called on threads of the game; implementations copy what they keep and return quickly.
class Host {
public:
    virtual ~Host() = default;
    virtual void present(const Frame&) = 0;
    // Until the window has taken the last picture, at most so long. False: no window shows them, so more pictures are of no use.
    virtual bool wait_until_taken(std::chrono::microseconds) { return false; }
    virtual int message_box(std::string_view text, std::string_view caption, uint32_t flags) = 0; // blocks; UTF-8
    // Only the original program calls these (src/compare).
    virtual void set_cursor(uint32_t) {}
    virtual void warp_mouse(int, int) {}
};

struct HostOptions {
    std::filesystem::path game_dir;    // read-only original data
    std::filesystem::path overlay_dir; // everything the game writes; shadows game_dir
    int screen_width = 800, screen_height = 600;
    int master_volume = 100, music_volume = 100, effects_volume = 100;
    std::string audio_device;
};
void connect(const HostOptions&, Host&);   // before the game starts
const HostOptions& host_options();
Host& host();
audio::Mixer& sound_output();              // opened on first use; without a device it stays silent
void close_sound_output();
} // namespace hgn::platform
