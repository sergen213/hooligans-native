#include "core/atomic_file.h"
#include "core/log.h"
#include "core/paths.h"
#include "game/game.h"
#include <fstream>
#include <strings.h>
#include <vector>

namespace hgn::game {
namespace {
struct Value { const char* section; const char* key; std::string value; bool only_if_absent = false; };

// Sets one value; the rest of the file stays as it is. Missing sections and keys are added.
void set(std::vector<std::string>& lines, const Value& v) {
    const std::string head = "[" + std::string(v.section) + "]", line = std::string(v.key) + "=" + v.value;
    size_t at = 0;
    while (at < lines.size() && strcasecmp(lines[at].c_str(), head.c_str()) != 0) ++at;
    if (at == lines.size()) { lines.push_back(head); lines.push_back(line); return; }
    size_t last = ++at;
    for (; at < lines.size() && !lines[at].starts_with('['); ++at) {
        const auto eq = lines[at].find('=');
        if (eq != std::string::npos && strcasecmp(lines[at].substr(0, eq).c_str(), v.key) == 0) { if (!v.only_if_absent) lines[at] = line; return; }
        if (!lines[at].empty()) last = at + 1;
    }
    lines.insert(lines.begin() + ptrdiff_t(last), line);
}
} // namespace

void write_configuration(const std::filesystem::path& game_dir, const std::filesystem::path& save_dir, const Settings& s, int width, int height) {
    // Starts from the user's own file, so that everything this program does not decide keeps the original's value.
    std::vector<std::string> lines;
    if (const auto original = resolve_nocase(game_dir, "XIIIHooligans.ini")) {
        std::ifstream in(*original, std::ios::binary);
        for (std::string l; std::getline(in, l);) { while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back(); lines.push_back(l); }
    } else log::info(log::Cat::App, "the game folder has no XIIIHooligans.ini; using the values the game needs");
    std::vector<Value> values{
        {"DirectDraw", "ScreenWidth", std::to_string(width)}, {"DirectDraw", "ScreenHeight", std::to_string(height)}, {"DirectDraw", "BitsPerPixel", "16"},
        {"DirectSound", "Channels", "2"},      // the engine's default is one
        {"Source", "Movie", "Program"},        // films lie in the game folder, not on a disc
        {"Extensions", "Movie", "m13"},
        // The original installer put its file into the Windows folder, so an existing installation may come without it.
        // Without the name the engine does not open hooligans.x13 and every menu picture stays empty.
        {"Source", "Name", "Hooligans", true}, {"Source", "Volume", "Hooligans", true}, {"DirectSound", "Enabled", "True", true}};
    if (s.log_level == "debug" || s.log_level == "trace") { values.push_back({"Debug", "Mode", "Overwrite"}); values.push_back({"Debug", "Level", "Maximum"}); }
    for (const Value& v : values) set(lines, v);
    std::string text;
    for (const auto& l : lines) text += l + "\r\n";
    if (!write_file_atomic(save_dir / "XIIIHooligans.ini", text)) log::error(log::Cat::App, "cannot write the game's configuration in {}", save_dir.string());
}
} // namespace hgn::game
