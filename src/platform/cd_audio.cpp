#include "platform/cd_audio.h"
#include "audio/mixer.h"
#include "core/atomic_file.h"
#include "core/log.h"
#include "platform/drive.h"
#include "platform/report.h"
#include "platform/sound.h"
#include <algorithm>
#include <cstring>
#include <fcntl.h>
#include <format>
#include <fstream>
#include <map>
#include <mutex>
#include <span>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>

namespace hgn::platform {
namespace {
constexpr int kRate = 44100;
constexpr size_t kHeadBytes = 44;                 // of the files, which our importer writes

class Disc {
public:
    bool insert() {                               // false: there are no tracks
        if (std::exchange(read_, true)) return !tracks_.empty();
        for (uint32_t n = 2; n < 100; ++n) {
            const auto file = host_path(std::format("music\\track{:02}.wav", n), false);
            const int fd = file.empty() ? -1 : ::open(file.c_str(), O_RDONLY | O_CLOEXEC);
            if (fd < 0) continue;
            struct stat st;
            if (fstat(fd, &st) == 0 && size_t(st.st_size) > kHeadBytes) {
                const void* const p = mmap(nullptr, size_t(st.st_size), PROT_READ, MAP_PRIVATE, fd, 0); // until the program ends
                if (p != MAP_FAILED && std::memcmp(p, "RIFF", 4) == 0) tracks_[n] = std::span(static_cast<const uint8_t*>(p), size_t(st.st_size)).subspan(kHeadBytes);
            }
            ::close(fd);
        }
        log::info(log::Cat::Audio, "{} CD audio tracks", tracks_.size());
        return !tracks_.empty();
    }
    uint32_t last_track() const { return tracks_.empty() ? 0 : tracks_.rbegin()->first; }
    int tracks() const { return int(tracks_.size()); }
    uint32_t current() const { return current_; }
    bool active() const { return active_; }

    bool play(uint32_t from, uint32_t last) {
        if (!tracks_.contains(from) || last < from) return false;
        paused_ = false;
        last_ = last;
        start(from);
        return true;
    }
    void pause(bool on) {
        if (on || (paused_ && active_)) {
            const auto lock = mixer()->lock(voice_);
            voice_.playing = !on;
        }
        paused_ = on;
    }
    void stop() {
        silence();
        active_ = paused_ = false;
    }
    void go_on() {                                // the disc runs from track to track by itself
        if (!active_ || paused_) return;
        { const auto lock = mixer()->lock(voice_); if (voice_.playing) return; }
        if (current_ < last_) { start(current_ + 1); return; }
        active_ = false;
        ++current_;
    }
    void set_gain(float gain) {
        const auto lock = mixer()->lock();
        voice_.gain = gain;
    }

private:
    void silence() { if (std::exchange(added_, false)) mixer()->remove(&voice_); }
    void start(uint32_t track) {
        silence();
        current_ = track;
        const auto t = tracks_.find(track);
        active_ = t != tracks_.end();
        if (!active_) return;
        const auto samples = t->second;
        madvise(const_cast<uint8_t*>(samples.data()) - kHeadBytes, samples.size() + kHeadBytes, MADV_WILLNEED);
        voice_ = {.data = samples.data(), .bytes = uint32_t(samples.size()) & ~3u, .format = {kRate, 2, 16}, .group = audio::Group::Music, .playing = true, .rate = kRate, .gain = voice_.gain};
        mixer()->add(&voice_);
        added_ = true;
    }
    std::map<uint32_t, std::span<const uint8_t>> tracks_;
    audio::Voice voice_;
    bool read_ = false, added_ = false, active_ = false, paused_ = false;
    uint32_t current_ = 1, last_ = 0;
};
std::mutex g_mutex;                               // the application asks for the status
Disc g_disc;
bool g_open = false;                              // the program uses the disc
constexpr uint32_t kDataTracks = 1;               // before the first one with audio
uint32_t g_data_tracks = 0;                       // the program learns that only with the first PlayCDAudio, a fault of the original

bool open_disc() {
    if (!g_open) g_open = mixer() && g_disc.insert();
    if (g_open) g_disc.go_on();
    return g_open;
}
} // namespace

bool play_cd_audio(uint32_t from, uint32_t to) {
    const std::lock_guard guard(g_mutex);
    if (!open_disc()) return false;
    g_data_tracks = kDataTracks;
    const uint32_t count = g_disc.last_track() - kDataTracks;
    const bool to_the_end = !to || to >= count;
    if (!from && to_the_end) { g_disc.pause(false); return true; }
    const uint32_t first = from ? uint8_t(from + kDataTracks) : g_disc.current(), last = to_the_end ? g_disc.last_track() : uint8_t(to + kDataTracks);
    if (g_disc.play(first, last)) return true;
    report("PlayCDAudio: there are no tracks {} to {}", from, to);
    return g_open = false;
}
bool stop_cd_audio() {
    const std::lock_guard guard(g_mutex);
    if (!g_open) return false;
    g_disc.go_on();
    g_disc.stop();
    g_open = false;
    return true;
}
bool pause_cd_audio() {
    const std::lock_guard guard(g_mutex);
    if (!g_open) return false;
    g_disc.go_on();
    g_disc.pause(true);
    return true;
}
bool resume_cd_audio() {
    const std::lock_guard guard(g_mutex);
    if (!g_open) return false;
    g_disc.go_on();
    g_disc.pause(false);
    return true;
}
uint32_t playing_cd_audio() {
    const std::lock_guard guard(g_mutex);
    return open_disc() ? g_disc.current() - g_data_tracks : 0;
}
CdStatus cd_status() {
    const std::lock_guard guard(g_mutex);
    if (g_open) g_disc.go_on();
    return {g_disc.tracks(), g_disc.active() ? int(g_disc.current()) : 0};
}

namespace {
constexpr int32_t kFull = 0xffff;
class Volumes {
public:
    int32_t master, cd;
    Volumes() : master(kFull), cd(kFull) {
        std::ifstream in(file());
        if (int64_t a, b; in >> a >> b) { master = int32_t(std::clamp<int64_t>(a, 0, kFull)); cd = int32_t(std::clamp<int64_t>(b, 0, kFull)); }
        saved_ = {master, cd};
    }
    void apply() const {
        if (!mixer()) return;
        mixer()->set_device_volume(float(master) / float(kFull));
        const std::lock_guard guard(g_mutex);
        g_disc.set_gain(float(cd) / float(kFull));
    }
    void save() {
        if (saved_ != std::pair(master, cd) && write_file_atomic(file(), std::format("{} {}\n", master, cd))) saved_ = {master, cd};
    }

private:
    static std::filesystem::path file() { return host_path("volume.txt", true); }
    std::pair<int32_t, int32_t> saved_;
};
Volumes& volumes() { static Volumes v; return v; }

int32_t to_game(int32_t volume) { return std::clamp(int32_t(double(volume) * 100.0 / kFull), 0, 100) - 100; }
int32_t set(int32_t& volume, int32_t value) {
    volume = std::clamp(int32_t((double(value) + 100.0) * kFull * 0.01), 0, kFull);
    volumes().apply();
    return volume;
}
} // namespace
int32_t get_cd_audio_volume() { return to_game(volumes().cd); }
int32_t set_cd_audio_volume(int32_t value) { return set(volumes().cd, value); }
int32_t get_master_volume() { return to_game(volumes().master); }
int32_t set_master_volume(int32_t value) { return set(volumes().master, value); }
void load_volumes() { volumes().apply(); }
void save_volumes() { volumes().save(); }
} // namespace hgn::platform
