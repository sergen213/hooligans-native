#pragma once
// Decodes the game's films (AVI with Indeo 5 video and PCM sound) with FFmpeg.
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace hgn::video {
struct Picture { int index = -1; std::vector<uint32_t> rgb; };   // 0x00RRGGBB, no padding
struct Audio { int rate = 0, channels = 0; std::vector<int16_t> pcm; };

class Movie {
public:
    static std::unique_ptr<Movie> open(const std::filesystem::path&, std::string& error);
    ~Movie();
    int width() const { return width_; }
    int height() const { return height_; }
    int frames() const;
    double fps() const { return fps_; }
    double duration() const { return frames() / fps_; }
    const Audio& audio() const { return audio_; }
    // The picture at this position, or the nearest earlier one that can be decoded. Null when nothing can.
    const Picture* frame(int index);
private:
    Movie();
    struct Codec;
    std::unique_ptr<Codec> codec_;
    int width_ = 0, height_ = 0;
    double fps_ = 12;
    Audio audio_;
    Picture picture_;
};
} // namespace hgn::video
