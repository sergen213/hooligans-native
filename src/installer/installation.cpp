// Installations that already exist: listing, identification, validation, registration.
#include "installer/internal.h"
#include <algorithm>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <iterator>
#include <unistd.h>
#include "core/log.h"

namespace hgn::installer {
namespace detail {
namespace {
std::string edition_for(const GameVersion& v, const std::optional<Manifest>& m) { return v.id != "unknown" || !m ? v.id : m->version.id; }

std::vector<MissingResource> missing_in(const fs::path& dir, const GameVersion& version, const std::optional<Manifest>& manifest) {
    const std::string edition = edition_for(version, manifest);
    auto out = missing_resources(edition, presence_of(dir, edition));
    if (version.original_texts) std::erase_if(out, [](const MissingResource& m) { return m.resource == Resource::Texts; });
    if (manifest) add_altered(out, edition, manifest->files);
    return out;
}

// Without a record: every known file that is there, and those the game needs.
std::vector<FileEntry> expected_files(const std::string& edition, const Presence& have) {
    std::vector<FileEntry> out;
    for (const auto& f : catalogue().files) {
        const bool here = have.contains(ascii_lower(f.path));
        if (f.resource == Resource::Settings || f.resource == Resource::Program || f.resource == Resource::Texts || f.resource == Resource::Music || (!here && !is_required(f.resource)) || (edition == "usa" && !(f.editions & kUsa)) || ((edition == "eu" || edition == "modified") && !(f.editions & kEu))) continue;
        if (!std::ranges::contains(out, f.path, &FileEntry::path)) out.push_back({std::string(f.path), f.size, {}});
    }
    return out;
}

// Sorts everything that validation does not compare into `additional` and `ignored`.
void find_additional(const fs::path& game_dir, const std::string& edition, const std::vector<FileEntry>& compared, Validation& out, const std::atomic<bool>* cancel) {
    std::map<std::string, std::string> spelling; // lower case -> as looked up
    for (const auto& f : compared) spelling.emplace(ascii_lower(f.path), f.path);
    const Presence known = presence_of(game_dir, edition);
    size_t entries = 0, saves = 0;
    std::vector<fs::path> folders{game_dir};
    while (!folders.empty() && !(cancel && *cancel)) {
        const fs::path folder = std::move(folders.back());
        folders.pop_back();
        std::error_code ec, ignored;
        fs::directory_iterator it(folder, ec), end;
        for (; !ec && it != end; it.increment(ec)) {
            if (++entries > kMaxEntries) { out.ignored.push_back({".", std::format("only the first {} entries were looked at", kMaxEntries)}); return; }
            const std::string path = it->path().lexically_relative(game_dir).string(), lower = ascii_lower(path);
            if (it->is_directory(ignored)) {
                if (it->is_symlink(ignored)) out.ignored.push_back({path + "/", "a linked folder; additional files in it are not listed"});
                else folders.push_back(it->path());
                continue;
            }
            if (path == kManifestName) { out.ignored.push_back({path, "the import record"}); continue; }
            if (lower == ascii_lower(kSettingsFile)) { out.ignored.push_back({path, "the settings, which may be changed"}); continue; }
            if (lower.starts_with("save/")) { ++saves; continue; }
            if (is_program_file(lower)) { out.ignored.push_back({path, "a program file of the original, which is not needed"}); continue; }
            const auto listed = spelling.find(lower);
            const bool is_known = known.contains(lower);
            // Of two names that differ only in case the game sees one; the other is additional.
            const auto used = listed != spelling.end() || is_known ? resolve_nocase(game_dir, listed != spelling.end() ? listed->second : canonical_spelling(lower)) : std::nullopt;
            if (!used || *used != it->path()) out.additional.push_back(path);
            else if (listed == spelling.end()) out.ignored.push_back({path, "a file of the game that was not imported; its content was not compared"});
            else if (is_custom_level(path)) out.ignored.push_back({path, "a custom level, which may be changed"});
        }
        if (ec) out.ignored.push_back({folder == game_dir ? "." : folder.lexically_relative(game_dir).string() + "/", std::format("cannot be read: {}", ec.message())});
    }
    if (saves) out.ignored.push_back({"save/", std::format("saved games, {} {}", saves, saves == 1 ? "file" : "files")});
    std::ranges::sort(out.additional);
    std::ranges::sort(out.ignored, {}, &Validation::Ignored::path);
}
} // namespace

bool has_texts(const fs::path& dir) {
    if (const auto file = resolve_nocase(dir, kTextsFile)) {
        std::ifstream in(*file, std::ios::binary);
        if (image::words_of_file(image::kHooligans, std::string(std::istreambuf_iterator<char>(in), {}))) return true;
    }
    const auto exe = resolve_nocase(dir, kExeName);
    const auto hash = exe ? hash_file(*exe) : std::nullopt;
    return hash && is_readable(hash->digest);
}

Validation validate(const fs::path& game_dir, bool full_hash, const ProgressFn& progress, const std::atomic<bool>* cancel) {
    using Kind = ValidationIssue::Kind;
    Validation out;
    std::error_code ec;
    if (!fs::is_directory(game_dir, ec)) {
        out.issues.push_back({game_dir.string(), Kind::Missing, "the directory does not exist"});
        return out;
    }
    out.version = identify(game_dir);
    const auto manifest = load_manifest(game_dir);
    const std::string edition = edition_for(out.version, manifest);
    const auto files = manifest ? manifest->files : expected_files(edition, presence_of(game_dir, edition));
    if (!manifest && fs::exists(game_dir / kManifestName, ec)) out.issues.push_back({std::string(kManifestName), Kind::Damaged, "the import record is unreadable"});

    uint64_t total = 0, done = 0;
    for (const auto& f : files) total += f.size;
    for (const auto& f : files) {
        if (cancel && *cancel) break;
        if (ascii_lower(f.path) == ascii_lower(kSettingsFile) || is_program_file(f.path) || is_custom_level(f.path)) continue;
        const auto report = [&](double fraction) { if (progress) progress({Stage::Verify, std::min(1.0, fraction), f.path}); };
        const auto issue = [&](Kind kind, std::string detail) { out.issues.push_back({f.path, kind, std::move(detail), is_required(resource_of(f.path))}); };
        report(total ? double(done) / double(total) : 0);
        ++out.checked_files;
        const uint64_t base = done;
        done += f.size;
        const auto path = resolve_nocase(game_dir, f.path);
        if (!path) { issue(Kind::Missing, "missing"); continue; }
        if (!fs::is_regular_file(fs::status(*path, ec))) { issue(Kind::Damaged, "not a file"); continue; }
        const uint64_t size = fs::file_size(*path, ec);
        if (!manifest && is_stand_in(f.path, size)) continue; // listed in `missing`
        if (ec || size != f.size) { issue(Kind::WrongSize, std::format("{} bytes instead of {}", size, f.size)); continue; }
        if (!full_hash) {
            const int fd = ::open(path->c_str(), O_RDONLY | O_CLOEXEC);
            if (fd < 0) { issue(Kind::Unreadable, std::strerror(errno)); continue; }
            ::close(fd);
            continue;
        }
        uint64_t read = 0;
        const auto hash = hash_file(*path, cancel, [&](uint64_t n) { read += n; report(total ? double(base + read) / double(total) : 1); });
        if (!hash) {
            if (errno != ECANCELED) issue(Kind::Unreadable, std::strerror(errno));
        } else if (f.digest.empty() ? compare_with_known(f.path, hash->size, hash->digest) == Match::Different : hash->digest != f.digest) issue(Kind::Damaged, "the content differs from the original");
    }
    out.missing = missing_in(game_dir, out.version, manifest);
    find_additional(game_dir, edition, files, out, cancel);
    out.ok = out.issues.empty() && !(cancel && *cancel);
    out.complete = out.ok && out.missing.empty();
    return out;
}

Installation describe(const Paths& paths, const fs::path& game_dir) {
    std::error_code ec;
    Installation out;
    out.game_dir = fs::weakly_canonical(game_dir, ec);
    if (ec || out.game_dir.empty()) out.game_dir = fs::absolute(game_dir, ec);
    if (!out.game_dir.has_filename()) out.game_dir = out.game_dir.parent_path();
    const bool in_installs = out.game_dir.parent_path() == fs::weakly_canonical(paths.installs(), ec);
    const auto manifest = load_manifest(out.game_dir);
    out.id = in_installs ? out.game_dir.filename().string() : "ext-" + sha256_text(out.game_dir.native()).substr(0, 12);
    out.managed = manifest.has_value() || in_installs;
    out.version = identify(out.game_dir);
    if (manifest) {
        out.imported_at = manifest->imported_at;
        if (!manifest->sources.empty()) out.media = manifest->sources.front().path;
    }
    out.missing = missing_in(out.game_dir, out.version, manifest);
    return out;
}
} // namespace detail

using namespace detail;

GameVersion identify(const fs::path& game_dir) {
    try {
        const auto digest_of = [&](std::string_view name) {
            const auto path = resolve_nocase(game_dir, name);
            const auto hash = path ? hash_file(*path) : std::nullopt;
            return hash ? hash->digest : std::string();
        };
        GameVersion v{"unknown", "Hooligans: Storm Over Europe (unknown edition)", "directory", {}, false, Program::Unknown, false};
        const Edition* edition = nullptr;
        if (const auto manifest = load_manifest(game_dir)) {
            v = manifest->version;
            edition = edition_by(&Edition::id, v.id);
        } else {
            v.exe_sha256 = digest_of(kExeName);
            if ((edition = edition_by(&Edition::exe, v.exe_sha256))) v.program = edition->program;
            else if (v.exe_sha256.empty()) edition = edition_by_logo(digest_of);
        }
        if (edition) { v.id = edition->id; v.label = edition->label; }
        v.supported = resolve_nocase(game_dir, kMainArchive) && resolve_nocase(game_dir, kSecondArchive);
        if (!edition && !v.supported) v.label = std::format("No {} and {} found", kMainArchive, kSecondArchive);
        v.original_texts = has_texts(game_dir);
        return v;
    } catch (const std::exception& e) {
        log::error(log::Cat::Installer, "identify {}: {}", game_dir.string(), e.what());
        return {"unknown", "Unreadable", "directory", {}, false, Program::Unknown, false};
    }
}

Validation validate(const fs::path& game_dir, bool full_hash) {
    try {
        return detail::validate(game_dir, full_hash, {}, nullptr);
    } catch (const std::exception& e) {
        Validation out;
        out.issues.push_back({game_dir.string(), ValidationIssue::Kind::Unreadable, e.what()});
        return out;
    }
}

std::vector<Installation> list_installations(const Paths& paths) {
    std::vector<Installation> out;
    try {
        const auto add = [&](const fs::path& dir) {
            auto i = describe(paths, dir);
            if (!std::ranges::contains(out, i.game_dir, &Installation::game_dir)) out.push_back(std::move(i));
        };
        const Registry registry = load_registry(paths);
        std::vector<fs::path> roots{paths.installs()};
        roots.insert(roots.end(), registry.import_roots.begin(), registry.import_roots.end());
        for (const auto& root : roots) {
            std::error_code ec;
            std::vector<fs::path> dirs;
            for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec)) {
                std::error_code ignored;
                const fs::path& dir = it->path();
                if (!it->is_directory(ignored) || dir.filename().native().contains(kStagingInfix)) continue;
                // Below our own directory a game without a manifest is still ours (and repairable).
                if (load_manifest(dir) || (root == roots.front() && (fs::exists(dir / kManifestName, ignored) || resolve_nocase(dir, kMainArchive)))) dirs.push_back(dir);
            }
            std::ranges::sort(dirs);
            for (const auto& d : dirs) add(d);
        }
        for (const auto& d : registry.directories)
            if (resolve_nocase(d, kMainArchive)) add(d);
    } catch (const std::exception& e) {
        log::error(log::Cat::Installer, "listing installations: {}", e.what());
    }
    return out;
}

Result register_directory(const Paths& paths, const fs::path& game_dir) {
    try {
        std::error_code ec;
        const fs::path dir = fs::canonical(game_dir, ec);
        if (ec || !fs::is_directory(dir, ec)) return {Error::NotFound, std::format("\"{}\" is not a directory.", game_dir.string()), {}};
        if (!resolve_nocase(dir, kMainArchive))
            return {Error::NotHooligans, std::format("\"{}\" does not contain the game: {} is expected there.", dir.string(), kMainArchive), {}};
        if (!valid_utf8(dir.native())) return {Error::Io, "The directory name is not valid UTF-8.", {}};
        const auto known = list_installations(paths);
        if (const auto it = std::ranges::find(known, dir, &Installation::game_dir); it != known.end()) return {Error::None, {}, *it};
        Registry registry = load_registry(paths);
        registry.directories.push_back(dir.string());
        if (!save_registry(paths, registry)) return {Error::Io, std::format("The list of installations in \"{}\" cannot be written.", paths.data.string()), {}};
        log::info(log::Cat::Installer, "registered {}", dir.string());
        return {Error::None, {}, describe(paths, dir)};
    } catch (const std::exception& e) {
        return {Error::Io, e.what(), {}};
    }
}
} // namespace hgn::installer
