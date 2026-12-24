#include "installer/internal.h"
#include <algorithm>
#include <set>

namespace hgn::installer {
std::string_view to_string(Resource r) {
    static constexpr std::string_view kNames[] = {"program", "game data", "campaign levels", "multiplayer levels", "team logos", "films", "music", "settings", "manual"};
    return kNames[size_t(r)];
}
std::string_view to_string(MediaKind k) {
    static constexpr std::string_view kNames[] = {"unknown", "CD-ROM", "ISO image", "CUE/BIN image", "archive", "disc folder", "setup files", "game folder", "music files"};
    return kNames[size_t(k)];
}

namespace detail {
namespace {
constexpr std::string_view kLogix = "594bfdf3c2458d653cc70a2dd4844118e2343644f795ded26d97430108ed9e1d";
constexpr std::string_view kConnection = "a0a955799d888524f6b747db76cdec6639f18e2a11a4d115543f9e353775c5b0";
constexpr std::string_view kGameUsa = "ba52abf320d5e5f62d390a54ea50fe957f2ceed26e8acbd5c0b2f13bb1fce4e9";
constexpr std::string_view kGameEu = "871d350d7c7185c42bd255b25819633bdb2c8cdb1e5c8fe4576c73596df1e815";

constexpr Edition kEditions[] = {
    {"usa", "Hooligans: Storm Over Europe (USA disc)", "USA", Program::Runnable,
     "59688f445ef3bd9de47673c093f1ae2e0c4c684976e9b9f67c6e41c697e88a48", kGameUsa, kLogix, kConnection,
     "c14bdf0cfded4dd017c392e205a2eb6e647769424fc9be3c80b7f842accc3b77", "2002061710334500"},
    {"eu", "Hooligans: Storm Over Europe (European disc, copy-protected program)", "Europe", Program::CopyProtected,
     "dedd406756193009a766bb19706cf35bc870fa5285583c3ce9ecab048dd07f85", kGameEu, kLogix, kConnection,
     "4d051e754477e27e71435f0291e3c6c80d726cf5dd8f1871d2801e635f4927ae", "2002011510225400"},
    // The RIP version and the separate NoCD file have the same program.
    {"modified", "Hooligans: Storm Over Europe (modified NoCD program)", "", Program::Cracked,
     "0c90bd036ae95291a58a96e2cf60d21e33a51129548f20ab13de58298708c005", kGameEu, kLogix, kConnection, "", ""},
};
// Names, sizes and digests of what the setups of both discs install in full, and of the music as we write it (from
// index 01 of each track). Another drive reads audio with another sample offset, so a music digest only confirms.
constexpr KnownFile kFiles[] = {
#include "installer/known_files.inc"
};
constexpr Catalogue kCatalogue{kEditions, kFiles};

unsigned mask_of(std::string_view edition) { return edition == "usa" ? kUsa : edition == "eu" || edition == "modified" ? kEu : kBoth; }
} // namespace

const Catalogue* catalogue_override = nullptr;
const Catalogue& catalogue() { return catalogue_override ? *catalogue_override : kCatalogue; }

const Edition* edition_by(std::string_view Edition::* key, std::string_view value) {
    const auto all = catalogue().editions;
    const auto it = std::ranges::find(all, value, key);
    return value.empty() || it == all.end() ? nullptr : &*it;
}

std::string first_foreign_module(const fs::path& game_dir, const Edition& edition) {
    // Not XIIIConnection.dll: our own code has taken its place, and the game runs without the file.
    const std::pair<std::string_view, std::string_view> modules[] = {{"XIIIGame.dll", edition.game_dll}, {"Logix.dll", edition.logix_dll}};
    for (const auto& [name, digest] : modules) {
        const auto path = resolve_nocase(game_dir, name);
        const auto hash = path ? hash_file(*path) : std::nullopt;
        if (!hash || hash->digest != digest) return std::string(name);
    }
    return {};
}

bool is_required(Resource r) { return r == Resource::Program || r == Resource::GameData || r == Resource::Levels; }

Resource resource_of(std::string_view path) {
    const std::string p = ascii_lower(path);
    for (const auto& f : catalogue().files)
        if (ascii_lower(f.path) == p) return f.resource;
    if (p.starts_with("level/")) return Resource::Levels;
    if (p.starts_with("mplevel/")) return Resource::MultiplayerLevels;
    if (p.starts_with("logos/")) return Resource::Logos;
    if (p.starts_with("music/")) return Resource::Music;
    if (p.ends_with(".m13")) return Resource::Films;
    if (p.ends_with(".exe") || p.ends_with(".dll")) return Resource::Program;
    if (p.ends_with(".x13")) return Resource::GameData;
    if (p.ends_with(".ini")) return Resource::Settings;
    return Resource::Manual;
}

std::string canonical_spelling(std::string_view path) {
    const std::string p = ascii_lower(path);
    for (const auto& f : catalogue().files)
        if (ascii_lower(f.path) == p) return std::string(f.path);
    return std::string(path);
}

Match compare_with_known(std::string_view path, uint64_t size, std::string_view sha256) {
    const std::string p = ascii_lower(path);
    Match out = Match::Unknown;
    for (const auto& f : catalogue().files) {
        if (ascii_lower(f.path) != p) continue;
        if (f.size == size && f.digest == sha256) return Match::Same;
        out = Match::Different;
    }
    return out;
}

bool is_stand_in(std::string_view path, uint64_t size) {
    // The RIP version has 29,876-byte films without content, and 1,440-byte subtitle films. The smallest real one has 267,488.
    if (size > 65'536) return false;
    const std::string p = ascii_lower(path);
    return std::ranges::any_of(catalogue().files, [&](const KnownFile& f) { return f.resource == Resource::Films && f.size > size && ascii_lower(f.path) == p; });
}

std::vector<MissingResource> missing_resources(std::string_view edition, const Presence& have) {
    const unsigned mask = mask_of(edition);
    std::vector<MissingResource> out;
    const auto add = [&](const KnownFile& f, bool placeholder) {
        auto it = std::ranges::find_if(out, [&](const MissingResource& m) { return m.resource == f.resource && m.placeholder == placeholder; });
        if (it == out.end()) it = out.insert(out.end(), MissingResource{f.resource, {}, is_required(f.resource), placeholder});
        if (!std::ranges::contains(it->files, f.path)) it->files.emplace_back(f.path);
    };
    for (const auto& f : catalogue().files) {
        // hooligans-native writes the settings itself, and settings.exe is a Windows tool.
        if (f.resource == Resource::Settings) continue;
        // For an unknown edition a file only counts when both known ones have it.
        if (mask == kBoth ? f.editions != kBoth && std::ranges::none_of(catalogue().files, [&](const KnownFile& o) { return o.path == f.path && o.editions != f.editions; }) : !(f.editions & mask)) continue;
        const auto it = have.find(ascii_lower(f.path));
        if (it == have.end()) add(f, false);
        else if (is_stand_in(f.path, it->second)) add(f, true);
    }
    return out;
}

Presence presence_of(const fs::path& game_dir, std::string_view edition) {
    Presence out;
    std::set<std::string_view> seen;
    const unsigned mask = mask_of(edition);
    for (const auto& f : catalogue().files) {
        if (!(f.editions & mask) || !seen.insert(f.path).second) continue;
        std::error_code ec;
        const auto path = resolve_nocase(game_dir, f.path);
        if (!path || !fs::is_regular_file(*path, ec)) continue;
        if (const uint64_t size = fs::file_size(*path, ec); !ec) out.emplace(ascii_lower(f.path), size);
    }
    return out;
}

void add_altered(std::vector<MissingResource>& out, std::string_view edition, const std::vector<FileEntry>& files) {
    if (!edition_by(&Edition::id, edition)) return;
    for (const auto& f : files) {
        const Resource r = resource_of(f.path);
        if (r == Resource::Music || r == Resource::Settings || r == Resource::Program || is_stand_in(f.path, f.size)) continue;
        if (compare_with_known(f.path, f.size, f.digest) != Match::Different) continue;
        auto it = std::ranges::find_if(out, [&](const MissingResource& m) { return m.resource == r && m.placeholder; });
        if (it == out.end()) it = out.insert(out.end(), MissingResource{r, {}, is_required(r), true});
        it->files.push_back(f.path);
    }
}

std::vector<MissingResource> lacking(std::string_view edition, const std::vector<FileEntry>& files) {
    Presence have;
    for (const auto& f : files) have.emplace(ascii_lower(f.path), f.size);
    auto out = missing_resources(edition, have);
    add_altered(out, edition, files);
    return out;
}

std::string describe_missing(const std::vector<MissingResource>& all) {
    std::string out;
    for (const auto& m : all) out += std::format("{}{} ({}{} {})", out.empty() ? "" : ", ", to_string(m.resource), m.files.size(), m.placeholder ? " incomplete" : "", m.files.size() == 1 ? "file" : "files");
    return out;
}
} // namespace detail
} // namespace hgn::installer
