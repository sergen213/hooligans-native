// Import, supplement and repair. Everything is written below a locked staging directory next to the destination and
// becomes visible through one rename (import) or one rename per file (supplement, repair).
#include "installer/internal.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <fstream>
#include <random>
#include <set>
#include <sys/file.h>
#include <sys/stat.h>
#include <unistd.h>
#include "core/atomic_file.h"
#include "core/log.h"
#include "version.h"

namespace hgn::installer {
namespace detail {
namespace {
constexpr std::string_view kMarker = ".hooligans-native-staging";
constexpr std::string_view kStagingPrefix = "hooligans.staging-";
constexpr uint64_t kMusicTolerance = 5 * 176'400; // drives and pressings cut tracks differently by a moment

// <state>/logs/import-<time>.log, mirrored into the application log.
class ImportLog {
public:
    ImportLog(const Paths& paths, std::string_view what) {
        const fs::path dir = paths.log_file().parent_path();
        std::error_code ec;
        fs::create_directories(dir, ec);
        out_.open(dir / std::format("{}-{:%Y%m%d-%H%M%S}.log", what, std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now())), std::ios::app);
        line(std::format("hooligans-native {} {} {}", HGN_VERSION, what, iso_time()));
    }
    void line(std::string_view s) {
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - start_).count();
        out_ << std::format("[{:8.3f}] {}", t, s) << std::endl;
        log::debug(log::Cat::Installer, "{}", s);
    }
private:
    std::chrono::steady_clock::time_point start_ = std::chrono::steady_clock::now();
    std::ofstream out_;
};

void sync_directory(const fs::path& p) {
    if (const int fd = ::open(p.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC); fd >= 0) { ::fsync(fd); ::close(fd); }
}

// The directory is flock()ed for as long as the import runs; the kernel drops the lock with the process, which is
// how remove_stale_staging() tells an interrupted import from a running one.
class Staging {
public:
    explicit Staging(const fs::path& root) {
        for (int attempt = 0; attempt < 5; ++attempt) {
            std::random_device random;
            dir_ = root / std::format("{}{:08x}{:08x}", kStagingPrefix, random(), random());
            if (::mkdir(dir_.c_str(), 0700) != 0) {
                if (errno == EEXIST) continue;
                throw Failure(errno == ENOSPC ? Error::NoSpace : Error::Io, std::format("\"{}\" is not writable: {}.", root.string(), std::strerror(errno)));
            }
            fd_ = ::open(dir_.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
            // Some network and FUSE filesystems have no locks; the import itself does not depend on it.
            // A concurrent cleanup may take the still empty directory for a stale one: it then holds the lock or
            // has already deleted the directory, and we try again under another name.
            const bool taken = fd_ >= 0 && ::flock(fd_, LOCK_EX | LOCK_NB) != 0 && errno == EWOULDBLOCK;
            std::error_code ec;
            if (!taken && std::ofstream(dir_ / kMarker) && fs::create_directory(content(), ec)) return;
            if (fd_ >= 0) ::close(fd_);
        }
        throw Failure(Error::Io, std::format("No temporary directory can be created in \"{}\".", root.string()));
    }
    ~Staging() {
        std::error_code ec;
        fs::remove_all(dir_, ec);
        if (ec) log::warn(log::Cat::Installer, "cannot remove {}: {}", dir_.string(), ec.message());
        if (fd_ >= 0) ::close(fd_);
    }
    Staging(const Staging&) = delete;
    Staging& operator=(const Staging&) = delete;
    fs::path content() const { return dir_ / "content"; }
    fs::path scratch(std::string_view name) const { return dir_ / name; }
private:
    fs::path dir_;
    int fd_ = -1;
};

bool remove_stale_below(const fs::path& root) {
    bool any = false;
    std::error_code ec;
    std::vector<fs::path> dirs;
    for (fs::directory_iterator it(root, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().filename().native().starts_with(kStagingPrefix)) dirs.push_back(it->path());
    for (const auto& dir : dirs) {
        std::error_code ignored;
        const int fd = ::open(dir.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (fd < 0) continue;
        // Only what we marked, or an empty directory from a crash before the marker was written.
        const bool ours = fs::exists(dir / kMarker, ignored) || fs::is_empty(dir, ignored);
        if (ours && (::flock(fd, LOCK_EX | LOCK_NB) == 0 || errno != EWOULDBLOCK)) {
            // The marker goes last, so that an interrupted cleanup is still recognised as ours.
            std::vector<fs::path> parts;
            for (fs::directory_iterator it(dir, ignored), end; !ignored && it != end; it.increment(ignored))
                if (it->path().filename() != kMarker) parts.push_back(it->path());
            for (const auto& p : parts) fs::remove_all(p, ignored);
            fs::remove_all(dir, ignored);
            log::info(log::Cat::Installer, "removed interrupted import {}", dir.string());
            any = true;
        }
        ::close(fd);
    }
    return any;
}

void check_space(const fs::path& at, uint64_t need, const Context& context) {
    context.report(Stage::CheckSpace, 0);
    const uint64_t have = free_bytes(at);
    context.line(std::format("space: need {} bytes, have {} at {}", need, have, at.string()));
    if (have < need) throw Failure(Error::NoSpace, std::format("Not enough free space at \"{}\": {} MB needed, {} MB available.", at.string(), (need + 999'999) / 1'000'000, have / 1'000'000));
}

// ---- file lists ----------------------------------------------------------------------------------------------
auto entry_of(auto& files, std::string_view path) {
    return std::ranges::find(files, ascii_lower(path), [](const FileEntry& f) { return ascii_lower(f.path); });
}
bool is_settings(std::string_view path) { return ascii_lower(path) == ascii_lower(kSettingsFile); }

// Settings may differ, and older imports have the program files instead of the texts.
bool same_files(std::vector<FileEntry> a, std::vector<FileEntry> b) {
    if (has_texts(a) != has_texts(b)) return false;
    const auto normal = [](std::vector<FileEntry>& v) {
        std::erase_if(v, [](const FileEntry& f) { return is_settings(f.path) || is_program_file(f.path) || ascii_lower(f.path) == kTextsFile; });
        for (auto& f : v) f.path = ascii_lower(f.path);
        std::ranges::sort(v, {}, &FileEntry::path);
    };
    normal(a);
    normal(b);
    return std::ranges::equal(a, b, [](const FileEntry& x, const FileEntry& y) { return x.digest == y.digest && x.path == y.path; });
}

// Fills in size and SHA-256 and flushes each file. Paths are relative to dir.
void hash_files(const fs::path& dir, std::vector<FileEntry>& files, const Context& context) {
    uint64_t total = 0, done = 0;
    for (const auto& f : files) total += f.size;
    for (auto& f : files) {
        const auto hash = hash_file(dir / f.path, context.cancel, [&](uint64_t n) {
            done += n;
            context.report(Stage::Verify, total ? std::min(1.0, double(done) / double(total)) : 1.0, f.path);
        }, true);
        if (!hash) {
            const int error = errno;
            context.check();
            throw Failure(error == ENOSPC ? Error::NoSpace : Error::Io, std::format("\"{}\" could not be written: {}.", f.path, std::strerror(error)));
        }
        f.digest = hash->digest;
        f.size = hash->size;
    }
}

// Writes and hashes. What the game can do without is left out when the medium is damaged there; the result then lacks it.
std::vector<FileEntry> write_items(const Medium& medium, const std::vector<Item>& items, const fs::path& to, std::vector<std::string>& notes, const Context& context) {
    std::vector<FileEntry> out;
    for (const bool music : {false, true}) {
        uint64_t total = 0, done = 0;
        for (const auto& i : items) if ((i.track != nullptr) == music) total += i.size;
        for (const auto& i : items) {
            if ((i.track != nullptr) != music) continue;
            const uint64_t before = done;
            const auto on_bytes = [&](uint64_t n) {
                done += n;
                context.report(music ? Stage::Music : Stage::Extract, total ? std::min(1.0, double(done) / double(total)) : 1.0, i.path);
            };
            on_bytes(0);
            try {
                write_item(medium, i, to / i.path, context, on_bytes);
                out.push_back({i.path, i.size, {}});
                if (music && is_silent(*i.track->pcm, 0, i.track->pcm->size())) notes.push_back(std::format("Audio track {} of this disc is completely silent.", i.track->number));
            } catch (const Failure& f) {
                if (f.code != Error::InvalidData || is_required(i.resource)) throw;
                notes.push_back(std::format("Left out: {} ({})", i.path, f.message));
                done = before + i.size;
            }
        }
    }
    hash_files(to, out, context);
    context.line(std::format("wrote and hashed {} files", out.size()));
    return out;
}

// ---- media ---------------------------------------------------------------------------------------------------
Medium look_at(const fs::path& path, const Context& context) {
    context.report(Stage::Inspect, 0, path.filename().string());
    Medium m = open_medium(path, context);
    const MediaInfo& i = m.info;
    context.line(std::format("medium {} ({}{}{}, {} bytes): {}, {} audio tracks, lacks: {}", path.string(), to_string(i.kind), i.inside == MediaKind::Unknown ? "" : ", inside: ", i.inside == MediaKind::Unknown ? "" : to_string(i.inside), i.media_bytes, i.edition.empty() ? i.label : i.edition, i.audio_tracks, describe_missing(i.missing)));
    for (const auto& n : i.notes) context.line("note: " + n);
    return m;
}
void need_game(const MediaInfo& i) {
    if (i.code != Error::None) throw Failure(i.code, i.error);
    if (i.kind == MediaKind::MusicFolder || i.inside == MediaKind::MusicFolder) throw Failure(Error::NotHooligans, "There is only music here. Import the game first, then add the music to it.");
}
// Archives were only listed so far.
Medium ready(Medium seen, const fs::path& scratch, const Context& context) {
    Medium m = seen.info.kind == MediaKind::Archive ? open_medium(seen.info.path, context, scratch) : std::move(seen);
    look_at_program(m, context);
    return m;
}
SourceRecord record_of(const MediaInfo& i) {
    std::error_code ec;
    return {std::string(to_string(i.kind)), fs::absolute(i.path, ec).string(), i.edition, i.media_bytes};
}

// ---- supplements ---------------------------------------------------------------------------------------------
void need_supplement(const MediaInfo& i) {
    if (i.code != Error::None && !(i.code == Error::MissingCompanion && i.audio_tracks > 0)) throw Failure(i.code, i.error);
    const bool music = i.code != Error::None || i.kind == MediaKind::MusicFolder || i.inside == MediaKind::MusicFolder;
    if (!music && i.edition.empty() && !(i.kind == MediaKind::Archive && i.inside != MediaKind::GameFolder)) throw Failure(Error::Incompatible, "This edition is not known, so its files cannot be combined with another one.");
}

// Lower-case paths. The texts of the program are for every edition.
std::set<std::string> need_of(std::string_view edition, const std::vector<FileEntry>& files) {
    std::set<std::string> out;
    if (!has_texts(files)) out.emplace(kTextsFile);
    for (const auto& m : lacking(edition, files))
        for (const auto& f : m.files) out.insert(ascii_lower(f));
    return out;
}

// Only files that are known to belong to an original may be mixed into another edition.
void drop_foreign(std::vector<FileEntry>& files, std::vector<std::string>& notes) {
    std::erase_if(files, [&](const FileEntry& f) {
        bool good = resource_of(f.path) == Resource::Texts || compare_with_known(f.path, f.size, f.digest) == Match::Same;
        if (!good && resource_of(f.path) == Resource::Music)
            good = std::ranges::any_of(catalogue().files, [&](const KnownFile& k) { return k.path == f.path && (k.size > f.size ? k.size - f.size : f.size - k.size) <= kMusicTolerance; });
        if (!good) notes.push_back(std::format("Not used: {} (not the file of a known original)", f.path));
        return !good;
    });
}

// The files another original adds to `files`, written and checked below `to`.
std::vector<FileEntry> gather(const Medium& medium, std::string_view edition, const std::vector<FileEntry>& files, const fs::path& to, std::vector<std::string>& notes, const Context& context) {
    const auto need = need_of(edition, files);
    auto items = items_of(medium);
    std::erase_if(items, [&](const Item& i) { return !need.contains(ascii_lower(i.path)) || is_stand_in(i.path, i.size); });
    if (items.empty()) throw Failure(Error::Incompatible, std::format("\"{}\" has none of the missing files.", medium.info.path.filename().string()));
    auto added = write_items(medium, items, to, notes, context);
    drop_foreign(added, notes);
    if (added.empty()) throw Failure(Error::Incompatible, std::format("The files in \"{}\" do not fit this edition.", medium.info.path.filename().string()));
    return added;
}

// ---- results -------------------------------------------------------------------------------------------------
std::string summary(std::string_view what, const Installation& i, const std::vector<std::string>& notes) {
    std::string out = std::format("{} \"{}\".", what, i.game_dir.string());
    if (i.missing.empty()) out += " All parts of the game are there.";
    else out += std::format(" The game is NOT complete. Missing or incomplete: {}.", describe_missing(i.missing));
    if (!i.version.supported) out += " The game cannot be started without them.";
    if (std::ranges::any_of(i.missing, [](const MissingResource& m) { return m.resource == Resource::GameData && m.placeholder; }))
        out += " The game data was changed; in RIP versions all sound effects and voices are removed. An original disc has them.";
    if (!i.version.original_texts) out += " Names of teams, a few labels and the credits are those of hooligans-native; a USA disc can add the original ones.";
    for (const auto& n : notes) out += "\n" + n;
    return out;
}

Result already_imported(const Paths& paths, const fs::path& dir) {
    auto existing = describe(paths, dir);
    const bool intact = detail::validate(dir, false, {}, nullptr).ok;
    std::string text = std::format("This game is already imported in \"{}\"{}", dir.string(), intact ? "." : ", but files are missing or damaged. Repair it instead.");
    if (intact && !existing.missing.empty()) text += std::format(" It lacks {}, which this medium does not have either.", describe_missing(existing.missing));
    return {Error::AlreadyImported, std::move(text), std::move(existing)};
}

bool adds_nothing(const MediaInfo& medium, const Installation& have) {
    std::set<std::string> lacks;
    for (const auto& m : medium.missing) for (const auto& f : m.files) lacks.insert(ascii_lower(f));
    for (const auto& m : have.missing) for (const auto& f : m.files) if (!lacks.contains(ascii_lower(f))) return false;
    return true;
}

// ---- replacing an import ---------------------------------------------------------------------------------------
// Takes over what the old directory has beyond the new import: saves, mods, settings, and parts added from elsewhere.
void carry_over(const fs::path& old, const std::optional<Manifest>& manifest, const fs::path& content, std::vector<FileEntry>& files, const Context& context) {
    std::vector<fs::path> found;
    for (const auto& e : fs::recursive_directory_iterator(old))
        if (e.is_symlink() || e.is_regular_file()) found.push_back(e.path().lexically_relative(old));
    for (const auto& rel : found) {
        context.check();
        const std::string path = rel.string();
        if (path == kManifestName) continue;
        if (is_program_file(path)) { context.line(std::format("not carried over, not needed: {}", path)); continue; }
        const auto fresh = entry_of(files, path);
        fs::path to = content / rel;
        if (is_custom_level(path)) {
            // Keep the player's spelling and content, not the incoming file or its digest.
            if (fresh != files.end()) {
                fs::remove(content / fresh->path);
                files.erase(fresh);
            }
        } else if (is_settings(path)) {
            if (fresh != files.end()) { to = content / fresh->path; fs::remove(to); }
        } else {
            if (fresh != files.end()) continue;
            if (manifest) {
                const auto was = entry_of(manifest->files, path);
                if (was != manifest->files.end()) {
                    const auto hash = hash_file(old / rel, context.cancel);
                    context.check();
                    if (!hash || hash->digest != was->digest) { context.line(std::format("not carried over, damaged: {}", path)); continue; }
                    files.push_back({path, hash->size, hash->digest});
                }
            }
        }
        fs::create_directories(to.parent_path());
        if (fs::is_symlink(old / rel)) fs::copy_symlink(old / rel, to);
        else if (::link((old / rel).c_str(), to.c_str()) != 0) fs::copy_file(old / rel, to);
        context.line(std::format("kept {}", path));
    }
}

void put_in_place(const fs::path& content, const fs::path& target, bool replace, const Staging& staging) {
    std::error_code ec;
    if (replace) {
        // The old directory ends up in the staging directory and is deleted with it.
        if (::renameat2(AT_FDCWD, content.c_str(), AT_FDCWD, target.c_str(), RENAME_EXCHANGE) == 0) return;
        const fs::path old = staging.scratch("old");
        if (::rename(target.c_str(), old.c_str()) == 0) {
            if (::rename(content.c_str(), target.c_str()) == 0) return;
            const int error = errno;
            ::rename(old.c_str(), target.c_str());
            errno = error;
        }
    } else if (::renameat2(AT_FDCWD, content.c_str(), AT_FDCWD, target.c_str(), RENAME_NOREPLACE) == 0
               || ((errno == EINVAL || errno == ENOSYS) && !fs::exists(target, ec) && ::rename(content.c_str(), target.c_str()) == 0)) return;
    throw Failure(Error::Io, std::format("\"{}\" cannot be created: {}.", target.string(), std::strerror(errno)));
}

GameVersion version_of(const fs::path& content, const MediaInfo& medium) {
    GameVersion v = identify(content);
    v.id = medium.edition.empty() ? "unknown" : medium.edition;
    v.label = medium.label;
    v.program = medium.program;
    v.exe_sha256 = medium.exe_sha256;
    v.source = to_string(medium.kind);
    return v;
}

// target: the import to replace; empty for a new one.
Result import_into(const Paths& paths, Medium seen, std::vector<Medium> supplements, const fs::path& root, const fs::path& target_or_none, const Context& context, std::optional<Manifest> selected = {}) {
    const Staging staging(root);
    std::vector<std::string> notes;
    const Medium medium = ready(std::move(seen), staging.scratch("medium"), context);
    need_game(medium.info);
    // An archive's edition may only be known after unpacking.
    if (selected) {
        const auto& expected = selected->version;
        const bool same = medium.info.edition.empty()
            ? expected.id == "unknown" && !expected.exe_sha256.empty() && expected.exe_sha256 == medium.info.exe_sha256
            : expected.id == medium.info.edition;
        if (!same) throw Failure(Error::Incompatible, "The medium does not match the edition of the selected installation.");
    }
    auto files = write_items(medium, items_of(medium), staging.content(), notes, context);
    if (entry_of(files, kMainArchive) == files.end()) throw Failure(Error::InvalidData, "The medium does not have the game's data.");
    std::vector<SourceRecord> sources{record_of(medium.info)};
    for (size_t n = 0; n < supplements.size(); ++n) {
        const Medium extra = ready(std::move(supplements[n]), staging.scratch(std::format("supplement{}", n)), context);
        need_supplement(extra.info);
        if (need_of(medium.info.edition, files).empty()) break;
        const fs::path at = staging.scratch(std::format("added{}", n));
        for (auto& f : gather(extra, medium.info.edition, files, at, notes, context)) {
            auto it = entry_of(files, f.path);
            if (it == files.end()) it = files.insert(files.end(), f);
            const fs::path to = staging.content() / it->path;
            fs::create_directories(to.parent_path());
            fs::rename(at / f.path, to);
            it->size = f.size;
            it->digest = f.digest;
        }
        sources.push_back(record_of(extra.info));
    }

    context.report(Stage::Commit, 0);
    const GameVersion version = version_of(staging.content(), medium.info);
    std::string id = version.id == "unknown" && !version.exe_sha256.empty() ? "unknown-" + version.exe_sha256.substr(0, 12) : version.id;
    std::error_code ec;
    fs::path target = target_or_none;
    if (!target.empty()) {
        if (!selected) selected = load_manifest(target);
        carry_over(target, selected, staging.content(), files, context);
        id = target.filename().string();
    } else {
        const std::string first = id;
        for (int n = 2; fs::exists(fs::symlink_status(root / id, ec)); ++n) {
            if (const auto existing = load_manifest(root / id); existing && same_files(existing->files, files)) return already_imported(paths, root / id);
            id = std::format("{}-{}", first, n); // other data, or a directory that is not ours: leave it alone
        }
        target = root / id;
    }
    std::ranges::sort(files, {}, &FileEntry::path);
    if (!write_file_atomic(staging.content() / kManifestName, to_json({id, iso_time(), HGN_VERSION, version, sources, files}))) throw Failure(Error::Io, "The import record could not be written.");
    for (const auto& e : fs::recursive_directory_iterator(staging.content()))
        if (e.is_directory() && !e.is_symlink()) sync_directory(e.path());
    sync_directory(staging.content());
    context.check();
    put_in_place(staging.content(), target, !target_or_none.empty(), staging);
    sync_directory(root);
    context.line(std::format("finished: {} files in {}", files.size(), target.string()));
    auto installation = describe(paths, target);
    std::string text = summary("The game was imported into", installation, notes);
    return {Error::None, std::move(text), std::move(installation)};
}

Result import_impl(const Paths& paths, const ImportRequest& request, const Context& context) {
    Medium medium = look_at(request.media, context);
    need_game(medium.info);
    uint64_t required = medium.info.required_bytes;
    std::vector<Medium> supplements;
    for (const auto& s : request.supplements) {
        supplements.push_back(look_at(s, context));
        need_supplement(supplements.back().info);
        // Its files replace or complete what is there; a packed disc also needs room to be unpacked.
        required += supplements.back().info.required_bytes;
    }

    std::error_code ec;
    const bool custom = !request.destination_root.empty();
    fs::path root = fs::absolute(custom ? request.destination_root : paths.installs(), ec);
    if (!root.has_filename()) root = root.parent_path();
    check_space(root, required, context);
    if (!request.replace_target.empty()) {
        const auto& target = request.replace_target;
        if (!request.replace || fs::canonical(root, ec) != target.parent_path() || fs::canonical(target, ec) != target)
            throw Failure(Error::InvalidData, "The selected installation is no longer at this destination.");
        auto record = load_manifest(target);
        if (!record) throw Failure(Error::InvalidData, "The selected installation has no readable import record. Repair it first.");
        remove_stale_staging(paths);
        return import_into(paths, std::move(medium), std::move(supplements), target.parent_path(), target, context, std::move(record));
    }
    fs::path existing = root;
    while (!fs::exists(existing, ec) && existing.has_relative_path()) existing = existing.parent_path();
    existing = fs::weakly_canonical(existing, ec);
    fs::create_directories(root, ec);
    if (ec || !fs::is_directory(root, ec)) throw Failure(Error::Io, std::format("\"{}\" cannot be created: {}.", root.string(), ec ? ec.message() : "it is not a directory"));
    root = fs::canonical(root);
    remove_stale_staging(paths);

    fs::path target;
    if (!medium.info.edition.empty())
        for (const auto& i : list_installations(paths)) {
            if (i.game_dir.parent_path() != root || !i.managed || i.version.id != medium.info.edition) continue;
            if (request.replace) { target = i.game_dir; break; }
            if (request.supplements.empty() && adds_nothing(medium.info, i)) return already_imported(paths, i.game_dir);
        }
    if (custom && root != fs::weakly_canonical(paths.installs(), ec)) {
        // Before staging starts, so that an interrupted import there is found again.
        if (!valid_utf8(root.native())) throw Failure(Error::Io, "The destination name is not valid UTF-8.");
        Registry registry = load_registry(paths);
        if (!std::ranges::contains(registry.import_roots, root.string())) {
            registry.import_roots.push_back(root.string());
            if (!save_registry(paths, registry)) throw Failure(Error::Io, std::format("\"{}\" is not writable.", paths.data.string()));
        }
    }
    try {
        return import_into(paths, std::move(medium), std::move(supplements), root, target, context);
    } catch (...) {
        // Directories we created ourselves; rmdir() refuses those that are in use.
        for (fs::path p = root; p != existing && p.has_relative_path() && ::rmdir(p.c_str()) == 0;) p = p.parent_path();
        throw;
    }
}

// ---- changes to an installation --------------------------------------------------------------------------------
void replace_file(const fs::path& game_dir, const fs::path& staged, const std::string& rel) {
    std::error_code ec;
    fs::path target = game_dir / rel;
    if (const auto found = resolve_nocase(game_dir, rel, true)) target = *found; // keep the spelling on disk
    fs::create_directories(target.parent_path(), ec);
    const fs::path parent = fs::canonical(target.parent_path(), ec);
    const auto inside = ec ? fs::path("..") : parent.lexically_relative(fs::canonical(game_dir, ec));
    if (inside.empty() || *inside.begin() == "..") throw Failure(Error::Io, std::format("\"{}\" leads outside the installation.", rel));
    if (::rename(staged.c_str(), target.c_str()) != 0) throw Failure(Error::Io, std::format("\"{}\" could not be replaced: {}.", rel, std::strerror(errno)));
    sync_directory(parent);
}

Installation need_managed(const Paths& paths, const Installation& installation) {
    Installation current = describe(paths, installation.game_dir);
    if (!current.managed) throw Failure(Error::InvalidData, "This installation was not imported by this program and is never changed. Import the game from it or from your disc to get a copy that can be changed.");
    return current;
}

Result supplement_impl(const Paths& paths, const Installation& installation, const fs::path& path, const Context& context) {
    const Installation current = need_managed(paths, installation);
    const fs::path& dir = current.game_dir;
    auto manifest = load_manifest(dir);
    if (!manifest) throw Failure(Error::InvalidData, "The import record of this installation is unreadable. Repair the installation first.");
    remove_stale_staging(paths);
    const std::string edition = manifest->version.id;
    if (need_of(edition, manifest->files).empty()) return {Error::None, "Nothing is missing.", current};

    Medium seen = look_at(path, context);
    need_supplement(seen.info);
    check_space(dir.parent_path(), seen.info.required_bytes, context);
    const Staging staging(dir.parent_path());
    std::vector<std::string> notes;
    const Medium medium = ready(std::move(seen), staging.scratch("medium"), context);
    need_supplement(medium.info);
    const auto added = gather(medium, edition, manifest->files, staging.content(), notes, context);

    context.report(Stage::Commit, 0);
    for (const auto& f : added) {
        auto it = entry_of(manifest->files, f.path);
        if (it == manifest->files.end()) manifest->files.push_back(f);
        else { it->size = f.size; it->digest = f.digest; }
    }
    std::ranges::sort(manifest->files, {}, &FileEntry::path);
    manifest->sources.push_back(record_of(medium.info));
    context.check();
    // The record comes first: if this is interrupted now, validation reports what is not there yet and repair completes it.
    if (!write_file_atomic(dir / kManifestName, to_json(*manifest))) throw Failure(Error::Io, "The import record could not be written.");
    for (const auto& f : added) replace_file(dir, staging.content() / f.path, f.path);
    context.line(std::format("added {} files", added.size()));
    auto result = describe(paths, dir);
    std::string text = summary(std::format("{} {} added to", added.size(), added.size() == 1 ? "file was" : "files were"), result, notes);
    return {Error::None, std::move(text), std::move(result)};
}

// For an installation from before the texts had a file of their own. Its program files stay.
bool add_texts(const fs::path& dir, Manifest& manifest, const Context& context) {
    if (entry_of(manifest.files, kTextsFile) != manifest.files.end()) return false;
    const auto path = resolve_nocase(dir, kExeName);
    if (!path) return false;
    const Source source = open_file(*path);
    if (source->size() > kMaxProgram) return false;
    const auto exe = read_all(*source, kMaxProgram);
    if (!is_readable(sha256_text({reinterpret_cast<const char*>(exe.data()), exe.size()}))) return false;
    const auto words = image::words_of_program(image::kHooligans, exe);
    if (!words) return false;
    const std::string text = image::to_file(*words);
    manifest.files.push_back({std::string(kTextsFile), text.size(), sha256_text(text)});
    std::ranges::sort(manifest.files, {}, &FileEntry::path);
    if (!write_file_atomic(dir / kTextsFile, text) || !write_file_atomic(dir / kManifestName, to_json(manifest))) throw Failure(Error::Io, std::format("\"{}\" is not writable.", dir.string()));
    context.line(std::format("wrote {}", kTextsFile));
    return true;
}

Result repair_impl(const Paths& paths, const Installation& installation, const fs::path& path, const Context& context) {
    const Installation current = need_managed(paths, installation);
    const fs::path& dir = current.game_dir;
    remove_stale_staging(paths);
    auto manifest = load_manifest(dir);
    if (!manifest) {
        context.line("no usable import record: importing again over this directory");
        Medium medium = look_at(path, context);
        need_game(medium.info);
        check_space(dir.parent_path(), medium.info.required_bytes, context);
        return import_into(paths, std::move(medium), {}, dir.parent_path(), dir, context);
    }
    const std::string added = add_texts(dir, *manifest, context) ? std::format(" The texts of the old program are now in {}.", kTextsFile) : "";
    const Validation found = detail::validate(dir, true, context.progress, context.cancel);
    context.check();
    std::map<std::string, FileEntry> bad;
    for (const auto& i : found.issues) {
        context.line(std::format("bad: {} ({})", i.file, i.detail));
        if (const auto it = entry_of(manifest->files, i.file); it != manifest->files.end()) bad.emplace(ascii_lower(i.file), *it);
    }
    if (bad.empty()) return {Error::None, "All files are intact." + added, describe(paths, dir)};

    Medium seen = look_at(path, context);
    if (seen.info.code != Error::None && seen.info.audio_tracks == 0) throw Failure(seen.info.code, seen.info.error);
    uint64_t need = kHeadroom;
    for (const auto& [name, f] : bad) need += f.size;
    if (seen.info.kind == MediaKind::Archive) need = seen.info.required_bytes;
    check_space(dir.parent_path(), need, context);
    const Staging staging(dir.parent_path());
    std::vector<std::string> notes;
    const Medium medium = ready(std::move(seen), staging.scratch("medium"), context);
    std::vector<Item> items;
    for (auto& i : items_of(medium))
        if (bad.contains(ascii_lower(i.path))) items.push_back(std::move(i));
    auto fresh = write_items(medium, items, staging.content(), notes, context);
    std::erase_if(fresh, [&](const FileEntry& f) { return bad.at(ascii_lower(f.path)).digest != f.digest; });

    context.report(Stage::Commit, 0);
    for (const auto& f : fresh) {
        context.check(); // each file is replaced atomically, so stopping here is safe
        replace_file(dir, staging.content() / f.path, bad.at(ascii_lower(f.path)).path);
        context.line(std::format("restored {}", f.path));
        bad.erase(ascii_lower(f.path));
    }
    if (!bad.empty()) {
        std::string names;
        size_t shown = 0;
        for (const auto& [name, f] : bad) if (++shown <= 5) names += (names.empty() ? "" : ", ") + f.path;
        if (bad.size() > 5) names += std::format(" and {} more", bad.size() - 5);
        return {Error::InvalidData, std::format("{} file(s) restored, but this medium does not have the original of: {}. Use the medium the game was imported from.", fresh.size(), names), describe(paths, dir)};
    }
    return {Error::None, std::format("{} file(s) restored.{}", fresh.size(), added), describe(paths, dir)};
}

template <class F> Result guarded(const Paths& paths, std::string_view what, const ProgressFn& progress, const std::atomic<bool>& cancel, F&& body) {
    Result r;
    try {
        ImportLog log(paths, what);
        try {
            r = body(Context{&cancel, progress, [&](std::string_view s) { log.line(s); }});
        } catch (const Failure& f) {
            r = {f.code, f.message, {}};
        } catch (const std::exception& e) {
            r = {Error::Io, e.what(), {}};
        }
        log.line(std::format("{} {}: {}", what, r ? "succeeded" : "failed", r.message));
    } catch (const std::exception& e) {
        r = {Error::Io, e.what(), {}};
    }
    if (r && progress) progress({Stage::Done, 1, {}});
    return r;
}
} // namespace
} // namespace detail

Result import_media(const Paths& paths, const ImportRequest& request, const ProgressFn& progress, const std::atomic<bool>& cancel) {
    return detail::guarded(paths, "import", progress, cancel, [&](const auto& context) { return detail::import_impl(paths, request, context); });
}

Result supplement(const Paths& paths, const Installation& installation, const std::filesystem::path& media, const ProgressFn& progress, const std::atomic<bool>& cancel) {
    return detail::guarded(paths, "supplement", progress, cancel, [&](const auto& context) { return detail::supplement_impl(paths, installation, media, context); });
}

Result repair(const Paths& paths, const Installation& installation, const std::filesystem::path& media, const ProgressFn& progress, const std::atomic<bool>& cancel) {
    return detail::guarded(paths, "repair", progress, cancel, [&](const auto& context) { return detail::repair_impl(paths, installation, media, context); });
}

bool remove_stale_staging(const Paths& paths) {
    try {
        bool any = detail::remove_stale_below(paths.installs());
        const auto registry = detail::load_registry(paths);
        for (const auto& root : registry.import_roots) any = detail::remove_stale_below(root) || any;
        // Changing an import that was moved and registered again stages next to it.
        for (const std::filesystem::path dir : registry.directories)
            if (detail::load_manifest(dir)) any = detail::remove_stale_below(dir.parent_path()) || any;
        return any;
    } catch (const std::exception& e) {
        log::error(log::Cat::Installer, "cleaning up interrupted imports: {}", e.what());
        return false;
    }
}
} // namespace hgn::installer
