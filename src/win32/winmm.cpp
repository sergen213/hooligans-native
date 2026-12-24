// winmm: the multimedia file API (every file the game opens goes through it), CD audio from imported tracks, and
// honest "not present" answers for joysticks and mixer devices.
#include "win32/internal.h"
#include "win32/files.h"
#include "win32/pacing.h"
#include "win32/sound.h"
#include <algorithm>
#include <atomic>
#include <fcntl.h>
#include <map>
#include <mutex>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace hgn::win32 {
namespace {
// ---- multimedia files -----------------------------------------------------------------------------------------------
enum : uint32_t { MMIO_WRITE = 1, MMIO_READWRITE = 2, MMIO_DELETE = 0x200, MMIO_CREATE = 0x1000, MMIO_EXIST = 0x4000,
                  MMIOERR_FILENOTFOUND = 257, MMIOERR_CANNOTREAD = 261, MMIOERR_CANNOTWRITE = 262, MMIOERR_CHUNKNOTFOUND = 265, MMIOERR_UNBUFFERED = 266 };
struct Info { uint32_t flags, fourcc, proc, error, task, buffer_bytes; addr buffer, next, end_read, end_write; int32_t buffer_offset, disk_offset; uint32_t info[3], reserved[2], handle; };
static_assert(sizeof(Info) == 72);
struct Chunk { uint32_t id, size, type, data, flags; };

class MediaFile final : public Object {
public:
    MediaFile(uint32_t file, uint32_t f) : flags(f), file_(file) {}
    ~MediaFile() override { flush(); handles().close(file_); guest::free(buffer); }
    int64_t position = 0;
    uint32_t flags;
    addr buffer = 0;                                 // only for callers that read through MMIOINFO
    static constexpr uint32_t kBuffer = 8192;

    int64_t read(void* to, uint32_t n) {
        if (!flush()) return -1;
        auto* out = static_cast<uint8_t*>(to);
        uint32_t done = 0;
        while (done < n) {
            const int64_t at = position - start_;
            if (at >= 0 && at < int64_t(cache_.size())) {
                const uint32_t k = std::min(n - done, uint32_t(int64_t(cache_.size()) - at));
                std::memcpy(out + done, cache_.data() + at, k);
                done += k; position += k;
                continue;
            }
            if (file_seek(file_, int32_t(position), 0) < 0) return -1;
            if (n - done >= kCache) { // large reads go straight through
                const int64_t r = file_read(file_, out + done, n - done);
                if (r < 0) return -1;
                done += uint32_t(r); position += r;
                break;
            }
            cache_.resize(kCache);
            const int64_t r = file_read(file_, cache_.data(), kCache);
            cache_.resize(size_t(std::max<int64_t>(r, 0)));
            start_ = position;
            if (r < 0) return -1;
            if (r == 0) break;
        }
        return done;
    }
    int64_t write(const void* from, uint32_t n) {
        cache_.clear();
        if (pending_.empty()) pending_at_ = position;
        if (position != pending_at_ + int64_t(pending_.size()) && !flush()) return -1;
        if (pending_.empty()) pending_at_ = position;
        const auto* p = static_cast<const uint8_t*>(from);
        pending_.insert(pending_.end(), p, p + n);
        position += n;
        return pending_.size() < kCache || flush() ? int64_t(n) : -1;
    }
    bool flush() {
        if (pending_.empty()) return true;
        const bool ok = file_seek(file_, int32_t(pending_at_), 0) >= 0 && file_write(file_, pending_.data(), uint32_t(pending_.size())) == int64_t(pending_.size());
        pending_.clear();
        return ok;
    }
    int64_t seek(int32_t to, uint32_t origin) {
        if (origin == 0) return position = to;
        if (origin == 1) return position += to;
        if (!flush()) return -1;
        const int64_t r = file_seek(file_, to, 2);
        return r < 0 ? -1 : position = r;
    }
private:
    static constexpr uint32_t kCache = 65536;
    uint32_t file_;
    std::vector<uint8_t> cache_;
    int64_t start_ = 0;
    std::vector<uint8_t> pending_;
    int64_t pending_at_ = 0;
};
HandleTable::Held<MediaFile> media(uint32_t h) { return handles().as<MediaFile>(h); }

uint32_t mmioOpenA(char* name, Info* info, uint32_t flags) {
    if (!name || !*name) return 0;
    if (flags & MMIO_EXIST) return !host_path(name, false).empty();
    if (flags & MMIO_DELETE) { log::warn(Cat::Filesystem, "mmioOpen asked to delete {}", to_utf8(name)); return 0; }
    const uint32_t access = flags & 3 ? (flags & MMIO_READWRITE ? 0xc0000000 : 0x40000000) : 0x80000000;
    const uint32_t f = file_open(name, access, flags & MMIO_CREATE ? 2 : 3);
    if (info) info->error = f == kInvalidHandle ? MMIOERR_FILENOTFOUND : 0;
    return f == kInvalidHandle ? 0 : handles().add(new MediaFile(f, flags));
}
uint32_t mmioClose(uint32_t h, uint32_t) { return handles().close(h) ? 0 : 5; }
int32_t mmioRead(uint32_t h, void* to, int32_t n) { auto f = media(h); return f && n >= 0 ? int32_t(f->read(to, uint32_t(n))) : -1; }
int32_t mmioWrite(uint32_t h, const void* from, int32_t n) { auto f = media(h); return f && n >= 0 ? int32_t(f->write(from, uint32_t(n))) : -1; }
int32_t mmioSeek(uint32_t h, int32_t to, uint32_t origin) { auto f = media(h); return f ? int32_t(f->seek(to, origin)) : -1; }
uint32_t mmioFlush(uint32_t h, uint32_t) { auto f = media(h); return f && f->flush() ? 0 : MMIOERR_CANNOTWRITE; }
uint32_t mmioGetInfo(uint32_t h, Info* i, uint32_t) {
    auto f = media(h);
    if (!f) return 5;
    if (!f->buffer) f->buffer = alloc(MediaFile::kBuffer);
    *i = {};
    i->flags = f->flags; i->buffer_bytes = MediaFile::kBuffer; i->buffer = i->next = i->end_read = f->buffer; i->end_write = f->buffer + MediaFile::kBuffer;
    i->buffer_offset = i->disk_offset = int32_t(f->position); i->handle = h;
    return 0;
}
uint32_t mmioSetInfo(uint32_t h, const Info* i, uint32_t) { auto f = media(h); if (!f) return 5; f->position = i->buffer_offset + int32_t(i->next - i->buffer); return 0; }
uint32_t mmioAdvance(uint32_t h, Info* i, uint32_t flags) {
    auto f = media(h);
    if (!f || !i || flags) return f ? MMIOERR_UNBUFFERED : 5; // only reading is used
    f->position = i->buffer_offset + int32_t(i->next - i->buffer);
    i->buffer_offset = int32_t(f->position);
    const int64_t n = f->read(ptr(i->buffer), i->buffer_bytes);
    if (n < 0) return MMIOERR_CANNOTREAD;
    i->next = i->buffer; i->end_read = i->buffer + uint32_t(n);
    return 0;
}
uint32_t mmioDescend(uint32_t h, Chunk* c, const Chunk* parent, uint32_t flags) {
    auto f = media(h);
    if (!f) return 5;
    constexpr uint32_t riff = 0x46464952, list = 0x5453494c;
    const uint32_t id = flags & 0x20 ? riff : flags & 0x40 ? list : c->id;
    const int64_t end = parent ? int64_t(parent->data) + parent->size : INT64_MAX;
    for (;;) {
        uint32_t head[3]{};
        const int64_t at = f->position;
        if (at + 8 > end || f->read(head, 8) != 8) return MMIOERR_CHUNKNOTFOUND;
        const bool container = head[0] == riff || head[0] == list;
        if (container && f->read(head + 2, 4) != 4) return MMIOERR_CHUNKNOTFOUND;
        if (!(flags & 0x70) || (head[0] == id && (!(flags & 0x60) || head[2] == c->type))) {
            *c = {head[0], head[1], container ? head[2] : 0, uint32_t(at + 8), 0};
            return 0;
        }
        f->position = at + 8 + ((int64_t(head[1]) + 1) & ~int64_t(1));
    }
}
uint32_t mmioAscend(uint32_t h, const Chunk* c, uint32_t) { auto f = media(h); if (!f) return 5; f->position = int64_t(c->data) + ((int64_t(c->size) + 1) & ~int64_t(1)); return 0; }

// ---- CD audio ---------------------------------------------------------------------------------------------------------
// The disc has a data track and audio tracks 2 to N, which the importer stores as music/trackNN.wav.
struct Track { const uint8_t* map = nullptr; size_t map_bytes = 0; const uint8_t* pcm = nullptr; uint32_t bytes = 0; };
struct CdPlayer {
    std::mutex mutex;
    std::map<uint32_t, Track> tracks;
    bool scanned = false;
    audio::Voice voice;
    bool added = false, active = false, paused = false;
    uint32_t current = 1, last = 0;               // track under the head; last track to play

    void scan() {
        if (scanned) return;
        scanned = true;
        for (uint32_t n = 2; n < 100; ++n) {
            const auto file = host_path(std::format("music\\track{:02}.wav", n), false);
            if (file.empty()) continue;
            const int fd = ::open(file.c_str(), O_RDONLY | O_CLOEXEC);
            struct stat st;
            if (fd < 0) continue;
            if (fstat(fd, &st) == 0 && st.st_size > 44) {
                void* p = mmap(nullptr, size_t(st.st_size), PROT_READ, MAP_PRIVATE, fd, 0);
                // The importer writes a plain 44-byte header: 44.1 kHz, 16 bit, stereo.
                if (p != MAP_FAILED && std::memcmp(p, "RIFF", 4) == 0) tracks[n] = {static_cast<uint8_t*>(p), size_t(st.st_size), static_cast<uint8_t*>(p) + 44, uint32_t(st.st_size - 44) & ~3u};
            }
            ::close(fd);
        }
        log::info(Cat::Audio, "{} CD audio tracks", tracks.size());
    }
    uint32_t count() const { return tracks.empty() ? 0 : tracks.rbegin()->first; }
    void load(uint32_t n) {
        auto& mixer = sound_mixer();
        if (added) { mixer.remove(&voice); added = false; }
        const auto t = tracks.find(n);
        current = n;
        active = t != tracks.end();
        if (!active) return;
        madvise(const_cast<uint8_t*>(t->second.map), t->second.map_bytes, MADV_WILLNEED);
        const audio::Voice old = voice;
        voice = {};
        voice.gain = old.gain;
        voice.data = t->second.pcm; voice.bytes = t->second.bytes;
        voice.format = {44100, 2, 16}; voice.rate = 44100; voice.group = audio::Group::Music;
        voice.playing = true;
        mixer.add(&voice);
        added = true;
    }
    void update() { // the drive moves on by itself
        if (!active || paused) return;
        { auto l = sound_mixer().lock(); if (voice.playing) return; }
        if (current < last) load(current + 1);
        else { active = false; ++current; } // the head now stands behind the last track played
    }
    void stop() { if (added) { sound_mixer().remove(&voice); added = false; } active = paused = false; }
} g_cd;

constexpr uint32_t kCdDevice = 1;
enum : uint32_t { MCI_OPEN = 0x803, MCI_CLOSE = 0x804, MCI_PLAY = 0x806, MCI_SEEK = 0x807, MCI_STOP = 0x808, MCI_PAUSE = 0x809, MCI_SET = 0x80d, MCI_STATUS = 0x814, MCI_RESUME = 0x855,
                  MCIERR_INVALID_DEVICE = 257, MCIERR_UNSUPPORTED = 274, MCIERR_NOT_READY = 276, MCIERR_OUTOFRANGE = 282 };
uint32_t mciSendCommandA(uint32_t device, uint32_t message, uint32_t flags, uint32_t* p) {
    std::lock_guard l(g_cd.mutex);
    if (message == MCI_OPEN) {
        const char* type = flags & 0x2000 && !(flags & 0x1000) ? ptr<char>(p[2]) : nullptr;
        if (!type || strcasecmp(type, "cdaudio") != 0) return MCIERR_INVALID_DEVICE;
        g_cd.scan();
        if (g_cd.tracks.empty()) return MCIERR_NOT_READY;
        p[1] = kCdDevice;
        return 0;
    }
    if (device != kCdDevice) return MCIERR_INVALID_DEVICE;
    g_cd.update();
    switch (message) {
    case MCI_CLOSE: return 0;                          // closing the device does not stop the disc
    case MCI_SET: return 0;                            // the engine always chooses track:minute:second:frame
    case MCI_STOP: g_cd.stop(); return 0;
    case MCI_PAUSE: g_cd.paused = true; { auto k = sound_mixer().lock(); g_cd.voice.playing = false; } return 0;
    case MCI_RESUME: case MCI_PLAY: {
        if (message == MCI_RESUME || !(flags & 12)) {
            if (g_cd.paused && g_cd.active) { auto k = sound_mixer().lock(); g_cd.voice.playing = true; }
            g_cd.paused = false;
            return 0;
        }
        const uint32_t from = flags & 4 ? p[1] & 0xff : g_cd.current, to = flags & 8 ? p[2] & 0xff : g_cd.count() + 1;
        if (!g_cd.tracks.contains(from) || to <= from) return MCIERR_OUTOFRANGE;
        g_cd.paused = false;
        g_cd.last = to - 1;
        g_cd.load(from);
        log::debug(Cat::Audio, "CD audio track {} to {}", from, g_cd.last);
        return 0;
    }
    case MCI_STATUS:
        if (!(flags & 0x100)) return MCIERR_UNSUPPORTED;
        switch (p[2]) {
        case 1: { const auto t = g_cd.tracks.find(flags & 0x10 ? p[3] : 0); const uint32_t s = t == g_cd.tracks.end() ? 0 : t->second.bytes / 176400; p[1] = s / 60 | (s % 60) << 8; return 0; } // length
        case 2: { uint32_t s; { auto k = sound_mixer().lock(); s = uint32_t(g_cd.voice.position / 44100); } p[1] = g_cd.current | (s / 60) << 8 | (s % 60) << 16; return 0; } // position
        case 3: p[1] = g_cd.count(); return 0;
        case 4: p[1] = g_cd.paused ? 529 : g_cd.active ? 526 : 525; return 0; // paused, playing, stopped
        case 5: case 7: p[1] = 1; return 0;           // media present, ready
        case 6: p[1] = 10; return 0;
        case 8: p[1] = g_cd.current; return 0;
        case 0x4001: p[1] = g_cd.tracks.contains(p[3]) ? 0x440 : 0x441; return 0;
        default: return MCIERR_UNSUPPORTED;
        }
    default: log::debug(Cat::Audio, "MCI command {:#x} ignored", message); return MCIERR_UNSUPPORTED;
    }
}
uint32_t mciGetErrorStringA(uint32_t code, char* out, uint32_t n) { if (out && n) std::snprintf(out, n, "MCI error %u", code); return 1; }

// ---- devices that do not exist ------------------------------------------------------------------------------------------
uint32_t joyGetDevCapsA(uint32_t, uint32_t, uint32_t) { return 6; }  // MMSYSERR_NODRIVER; controllers act as mouse and keyboard
uint32_t joyGetPos(uint32_t, uint32_t) { return 6; }
uint32_t mixerGetNumDevs() { return 0; }
uint32_t mixerOpen(uint32_t* out, uint32_t, uint32_t, uint32_t, uint32_t) { if (out) *out = 0; return 2; }
uint32_t mixerClose(uint32_t) { return 0; }
uint32_t mixerGetDevCapsA(uint32_t, uint32_t, uint32_t) { return 2; }
uint32_t mixerGetLineInfoA(uint32_t, uint32_t, uint32_t) { return 2; }
uint32_t mixerGetLineControlsA(uint32_t, uint32_t, uint32_t) { return 2; }
uint32_t mixerGetControlDetailsA(uint32_t, uint32_t, uint32_t) { return 2; }
uint32_t mixerSetControlDetails(uint32_t, uint32_t, uint32_t) { return 2; }
std::atomic<TimeHook> g_time_hook{nullptr};
uint32_t timeGetTime() { const uint32_t now = now_ms(); const TimeHook h = g_time_hook.load(std::memory_order_relaxed); return h ? h(now) : now; }
} // namespace

void set_time_hook(TimeHook h) { g_time_hook = h; }
void set_cd_gain(float gain) { std::lock_guard l(g_cd.mutex); auto k = sound_mixer().lock(); g_cd.voice.gain = gain; }
CdStatus cd_status() { std::lock_guard l(g_cd.mutex); g_cd.update(); return {int(g_cd.tracks.size()), g_cd.active ? int(g_cd.current) : 0}; }

void register_winmm() {
    constexpr const char* w = "winmm";
    HGN_EXPORT(w, timeGetTime); HGN_EXPORT(w, mciSendCommandA); HGN_EXPORT(w, mciGetErrorStringA); HGN_EXPORT(w, joyGetDevCapsA); HGN_EXPORT(w, joyGetPos);
    HGN_EXPORT(w, mmioOpenA); HGN_EXPORT(w, mmioClose); HGN_EXPORT(w, mmioRead); HGN_EXPORT(w, mmioWrite); HGN_EXPORT(w, mmioSeek); HGN_EXPORT(w, mmioFlush);
    HGN_EXPORT(w, mmioGetInfo); HGN_EXPORT(w, mmioSetInfo); HGN_EXPORT(w, mmioAdvance); HGN_EXPORT(w, mmioDescend); HGN_EXPORT(w, mmioAscend);
    HGN_EXPORT(w, mixerGetNumDevs); HGN_EXPORT(w, mixerOpen); HGN_EXPORT(w, mixerClose); HGN_EXPORT(w, mixerGetDevCapsA); HGN_EXPORT(w, mixerGetLineInfoA);
    HGN_EXPORT(w, mixerGetLineControlsA); HGN_EXPORT(w, mixerGetControlDetailsA); HGN_EXPORT(w, mixerSetControlDetails);
}
} // namespace hgn::win32
