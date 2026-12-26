#include "platform/host.h"
#include "audio/mixer.h"
#include "core/log.h"
#include "platform/drive.h"
#include "platform/screen.h"
#include "platform/sound.h"
#include <mutex>

namespace hgn::platform {
namespace {
HostOptions g_options;
Host* g_host = nullptr;
audio::Mixer g_output;
} // namespace

void connect(const HostOptions& options, Host& host) {
    g_options = options;
    g_host = &host;
    set_folders({options.game_dir, options.overlay_dir});
    set_problem_handler([](const std::string& text) { g_host->message_box(text, "Hooligans: Storm Over Europe", 0x10); });
}
const HostOptions& host_options() { return g_options; }
Host& host() { return *g_host; }
audio::Mixer& sound_output() {
    static std::once_flag once;
    std::call_once(once, [] {
        std::string error;
        g_output.set_volumes(g_options.master_volume, g_options.music_volume, g_options.effects_volume);
        if (!g_output.open(g_options.audio_device, error)) log::error(log::Cat::Audio, "no audio output: {}", error);
    });
    return g_output;
}
void close_sound_output() { g_output.close(); }
} // namespace hgn::platform
