#include "image/player_texts.h"
#include "core/log.h"
#include "core/paths.h"
#include <algorithm>
#include <charconv>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <openssl/evp.h>
#include <vector>

namespace hgn::image {
namespace {
constexpr std::string_view kFormat = "hooligans-native program texts 1", kEnd = "end ";
constexpr uint32_t kLongest = 256;
constexpr uintmax_t kLargestFile = 16u << 20;

struct OwnWord { addr at; const char* text; };
constexpr OwnWord kOwnWords[] = {
    // Time that is over, counters of the missions, the other side. The names of the weapons are not here: the game shows pictures and only
    // asks whether there is a name.
    {0x52b75c, "00:00"}, {0x52b870, "POINTS"}, {0x52b878, "AWAY"}, {0x52b880, "RIVAL"},
    {0x53022c, "NO TEAM NAME"}, {0x5302cc, "COMPUTER"},
    // states of loading, in their order
    {0x5318ec, "Please wait"}, {0x531878, "Streets"}, {0x53180c, "Pictures"}, {0x531798, "Ground"}, {0x531780, "Small map"}, {0x53176c, "Teams"}, {0x531754, "Controls and sounds"},
    {0x53169c, "Ready"},
    {0x52a030, "hooligans-native"}, {0x53c0fc, "hooligans-native"},
    // Credits: this port under the titles "NAME", "SPECIALITY" and once "AKA". The font has capitals only. The pictures show the makers of
    // the original, so there are no names of persons.
    {0x52dfb8, "THIS PORT"}, {0x52df8c, "THE GAME IN C++"},
    {0x52dedc, "GRAPHICS"}, {0x52deb0, "VULKAN AND OPENGL"},
    {0x52de30, "SOUND"}, {0x52de00, "MIXED WITH SDL"},
    {0x52dd50, "FILMS"}, {0x52dd24, "READ WITH FFMPEG"},
    {0x52dc88, "INPUT"}, {0x52dc68, "SDL EVENTS"},
    {0x52dc18, "LAUNCHER"}, {0x52dbe8, "MADE WITH QT"},
    {0x52db74, "NETWORK"}, {0x52db4c, "LINUX SOCKETS"},
    {0x52dac4, "RULES"}, {0x52da84, "REWRITTEN IN C++"},
    {0x52da14, "IMPORT"}, {0x52d9ec, "READS YOUR DISC"},
    {0x52d958, "CHECKSUMS"}, {0x52d930, "OPENSSL"},
    {0x52d878, "ARCHIVES"}, {0x52d83c, "LIBARCHIVE, ZLIB"},
    {0x52d798, "LICENCE"}, {0x52d790, "GPL 3.0"},
    {0x52d744, "TESTS"}, {0x52d710, "GOOGLETEST"},
    {0x52d660, "LANGUAGES"}, {0x52d62c, "EN, DE, TR"},
    {0x52d594, "SOURCE CODE"}, {0x52d570, "ON GITHUB"},
    {0x52d4cc, "THANKS"}, {0x52d4a4, "TO THE FIRST MAKERS"},
};

std::vector<addr> places_of(const Description& d) {
    std::vector<addr> all;
    for (const PlayerTexts& t : d.player_texts) all.insert(all.end(), t.places);
    std::ranges::sort(all);
    return all;
}
std::string read_file(const std::filesystem::path& path) {
    std::error_code ec;
    if (const auto size = std::filesystem::file_size(path, ec); ec || size > kLargestFile) return {};
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}
bool is_readable_program(std::string_view file) {
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned size = 0;
    if (EVP_Digest(file.data(), file.size(), digest, &size, EVP_sha256(), nullptr) != 1) return false;
    std::string hex;
    for (unsigned i = 0; i < size; ++i) hex += std::format("{:02x}", digest[i]);
    return hex == kReadableProgram;
}
std::optional<uint32_t> number(std::string_view s, int base) {
    uint32_t v = 0;
    const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), v, base);
    return error == std::errc() && end == s.data() + s.size() && !s.empty() ? std::optional(v) : std::nullopt;
}
std::optional<std::string> unescape(std::string_view s) {
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] < ' ' || s[i] > '~') return std::nullopt;
        if (s[i] != '\\') { out += s[i]; continue; }
        const auto code = s.substr(i + 1, 1) == "x" && i + 4 <= s.size() ? number(s.substr(i + 2, 2), 16) : std::nullopt;
        if (!code || !*code) return std::nullopt;
        out += char(*code);
        i += 3;
    }
    return out;
}
} // namespace

uint32_t room_for_text(const Description& d, addr at) {
    addr next = d.free;
    const auto look = [&](addr a) { if (a > at && a < next) next = a; };
    for (const PlayerTexts& t : d.player_texts) for (const addr a : t.places) look(a);
    for (const Name& n : d.names) look(n.at);
    for (const Row& r : d.rows) look(r.at);
    for (const Variable& v : d.variables) look(v.at);
    for (const Table& t : d.tables) look(t.at - 4);
    for (const ShortTable& t : d.short_tables) look(t.at);
    return std::min(next - at, kLongest);
}

std::optional<PlayerWords> words_of_program(const Description& d, std::span<const uint8_t> file) {
    const auto word = [&](size_t at, size_t bytes = 4) { uint32_t v = 0; if (at <= file.size() && bytes <= file.size() - at) std::memcpy(&v, &file[at], bytes); return v; };
    const size_t header = word(0x3c), sections = header + 24 + word(header + 20, 2), count = word(header + 6, 2);
    PlayerWords out;
    for (const addr at : places_of(d)) {
        const uint32_t offset = at - d.preferred;
        size_t place = file.size();
        for (size_t s = 0; s < count; ++s) {
            const size_t row = sections + s * 40;
            if (const uint32_t start = word(row + 12); offset >= start && offset - start < word(row + 16)) place = size_t(offset - start) + word(row + 20);
        }
        if (place >= file.size()) return std::nullopt;
        const auto rest = file.subspan(place, std::min<size_t>(file.size() - place, room_for_text(d, at)));
        const auto end = std::ranges::find(rest, 0);
        if (end == rest.end()) return std::nullopt;
        out.emplace(at, std::string(rest.begin(), end));
    }
    return out;
}

std::string to_file(const PlayerWords& words) {
    std::string out = std::string(kFormat) + "\n";
    for (const auto& [at, text] : words) {
        out += std::format("{:08x} ", at);
        for (size_t i = 0; i < text.size(); ++i) {
            const char c = text[i];
            if (c < ' ' || c > '~' || c == '\\' || (c == ' ' && i + 1 == text.size())) out += std::format("\\x{:02x}", uint8_t(c));
            else out += c;
        }
        out += '\n';
    }
    return out + std::format("{}{}\n", kEnd, words.size());
}

std::optional<PlayerWords> words_of_file(const Description& d, std::string_view file) {
    const auto next_line = [&]() -> std::optional<std::string_view> {
        const size_t end = file.find('\n');
        if (end == file.npos) return std::nullopt;
        std::string_view line = file.substr(0, end);
        file.remove_prefix(end + 1);
        if (line.ends_with('\r')) line.remove_suffix(1);
        return line;
    };
    if (next_line() != kFormat) return std::nullopt;
    PlayerWords out;
    for (const addr at : places_of(d)) {
        const auto line = next_line();
        if (!line || line->size() < 9 || (*line)[8] != ' ' || number(line->substr(0, 8), 16) != at) return std::nullopt;
        auto text = unescape(line->substr(9));
        if (!text || text->size() >= room_for_text(d, at)) return std::nullopt;
        out.emplace(at, std::move(*text));
    }
    if (next_line() != std::format("{}{}", kEnd, out.size()) || !file.empty()) return std::nullopt;
    return out;
}

PlayerWords own_words(const Description& d) {
    PlayerWords out;
    for (const PlayerTexts& t : d.player_texts) {
        const std::string_view use = t.use;
        size_t team = t.places.size();            // the first team has the highest address
        for (const addr at : t.places) {
            const auto own = std::ranges::find(kOwnWords, at, &OwnWord::at);
            // A cheat is typed with letters, so this word cannot be typed. An empty one would match everything.
            out.emplace(at, use == "words of the cheats" ? "-" : use == "names of the teams" ? std::format("TEAM {}", team--) : own != std::end(kOwnWords) ? own->text : "");
        }
    }
    return out;
}

PlayerWords find_player_words(const Description& d, const std::filesystem::path& game_dir) {
    if (d.player_texts.empty()) return {};
    if (const auto path = resolve_nocase(game_dir, kTextsFile)) {
        if (auto words = words_of_file(d, read_file(*path))) return std::move(*words);
        log::warn(log::Cat::Compat, "{} is damaged or of another version", path->string());
    }
    if (const auto path = resolve_nocase(game_dir, "Hooligans.exe")) {
        const std::string file = read_file(*path);
        if (is_readable_program(file))
            if (auto words = words_of_program(d, {reinterpret_cast<const uint8_t*>(file.data()), file.size()})) return std::move(*words);
    }
    log::info(log::Cat::Compat, "the texts of the original program are not there; the game shows words of hooligans-native");
    return own_words(d);
}
} // namespace hgn::image
