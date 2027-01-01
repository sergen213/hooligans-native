#include "platform/sound.h"
#include "audio/mixer.h"
#include "platform/archive.h"
#include "platform/names.h"
#include "platform/report.h"
#include "platform/table.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace hgn::platform {
namespace {
audio::Mixer* g_mixer = nullptr;

// ---- playing ----------------------------------------------------------------------------------------------
struct Playback {
    std::shared_ptr<const std::vector<uint8_t>> samples; // shared by duplicates
    audio::Voice voice;
    int32_t volume = 0, pan = 0;

    explicit Playback(std::shared_ptr<const std::vector<uint8_t>> s, const audio::Format& format) : samples(std::move(s)) {
        voice.data = samples->data();
        voice.bytes = uint32_t(samples->size());
        voice.format = format;
        voice.rate = format.rate;
        voice.group = audio::Group::Effects;
        g_mixer->add(&voice);
    }
    ~Playback() { g_mixer->remove(&voice); }
    uint32_t frame_bytes() const { return uint32_t(voice.format.channels * voice.format.bits / 8); }
    void apply() {
        const auto gain = [](int32_t decibels) { return decibels <= -100 ? 0.f : std::pow(10.f, float(decibels) / 20.f); };
        const auto lock = g_mixer->lock();
        voice.gain = gain(volume);
        voice.left = pan > 0 ? gain(-pan) : 1.f;
        voice.right = pan < 0 ? gain(pan) : 1.f;
    }
    void play(int32_t loops) {
        if (!loops) return;
        const auto lock = g_mixer->lock(voice);
        voice.looping = loops < 0;
        if (!voice.playing) g_mixer->start(voice);
    }
    void halt(bool rewind) {
        const auto lock = g_mixer->lock(voice);
        voice.playing = false;
        if (rewind) voice.position = 0;
    }
};
Table<Playback> g_playbacks;
Playback* playback(const Sound* s) { return s ? g_playbacks.get(s->playback) : nullptr; }

// ---- files (RIFF) -----------------------------------------------------------------------------------------
struct WaveFormat { uint16_t kind, channels; uint32_t rate, bytes_per_second; uint16_t frame_bytes, bits, extra; };
constexpr uint32_t kFormatBytes = 18;
struct Chunk { char id[4]; uint32_t bytes; };
bool find_chunk(addr file, std::string_view id, int64_t end, Chunk& c) { // leaves the file at its content
    for (;;) {
        const int64_t at = seek_file(file, 0, kFromHere);
        if (at < 0 || at + int64_t(sizeof c) > end || !read_all(file, &c, sizeof c)) return false;
        if (std::string_view(c.id, 4) == id) return true;
        if (seek_file(file, int32_t(at + int64_t(sizeof c) + ((int64_t(c.bytes) + 1) & ~int64_t(1))), kFromStart) < 0) return false;
    }
}
bool read_wave(addr file, Sound* s) {
    Chunk riff, c;
    char kind[4];
    if (!read_all(file, &riff, sizeof riff) || std::string_view(riff.id, 4) != "RIFF" || !read_all(file, kind, sizeof kind) || std::string_view(kind, 4) != "WAVE") return false;
    const int32_t start = seek_file(file, 0, kFromHere);
    const int64_t end = int64_t(start) - int64_t(sizeof kind) + riff.bytes;
    WaveFormat format{};
    if (!find_chunk(file, "fmt ", end, c) || c.bytes < 16 || !read_all(file, &format, 16)) return false;
    s->format = allocate(kFormatBytes);
    if (!s->format) return false;
    std::memcpy(guest::ptr(s->format), &format, kFormatBytes);
    if (seek_file(file, start, kFromStart) < 0 || !find_chunk(file, "data", end, c)) return false;
    s->samples = allocate(c.bytes);
    s->bytes = c.bytes;
    return s->samples && read_all(file, guest::ptr(s->samples), c.bytes);
}
// The RIP version had its sounds removed: names and sizes are still in the archives, the content is zeros. The game needs each sound that it
// asks for (without them it stops, and the simulation runs differently), so these become silence of about the same length.
bool make_silent(addr file, int32_t at, uint32_t bytes, Sound* s) {
    Chunk head;
    if (bytes <= sizeof head || seek_file(file, at, kFromStart) < 0 || !read_all(file, &head, sizeof head) || std::string_view(head.id, 4) != std::string_view("\0\0\0\0", 4) || head.bytes) return false;
    constexpr WaveFormat kFormat{1, 1, 22050, 44100, 2, 16, 0};
    s->bytes = bytes & ~1u;
    s->format = s->format ? s->format : allocate(kFormatBytes);
    s->samples = allocate(s->bytes);
    if (!s->format || !s->samples) return false;
    std::memcpy(guest::ptr(s->format), &kFormat, kFormatBytes);
    std::memset(guest::ptr(s->samples), 0, s->bytes);
    return true;
}
bool load(Sound* s, const char* path) {
    Path name;
    int32_t at;
    uint32_t bytes;
    Archive* const archive = get_compound();
    const int32_t before = archive ? seek_file(archive->file, 0, kFromHere) : -1;
    if (const addr file = archive && get_file_name(path, name.data()) ? lookup_compound(archive, name.data(), &at, &bytes) : 0) {
        const bool good = read_wave(file, s) || make_silent(file, at, bytes, s);
        if (good) seek_file(file, before, kFromStart);
        return good;
    }
    const addr file = open_file(path, kRead, kExisting, 1);
    const bool good = file && read_wave(file, s);
    close_file(file);
    return good;
}
bool make_playback(Sound* s) {
    const auto& f = guest::ref<WaveFormat>(s->format);
    if (f.kind != 1 || (f.bits != 8 && f.bits != 16) || f.channels < 1 || f.channels > 2) return false;
    const auto* const from = guest::ptr<uint8_t>(s->samples);
    s->playback = g_playbacks.add(std::make_unique<Playback>(std::make_shared<const std::vector<uint8_t>>(from, from + s->bytes), audio::Format{int(f.rate), f.channels, f.bits}));
    return true;
}
Sound* discard(Sound* s, std::string_view why) {
    report("Sound {}: {}", s->name.get(), why);
    destroy_sound(s);
    return nullptr;
}
} // namespace

void set_mixer(audio::Mixer* mixer) { g_mixer = mixer; }
audio::Mixer* mixer() { return g_mixer; }

void close_sounds() { g_playbacks = {}; }
Sound* load_sound(const char* name) {
    if (!g_sound_enabled || !name) return nullptr;
    const bool in_own_folder = std::strlen(name) < 3 || name[1] == ':'; // so short names are not looked for in the folder of sounds
    const std::string path = with_ending(in_own_folder ? name : in_folder(FolderType::Sound, name), name, ".wav");
    Sound* const s = make<Sound>();
    if (!s) return nullptr;
    s->name.value = copy_of(path);
    if (!load(s, path.c_str())) return discard(s, "cannot be loaded");
    if (!make_playback(s)) return discard(s, "has an unknown format");
    release(s->samples);
    return s;
}
Sound* duplicate_sound(const Sound* from) {
    const Playback* const p = playback(from);
    if (!g_sound_enabled || !p) { report("DuplicateSound: no sound"); return nullptr; }
    Sound* const s = make<Sound>();
    if (!s) return nullptr;
    auto copy = std::make_unique<Playback>(p->samples, p->voice.format);
    copy->volume = p->volume;
    copy->pan = p->pan;
    copy->apply();
    s->playback = g_playbacks.add(std::move(copy));
    s->name.value = copy_of(from->name.get());
    s->bytes = from->bytes;
    s->loops = from->loops;
    s->format = allocate(kFormatBytes);
    if (s->format) std::memcpy(guest::ptr(s->format), guest::ptr(from->format), kFormatBytes);
    return s;
}
void destroy_sound(Sound* s) {
    if (!s) { report("DestroySound: no sound"); return; }
    g_playbacks.remove(s->playback);
    release(s->samples);
    release(s->format);
    release(s->name);
    guest::free(guest::to_guest(s));
}
bool play_sound(Sound* s, int32_t loops) {
    Playback* const p = playback(s);
    if (!p) { report("PlaySound: no sound"); return false; }
    p->play(s->loops = loops);
    return true;
}
bool stop_sound(Sound* s) {
    Playback* const p = playback(s);
    if (p) p->halt(true); else report("StopSound: no sound");
    return p != nullptr;
}
bool pause_sound(Sound* s) {
    Playback* const p = playback(s);
    if (p) p->halt(false); else report("PauseSound: no sound");
    return p != nullptr;
}
bool resume_sound(Sound* s) {
    Playback* const p = playback(s);
    if (p) p->play(s->loops); else report("ResumeSound: no sound");
    return p != nullptr;
}
bool playing_sound(const Sound* s) {
    Playback* const p = playback(s);
    if (!p) return false;
    const auto lock = g_mixer->lock(p->voice);
    return p->voice.playing;
}
uint32_t get_sound_size(const Sound* s) { return s ? s->bytes : 0; }
int32_t get_sound_position(const Sound* s) {
    Playback* const p = playback(s);
    if (!p) return -1;
    const auto lock = g_mixer->lock(p->voice);
    return p->voice.bytes ? int32_t(uint32_t(p->voice.position) * p->frame_bytes() % p->voice.bytes) : 0;
}
int32_t set_sound_position(Sound* s, int32_t byte) {
    Playback* const p = playback(s);
    if (!p) return -1;
    const auto lock = g_mixer->lock(p->voice);
    if (p->voice.bytes) p->voice.position = uint32_t(byte) % p->voice.bytes / p->frame_bytes();
    return byte;
}
int32_t get_sound_volume(const Sound* s) { const Playback* const p = playback(s); return p ? p->volume : 0; }
int32_t set_sound_volume(Sound* s, int32_t volume) {
    Playback* const p = playback(s);
    if (!p) return 0;
    p->volume = std::clamp(volume, -100, 0);
    p->apply();
    return p->volume;
}
int32_t get_sound_pan(const Sound* s) { const Playback* const p = playback(s); return p ? p->pan : 0; }
int32_t set_sound_pan(Sound* s, int32_t pan) {
    Playback* const p = playback(s);
    if (!p) return 0;
    p->pan = std::clamp(pan, -100, 100);
    p->apply();
    return p->pan;
}
} // namespace hgn::platform
