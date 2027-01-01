#pragma once
// Import of original media and management of installations. No UI and no Qt: the launcher and the command line both use this.
#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>
#include "core/paths.h"

namespace hgn::installer {
// What is known about the program file of an original. None is copied or run; from a Readable one the importer takes the texts that a
// player sees and writes them to a file of their own (image/player_texts.h). Without them the game shows words of ours.
enum class Program { Unknown, Readable, CopyProtected /* SafeDisc */, Cracked };

struct GameVersion {
    std::string id;          // stable id: "usa", "eu", "modified"; "unknown" when the edition is not recognised
    std::string label;       // for people
    std::string source;      // MediaKind of the import as text, or "directory"
    std::string exe_sha256;  // of the program that came with it; the file itself is not there after an import
    bool supported = false;  // the main archives are there, so the game can start
    Program program = Program::Unknown;
    bool original_texts = false; // the texts of the original program are there, else the game shows words of ours
};

enum class Error {
    None, NotFound, UnknownMedia /* format not recognised */, NotHooligans, MissingCompanion /* files a CUE sheet names */,
    NoSpace, ExtractFailed, Cancelled, InvalidData, Incompatible /* supplement from an edition that does not fit */, AlreadyImported, Io
};

// ---- resources ---------------------------------------------------------------------------------------------
// Program: files that imports of version 0.1.0 still have. Nothing needs them. Texts: those of the USA program.
enum class Resource { Program, GameData, Levels, MultiplayerLevels, Logos, Films, Music, Settings, Manual, Texts };
struct MissingResource {
    Resource resource;
    std::vector<std::string> files; // relative to the game folder
    bool required = false;          // the game cannot start, or not play its campaign, without them
    bool placeholder = false;       // the files are there, but as stand-ins or with parts removed (RIP version)
};

// ---- media -------------------------------------------------------------------------------------------------
enum class MediaKind { Unknown, CdDevice, IsoImage, CueSheet, Archive, DiscFolder /* mounted or copied disc */, Setup /* loose InstallShield cabinets */, GameFolder /* installed or extracted game */, MusicFolder /* only audio tracks: a supplement */ };
struct MediaInfo {
    std::filesystem::path path;       // as chosen by the user
    MediaKind kind = MediaKind::Unknown;
    MediaKind inside = MediaKind::Unknown; // for an Archive: what it contains
    std::string edition;              // "usa", "eu", "modified"; empty when it is only known after unpacking
    std::string label, region, language; // for people; may be empty
    Program program = Program::Unknown;
    std::string exe_sha256;           // of its program, when that was looked at or is known from the edition
    bool original_texts = false;      // the texts of the original program can be taken from it
    int audio_tracks = 0;             // CD audio or ready WAV files found with the medium; a complete disc has 9
    std::vector<std::string> missing_companions; // names as written in the CUE sheet
    std::vector<MissingResource> missing;        // what an import from this medium alone will lack, as far as it can be seen now
    std::vector<std::string> notes;   // user-readable remarks, e.g. that the texts of the original program are not there
    uint64_t media_bytes = 0;
    uint64_t required_bytes = 0;      // free space an import needs, temporary files and headroom included
    std::string error;                // user-readable; empty when usable
    Error code = Error::None;         // category of `error`
};

// ---- installations -----------------------------------------------------------------------------------------
struct ValidationIssue { std::string file; enum class Kind { Missing, WrongSize, Damaged, Unreadable } kind; std::string detail; bool required = true; /* see MissingResource */ };
struct Validation {
    bool ok = false;                      // every imported file is intact; says nothing about parts that were never imported
    bool complete = false;                // ok and nothing of the original game is missing
    GameVersion version;
    std::vector<ValidationIssue> issues;
    std::vector<MissingResource> missing; // grouped view, including what the import already lacked
    // Remarks only, ok and complete do not depend on them. Players add logos and levels.
    std::vector<std::string> additional;  // files that belong neither to the edition nor to the import record, sorted
    struct Ignored { std::string path, reason; };
    std::vector<Ignored> ignored;         // what is there, but was not compared, sorted
    uint64_t checked_files = 0;
};

struct Installation {
    std::string id;                    // directory name below Paths::installs(), or a hash of an external path
    std::filesystem::path game_dir;    // contains hooligans.x13
    GameVersion version;
    bool managed = false;              // imported by us (has a manifest) rather than referenced in place
    std::string imported_at;           // ISO 8601
    std::filesystem::path media;       // what it was imported from; may be gone
    std::vector<MissingResource> missing; // by presence and size only; empty for a complete installation
};

enum class Stage { Inspect, CheckSpace, Unpack /* archive to disc image */, Extract, Music, Verify, Commit, Done };
struct Progress { Stage stage; double fraction = 0; std::string current_file; };
using ProgressFn = std::function<void(const Progress&)>;

// A successful import can be incomplete: look at installation->missing, `message` says it too.
struct Result { Error error = Error::None; std::string message; std::optional<Installation> installation; explicit operator bool() const { return error == Error::None; } };

struct ImportRequest {
    std::filesystem::path media;                    // device, file or folder; the kind is detected from the content
    std::filesystem::path destination_root;         // empty = Paths::installs(); the game goes into a folder below it
    std::vector<std::filesystem::path> supplements; // further originals of the user that provide what `media` lacks
    bool replace = false;                           // saves, settings, custom levels and unknown files stay
    std::filesystem::path replace_target = {};      // if specified, replace only this managed game_dir below destination_root, with the same edition
};

// Reads headers and small files only and never writes. An archive is listed, not unpacked, so `edition` can stay empty.
MediaInfo inspect(const std::filesystem::path& media);
// Optical drives and mounted discs that hold the game right now.
std::vector<MediaInfo> detect_media();
// Extracts into <destination_root>/hooligans.staging-<random>, verifies, writes manifest.json, then renames into place as
// <destination_root>/<edition>. Blocking: callers run it on a worker thread; `cancel` is honoured within about 0.1 s until
// the final rename. An existing equal import returns AlreadyImported with `installation` set, unless request.replace.
// The media are only read. No program file is taken over.
Result import_media(const Paths&, const ImportRequest&, const ProgressFn&, const std::atomic<bool>& cancel);
// Adds what installation.missing lists from another original. Files that are already there are never changed.
Result supplement(const Paths&, const Installation&, const std::filesystem::path& media, const ProgressFn&, const std::atomic<bool>& cancel);
// Restores only what validation reports as bad. Leaves unknown files (saves, mods) and XIIIHooligans.ini untouched. An installation that
// still has the USA program gets the file with its texts.
// Refuses installations that are only referenced in place (managed == false): those are read-only to us.
Result repair(const Paths&, const Installation&, const std::filesystem::path& media, const ProgressFn&, const std::atomic<bool>& cancel);

// Never writes. full_hash == false checks presence, size and readability only. Program files are not compared.
Validation validate(const std::filesystem::path& game_dir, bool full_hash);
GameVersion identify(const std::filesystem::path& game_dir);
// Imported ones (default and custom destinations) and registered directories that are reachable right now.
std::vector<Installation> list_installations(const Paths&);
std::vector<Installation> detect_external();          // Lutris, Bottles, Heroic and Wine prefixes; not registered yet
// Remembers an existing installation in place, without writing to it. Registering twice is not an error.
Result register_directory(const Paths&, const std::filesystem::path& game_dir);
// Deletes what interrupted imports left behind; true if there was anything. Safe at every start: a staging
// directory in use by a running import is locked and skipped.
bool remove_stale_staging(const Paths&);

// English names for messages and reports; the launcher translates the enums itself.
std::string_view to_string(Resource);
std::string_view to_string(MediaKind);
} // namespace hgn::installer
