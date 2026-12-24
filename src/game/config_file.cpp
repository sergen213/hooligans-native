#include "core/atomic_file.h"
#include "core/log.h"
#include "game/game.h"
#include <format>

namespace hgn::game {
void write_configuration(const std::filesystem::path& save_dir, const Settings& s, int width, int height) {
    // The keys and their defaults are those of the installed file; films lie in the game folder, never on a disc.
    const std::string text = std::format(
        "[DirectDraw]\r\nScreenWidth={}\r\nScreenHeight={}\r\nBitsPerPixel=16\r\n\r\n"
        "[DirectSound]\r\nWaveFormat=1\r\nChannels=2\r\nSamplesPerSec=22050\r\nBitsPerSample=16\r\nEnabled=True\r\n\r\n"
        "[Source]\r\nName=Hooligans\r\nMovie=Program\r\nVolume=Hooligans\r\n\r\n[Extensions]\r\nMovie=m13\r\n{}",
        width, height, s.log_level == "debug" || s.log_level == "trace" ? "\r\n[Debug]\r\nMode=Overwrite\r\nLevel=Maximum\r\n" : "");
    if (!write_file_atomic(save_dir / "XIIIHooligans.ini", text)) log::error(log::Cat::App, "cannot write the game's configuration in {}", save_dir.string());
}
} // namespace hgn::game
