#pragma once
// Mixes looping or one-shot PCM voices whose sample memory belongs to the caller and may be rewritten while playing,
// which is what DirectSound streaming buffers need.
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct SDL_AudioStream;
union SDL_Event;

namespace hgn::audio {
struct Format { int rate = 22050, channels = 1, bits = 16; };
enum class Group { Effects, Music };

struct Voice {
    // Set before add(), or through the Mixer's setters afterwards.
    const uint8_t* data = nullptr;
    uint32_t bytes = 0;
    Format format;
    Group group = Group::Effects;

    bool playing = false, looping = false;
    double position = 0;            // frames
    int rate = 22050;
    float gain = 1, left = 1, right = 1;
    float ramp_left = 0, ramp_right = 0; // gains reached at the end of the previous block, to avoid clicks
    std::chrono::steady_clock::time_point last_update{}; // only used without an output device
};

class Mixer {
public:
    using Clock = std::chrono::steady_clock;
    Mixer() = default;
    explicit Mixer(Clock::time_point (*now)()) : now_(now) {}
    ~Mixer();
    bool open(const std::string& device_name, std::string& error); // empty = system default; failure starts silent playback
    void close();
    void set_volumes(int master, int music, int effects);          // percent
    void set_device_volume(float);                                 // 0 to 1, set by the game itself; applies to everything
    void set_paused(bool);

    void add(Voice*);
    void remove(Voice*);                                           // afterwards the voice is never touched again
    std::unique_lock<std::mutex> lock() { return std::unique_lock(mutex_); }
    std::unique_lock<std::mutex> lock(Voice&);                     // catch up before reading or changing playback
    void start(Voice&) const;                                      // lock held: plays at its full level at once, so attacks stay sharp
    void mix(float* stereo, int frames);                           // for tests and the device callback
    int output_rate() const { return kRate; }
    uint64_t mixed_frames() const { return mixed_; }
    static constexpr int kRate = 48000;
private:
    static void feed(void*, SDL_AudioStream*, int additional, int total);
    void begin_silence();
    void catch_up(Voice&, Clock::time_point) const;
    Clock::time_point (*now_)() = Clock::now;
    bool silent_ = false;
    std::mutex mutex_;
    std::vector<Voice*> voices_;
    std::vector<float> block_;
    static bool device_event(void* self, SDL_Event*); // a chosen device that disappears is replaced by the default one
    std::mutex device_mutex_;                         // stream_ and device_; never taken by the audio callback
    SDL_AudioStream* stream_ = nullptr;
    bool audio_initialized_ = false;
    uint32_t device_ = 0;                             // chosen physical device; 0 = SDL follows the default itself
    bool paused_ = false;
    float volumes_[2] = {1, 1};
    float device_volume_ = 1;
    float volume(const Voice& v) const { return v.gain * volumes_[int(v.group)] * device_volume_; }
    uint64_t mixed_ = 0;
};
} // namespace hgn::audio
