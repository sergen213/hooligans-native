// The Windows mixer device, as far as the engine uses it (XIIIGame 0x1000b80b): one output with a master volume and, on it, a
// line for the CD. Both act on this program's own sound, never on the volume of the desktop.
// Windows keeps these volumes between two starts and the game relies on that, so they are kept here as well.
#include "core/atomic_file.h"
#include "compare/win32/internal.h"
#include "compare/win32/sound.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>

namespace hgn::win32 {
namespace {
constexpr uint32_t kMixer = 0x4d58, kMaster = 0, kCd = 1;         // the line and its only control have the same number
constexpr uint32_t kFull = 0xffff, kVolumeControl = 0x50030001, kSpeakers = 4, kCompactDisc = 0x1005;
constexpr uint32_t MMSYSERR_BADDEVICEID = 2, MMSYSERR_INVALHANDLE = 5, MMSYSERR_INVALPARAM = 11, MIXERR_INVALLINE = 1024, MIXERR_INVALCONTROL = 1025;

struct Caps { uint16_t maker, product; uint32_t version; char name[32]; uint32_t support, destinations; };
struct Line {
    uint32_t size, destination, source, id, flags, user, component, channels, connections, controls;
    char short_name[16], name[64];
    uint32_t target_type, target_device; uint16_t target_maker, target_product; uint32_t target_version; char target_name[32];
};
struct LineControls { uint32_t size, line, control, count, control_size; addr list; };
struct Control { uint32_t size, id, type, flags, items; char short_name[16], name[64]; uint32_t bounds[6], metrics[6]; };
struct Details { uint32_t size, control, channels, items, value_size; addr values; };
static_assert(sizeof(Caps) == 48 && sizeof(Line) == 168 && sizeof(LineControls) == 24 && sizeof(Control) == 148 && sizeof(Details) == 24);
static_assert(offsetof(Line, component) == 0x18 && offsetof(Line, controls) == 0x24 && offsetof(Control, bounds) == 0x64);

std::mutex g_mutex;
std::array<uint32_t, 2> g_volume{kFull, kFull}, g_saved{kFull, kFull};

std::filesystem::path file() { return g_options.overlay_dir / "volume.txt"; }
void apply() {
    sound_mixer().set_device_volume(float(g_volume[kMaster]) / float(kFull));
    set_cd_gain(float(g_volume[kCd]) / float(kFull));
}
void fill(Line& l, uint32_t id) {
    l = {};
    l.size = sizeof l;
    l.source = id == kCd ? 0 : 0xffffffff;
    l.id = id; l.flags = id == kCd ? 0x80000001 : 1;              // active; the CD is a source line
    l.component = id == kCd ? kCompactDisc : kSpeakers;
    l.channels = 2; l.connections = id == kMaster; l.controls = 1;
    std::snprintf(l.short_name, sizeof l.short_name, "%s", id == kCd ? "CD" : "Master");
    std::snprintf(l.name, sizeof l.name, "%s", id == kCd ? "CD Player" : "Master Volume");
}

uint32_t mixerGetNumDevs() { return 1; }
uint32_t mixerGetDevCapsA(uint32_t device, Caps* out, uint32_t n) {
    if (device != 0 && device != kMixer) return MMSYSERR_BADDEVICEID;
    Caps c{1, 1, 0x500, "hooligans-native", 0, 1};
    std::memcpy(out, &c, std::min(n, uint32_t(sizeof c)));
    return 0;
}
uint32_t mixerOpen(uint32_t* out, uint32_t device, uint32_t, uint32_t, uint32_t) {
    if (device != 0) return MMSYSERR_BADDEVICEID;
    std::lock_guard l(g_mutex);
    std::ifstream in(file());
    if (uint32_t master, cd; in >> master >> cd) g_volume = {std::min(master, kFull), std::min(cd, kFull)};
    g_saved = g_volume;
    apply();
    *out = kMixer;
    return 0;
}
uint32_t mixerClose(uint32_t mixer) {
    if (mixer != kMixer) return MMSYSERR_INVALHANDLE;
    std::lock_guard l(g_mutex);
    if (g_volume != g_saved && write_file_atomic(file(), std::format("{} {}\n", g_volume[kMaster], g_volume[kCd]))) g_saved = g_volume;
    return 0;
}
uint32_t mixerGetLineInfoA(uint32_t, Line* l, uint32_t flags) {
    switch (flags & 15) {
    case 0: if (l->destination != 0) return MIXERR_INVALLINE; fill(*l, kMaster); return 0;
    case 1: if (l->destination != 0 || l->source != 0) return MIXERR_INVALLINE; fill(*l, kCd); return 0;
    case 2: if (l->id > kCd) return MIXERR_INVALLINE; fill(*l, l->id); return 0;
    case 3:
        if (l->component != kCompactDisc && l->component != kSpeakers) return MIXERR_INVALLINE;
        fill(*l, l->component == kCompactDisc ? kCd : kMaster);
        return 0;
    default: return MMSYSERR_INVALPARAM;
    }
}
uint32_t mixerGetLineControlsA(uint32_t, LineControls* q, uint32_t flags) {
    const uint32_t line = (flags & 15) == 1 ? q->control : q->line; // MIXER_GETLINECONTROLSF_ONEBYID asks for a control instead
    if (line > kCd) return MIXERR_INVALLINE;
    if ((flags & 15) == 2 && q->control != kVolumeControl) return MIXERR_INVALCONTROL;
    if (!q->list || q->control_size < sizeof(Control) || !q->count) return MMSYSERR_INVALPARAM;
    Control& c = ref<Control>(q->list);
    c = {};
    c.size = sizeof c; c.id = line; c.type = kVolumeControl;
    c.flags = 1;                                                  // one value for all channels
    std::snprintf(c.short_name, sizeof c.short_name, "Volume");
    std::snprintf(c.name, sizeof c.name, "Volume");
    c.bounds[1] = kFull; c.metrics[0] = 100;
    q->line = line; q->count = 1;
    return 0;
}
uint32_t mixerGetControlDetailsA(uint32_t, const Details* d, uint32_t) {
    if (d->control > kCd) return MIXERR_INVALCONTROL;
    if (!d->values || d->value_size != 4) return MMSYSERR_INVALPARAM;
    std::lock_guard l(g_mutex);
    for (uint32_t i = 0; i < std::clamp(d->channels, 1u, 2u); ++i) ref<uint32_t>(d->values + i * 4) = g_volume[d->control];
    return 0;
}
uint32_t mixerSetControlDetails(uint32_t, const Details* d, uint32_t) {
    if (d->control > kCd) return MIXERR_INVALCONTROL;
    if (!d->values || d->value_size != 4) return MMSYSERR_INVALPARAM;
    std::lock_guard l(g_mutex);
    g_volume[d->control] = std::min(ref<uint32_t>(d->values), kFull);
    apply();
    return 0;
}
} // namespace

void register_mixer() {
    constexpr const char* w = "winmm";
    HGN_EXPORT(w, mixerGetNumDevs); HGN_EXPORT(w, mixerOpen); HGN_EXPORT(w, mixerClose); HGN_EXPORT(w, mixerGetDevCapsA); HGN_EXPORT(w, mixerGetLineInfoA);
    HGN_EXPORT(w, mixerGetLineControlsA); HGN_EXPORT(w, mixerGetControlDetailsA); HGN_EXPORT(w, mixerSetControlDetails);
}
} // namespace hgn::win32
