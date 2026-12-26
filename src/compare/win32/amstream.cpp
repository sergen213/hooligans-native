// DirectShow's multimedia streaming objects as the engine uses them (XIIIGame 0x10002250): open a file, bind the video
// stream to a DirectDraw surface, run, and ask for the current picture on every tick.
#include "video/movie.h"
#include "compare/win32/internal.h"
#include "compare/win32/pixels.h"
#include "compare/win32/sound.h"
#include <array>
#include <chrono>
#include <memory>

namespace hgn::win32 {
namespace {
constexpr uint32_t S_OK = 0, MS_S_ENDOFSTREAM = 0x00040003, E_FAIL = 0x80004005, E_NOINTERFACE = 0x80004002, MS_E_NOSTREAM = 0x80040403;
addr g_stream_vtable = 0, g_media_vtable = 0, g_sample_vtable = 0;
double seconds() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

// Lives as long as any of the three guest objects refers to it.
struct Player {
    std::unique_ptr<video::Movie> movie;
    int width = 0, height = 0;
    bool running = false;
    double base = 0, started = 0;                          // stream seconds at `started`
    audio::Voice voice;
    bool has_voice = false;
    int refs = 0;

    ~Player() { if (has_voice) sound_mixer().remove(&voice); }
    double time() const { return running ? base + seconds() - started : base; }
    void set_time(double t) {
        base = t; started = seconds();
        if (!has_voice) return;
        auto l = sound_mixer().lock();
        voice.position = std::min(t * voice.format.rate, double(voice.bytes) / (voice.format.channels * voice.format.bits / 8));
    }
    void run(bool on) {
        if (on == running) return;
        if (on && base >= movie->duration()) set_time(0);
        base = time(); started = seconds(); running = on;
        if (has_voice) { auto l = sound_mixer().lock(); voice.playing = on; }
    }
};
struct Sample { Player* player; addr surface; WinRect rect; int shown = -1; };
void retain(Player* p) { ++p->refs; }
void drop(Player* p) { if (!--p->refs) delete p; }

uint32_t add_ref(ComObject* o) { return ++o->refs; }
Player& player(ComObject* o) { return *reinterpret_cast<Player*>(o->host); }
uint32_t player_release(ComObject* o) { if (--o->refs) return o->refs; drop(&player(o)); guest::free(to_guest(o)); return 0; }

// ---- IAMMultiMediaStream --------------------------------------------------------------------------------------------
uint32_t m_Query(ComObject*, const uint32_t*, addr* out) { *out = 0; return E_NOINTERFACE; }
uint32_t m_Initialize(ComObject*, uint32_t, uint32_t, uint32_t) { return S_OK; }
uint32_t m_AddMediaStream(ComObject*, uint32_t, const uint32_t*, uint32_t, addr* out) { if (out) *out = 0; return S_OK; }
uint32_t m_OpenFile(ComObject* self, const uint16_t* name, uint32_t) {
    std::string narrow;
    for (; *name; ++name) narrow += char(*name);           // converted from ANSI by the caller, one to one below 256
    const auto path = host_path(narrow, false);
    if (path.empty()) { log::info(Cat::Video, "movie not found: {}", to_utf8(narrow)); return E_FAIL; }
    std::string error;
    Player& p = player(self);
    p.movie = video::Movie::open(path, error);
    if (!p.movie) { log::error(Cat::Video, "{}: {}", path.string(), error); return E_FAIL; }
    p.width = p.movie->width(); p.height = p.movie->height();
    if (const auto& a = p.movie->audio(); !a.pcm.empty()) {
        p.voice.data = reinterpret_cast<const uint8_t*>(a.pcm.data()); p.voice.bytes = uint32_t(a.pcm.size() * 2);
        p.voice.format = {a.rate, a.channels, 16}; p.voice.rate = a.rate; p.voice.group = audio::Group::Music;
        sound_mixer().add(&p.voice);
        p.has_voice = true;
    }
    log::info(Cat::Video, "movie {} {}x{}, {:.1f} s", path.filename().string(), p.width, p.height, p.movie->duration());
    return S_OK;
}
uint32_t m_GetMediaStream(ComObject* self, const uint32_t* purpose, addr* out) {
    *out = 0;
    if (purpose[0] != 0xa35ff56a || !player(self).movie) return MS_E_NOSTREAM; // MSPID_PrimaryVideo
    retain(&player(self));
    *out = make_com_object(g_media_vtable, &player(self));
    return S_OK;
}
uint32_t m_GetState(ComObject* self, uint32_t* s) { *s = player(self).running; return S_OK; }
uint32_t m_SetState(ComObject* self, uint32_t s) { player(self).run(s == 1); return S_OK; }
uint32_t m_GetTime(ComObject* self, int64_t* t) { const Player& p = player(self); *t = int64_t(std::min(p.time(), p.movie ? p.movie->duration() : 0) * 1e7); return S_OK; }
uint32_t m_GetDuration(ComObject* self, int64_t* t) { const Player& p = player(self); if (!p.movie) return E_FAIL; *t = int64_t(p.movie->duration() * 1e7); return S_OK; }
uint32_t m_Seek(ComObject* self, int64_t t) { player(self).set_time(double(t) / 1e7); return S_OK; }

// ---- IDirectDrawMediaStream ------------------------------------------------------------------------------------------
uint32_t v_Query(ComObject* self, const uint32_t*, addr* out) { add_ref(self); *out = to_guest(self); return S_OK; } // IMediaStream and IDirectDrawMediaStream
uint32_t v_GetFormat(ComObject* self, uint32_t* now, addr* palette, uint32_t* wanted, uint32_t* flags) {
    const Player& p = player(self);
    for (uint32_t* d : {now, wanted}) if (d) {
        std::memset(d, 0, 108);
        d[0] = 108; d[1] = 0x1006;
        d[2] = uint32_t(p.height); d[3] = uint32_t(p.width);
        d[18] = 32; d[19] = 0x40; d[21] = 16; d[22] = 0xf800; d[23] = 0x7e0; d[24] = 0x1f;
    }
    if (palette) *palette = 0;
    if (flags) *flags = 0;
    return S_OK;
}
uint32_t v_CreateSample(ComObject* self, addr surface, const WinRect* r, uint32_t, addr* out) {
    Player* p = &player(self);
    const Pixels px = surface_pixels(surface);
    retain(p);
    add_ref(ptr<ComObject>(surface));
    *out = make_com_object(g_sample_vtable, new Sample{p, surface, r ? *r : WinRect{0, 0, px.w, px.h}});
    return S_OK;
}
uint32_t v_GetTimePerFrame(ComObject* self, int64_t* t) { *t = int64_t(1e7 / player(self).movie->fps()); return S_OK; }

// ---- IDirectDrawStreamSample -----------------------------------------------------------------------------------------
Sample& sample(ComObject* o) { return *reinterpret_cast<Sample*>(o->host); }
uint32_t s_Release(ComObject* o) {
    if (--o->refs) return o->refs;
    Sample& s = sample(o);
    drop(s.player);
    const addr surface = s.surface;
    call(ref<addr>(ref<addr>(surface) + 8), {surface});    // IUnknown::Release through its own table
    delete &s;
    guest::free(to_guest(o));
    return 0;
}
uint32_t s_Update(ComObject* o, uint32_t, uint32_t, uint32_t, uint32_t) {
    Sample& s = sample(o);
    Player& p = *s.player;
    const double t = p.time();
    if (t >= p.movie->duration()) { p.run(false); p.base = p.movie->duration(); return MS_S_ENDOFSTREAM; }
    const int frame = int(t * p.movie->fps());
    if (frame == s.shown) return S_OK;
    if (const video::Picture* picture = p.movie->frame(frame)) {
        const Pixels from{reinterpret_cast<uint8_t*>(const_cast<uint32_t*>(picture->rgb.data())), p.width, p.height, 32, p.width * 4, false, nullptr};
        blit(surface_pixels(s.surface), s.rect, from, {0, 0, p.width, p.height});
        s.shown = frame;
    }
    return S_OK;
}
uint32_t s_CompletionStatus(ComObject* o, uint32_t, uint32_t) { const Player& p = *sample(o).player; return p.time() >= p.movie->duration() ? MS_S_ENDOFSTREAM : S_OK; }
uint32_t s_GetSurface(ComObject* o, addr* surface, WinRect* r) { if (surface) { *surface = sample(o).surface; add_ref(ptr<ComObject>(*surface)); } if (r) *r = sample(o).rect; return S_OK; }
uint32_t s_SetRect(ComObject* o, const WinRect* r) { sample(o).rect = *r; sample(o).shown = -1; return S_OK; }
uint32_t s_GetSampleTimes(ComObject* o, int64_t* start, int64_t* end, int64_t* now) {
    const Player& p = *sample(o).player;
    const int64_t t = int64_t(p.time() * 1e7);
    if (start) *start = t;
    if (end) *end = t + int64_t(1e7 / p.movie->fps());
    if (now) *now = t;
    return S_OK;
}

void unsupported(Call& c) { log::warn(Cat::Video, "unsupported method {} from {}", c.name, describe(c.r.eip)); c.r.eax = 0x80004001; }
template <size_t N> addr table(const char* what, const std::array<uint32_t, N>& arg_counts, std::initializer_list<std::pair<uint32_t, addr>> known) {
    std::array<addr, N> v{};
    for (auto [offset, thunk] : known) v[offset / 4] = thunk;
    for (size_t i = 0; i < N; ++i) if (!v[i]) v[i] = make_thunk((new std::string(std::format("{}+{:#x}", what, i * 4)))->c_str(), &unsupported, arg_counts[i] * 4);
    return make_vtable(v);
}
} // namespace

addr create_multimedia_stream() {
    if (!g_stream_vtable) {
#define M(fn) stdcall_thunk<fn>(#fn)
        g_stream_vtable = table<19>("IAMMultiMediaStream", {3, 1, 1, 3, 3, 3, 2, 2, 2, 2, 3, 2, 4, 2, 2, 5, 3, 4, 2},
            {{0x00, M(m_Query)}, {0x04, M(add_ref)}, {0x08, M(player_release)}, {0x10, M(m_GetMediaStream)}, {0x18, M(m_GetState)}, {0x1c, M(m_SetState)}, {0x20, M(m_GetTime)}, {0x24, M(m_GetDuration)},
             {0x28, M(m_Seek)}, {0x30, M(m_Initialize)}, {0x3c, M(m_AddMediaStream)}, {0x40, M(m_OpenFile)}});
        g_media_vtable = table<15>("IDirectDrawMediaStream", {3, 1, 1, 2, 3, 3, 3, 4, 2, 5, 3, 2, 2, 5, 2},
            {{0x00, M(v_Query)}, {0x04, M(add_ref)}, {0x08, M(player_release)}, {0x24, M(v_GetFormat)}, {0x34, M(v_CreateSample)}, {0x38, M(v_GetTimePerFrame)}});
        g_sample_vtable = table<10>("IDirectDrawStreamSample", {3, 1, 1, 2, 4, 3, 5, 3, 3, 2},
            {{0x00, M(m_Query)}, {0x04, M(add_ref)}, {0x08, M(s_Release)}, {0x10, M(s_GetSampleTimes)}, {0x18, M(s_Update)}, {0x1c, M(s_CompletionStatus)}, {0x20, M(s_GetSurface)}, {0x24, M(s_SetRect)}});
#undef M
    }
    auto* p = new Player;
    retain(p);
    return make_com_object(g_stream_vtable, p);
}
} // namespace hgn::win32
