#include "installer/internal.h"
#include <algorithm>
#include <set>

namespace hgn::installer {
std::string_view to_string(Resource r) {
    static constexpr std::string_view kNames[] = {"program", "game data", "campaign levels", "multiplayer levels", "team logos", "films", "music", "settings", "manual", "texts of the program"};
    return kNames[size_t(r)];
}
std::string_view to_string(MediaKind k) {
    static constexpr std::string_view kNames[] = {"unknown", "CD-ROM", "ISO image", "CUE/BIN image", "archive", "disc folder", "setup files", "game folder", "music files"};
    return kNames[size_t(k)];
}

namespace detail {
namespace {
constexpr Edition kEditions[] = {
    {"usa", "Hooligans: Storm Over Europe (USA disc)", "USA", Program::Readable, image::kReadableProgram,
     "c14bdf0cfded4dd017c392e205a2eb6e647769424fc9be3c80b7f842accc3b77", "2002061710334500"},
    {"eu", "Hooligans: Storm Over Europe (European disc)", "Europe", Program::CopyProtected,
     "dedd406756193009a766bb19706cf35bc870fa5285583c3ce9ecab048dd07f85",
     "4d051e754477e27e71435f0291e3c6c80d726cf5dd8f1871d2801e635f4927ae", "2002011510225400"},
    // The RIP version and the separate NoCD file have the same program.
    {"modified", "Hooligans: Storm Over Europe (RIP or NoCD version)", "", Program::Cracked,
     "0c90bd036ae95291a58a96e2cf60d21e33a51129548f20ab13de58298708c005", "", ""},
};
// Names, sizes and digests of what the setups of both discs install in full, and of the music as we write it (from
// index 01 of each track). Another drive reads audio with another sample offset, so a music digest only confirms. The file with the texts
// is also written by us, from the USA program: a change of its format needs the new digest here.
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

const Edition* edition_by_logo(const std::function<std::string(std::string_view)>& digest_of) {
    for (const auto& f : catalogue().files)
        if (f.resource == Resource::Logos && f.editions != kBoth && digest_of(f.path) == f.digest) return edition_by(&Edition::id, f.editions == kUsa ? "usa" : "eu");
    return nullptr;
}
bool is_readable(std::string_view exe_sha256) {
    const Edition* e = edition_by(&Edition::exe, exe_sha256);
    return e && e->program == Program::Readable;
}
bool is_program_file(std::string_view path) {
    const std::string p = ascii_lower(path);
    return std::ranges::any_of(catalogue().files, [&](const KnownFile& f) { return f.resource == Resource::Program && ascii_lower(f.path) == p; });
}

bool is_custom_level(std::string_view path) {
    const std::string p = ascii_lower(path);
    if (!(p.starts_with("level/") || p.starts_with("mplevel/")) || !p.ends_with(".x13")) return false;
    return std::ranges::none_of(catalogue().files, [&](const KnownFile& f) {
        return (f.resource == Resource::Levels || f.resource == Resource::MultiplayerLevels) && ascii_lower(f.path) == p;
    });
}

bool is_required(Resource r) { return r == Resource::GameData || r == Resource::Levels; }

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
        // hooligans-native writes the settings itself and has taken the place of the programs.
        if (f.resource == Resource::Settings || f.resource == Resource::Program) continue;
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
        if (r == Resource::Music || r == Resource::Settings || r == Resource::Program || r == Resource::Texts || is_stand_in(f.path, f.size)) continue;
        if (compare_with_known(f.path, f.size, f.digest) != Match::Different) continue;
        auto it = std::ranges::find_if(out, [&](const MissingResource& m) { return m.resource == r && m.placeholder; });
        if (it == out.end()) it = out.insert(out.end(), MissingResource{r, {}, is_required(r), true});
        it->files.push_back(f.path);
    }
}

bool has_texts(const std::vector<FileEntry>& files) {
    return std::ranges::any_of(files, [](const FileEntry& f) { const std::string p = ascii_lower(f.path); return p == kTextsFile || (p == ascii_lower(kExeName) && is_readable(f.digest)); });
}

std::vector<MissingResource> lacking(std::string_view edition, const std::vector<FileEntry>& files) {
    Presence have;
    for (const auto& f : files) have.emplace(ascii_lower(f.path), f.size);
    auto out = missing_resources(edition, have);
    if (has_texts(files)) std::erase_if(out, [](const MissingResource& m) { return m.resource == Resource::Texts; });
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
