#pragma once
// Shared by the installer sources and its tests; not for other modules.
#include <atomic>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "image/player_texts.h"
#include "installer/installer.h"

namespace hgn::installer::detail {
namespace fs = std::filesystem;

inline constexpr std::string_view kExeName = "Hooligans.exe";
using image::kTextsFile;
inline constexpr std::string_view kMainArchive = "hooligans.x13", kSecondArchive = "resource.x13"; // the game starts with these two
inline constexpr std::string_view kSettingsFile = "XIIIHooligans.ini"; // the player's to change, so never compared
inline constexpr std::string_view kManifestName = "manifest.json";
inline constexpr std::string_view kStagingInfix = ".staging-";
inline constexpr uint64_t kHeadroom = 32u << 20;
// Media are untrusted. A CD holds less than 1 GB, so these bounds never meet a genuine one.
inline constexpr uint64_t kMaxFile = 2ull << 30, kMaxTotal = 4ull << 30;
inline constexpr size_t kMaxEntries = 20'000;
inline constexpr uint64_t kMaxProgram = 16u << 20;

// Leaves an operation; the public functions turn it into a Result.
struct Failure : std::exception {
    Error code;
    std::string message;
    Failure(Error c, std::string m) : code(c), message(std::move(m)) {}
    const char* what() const noexcept override { return message.c_str(); }
};

struct Context {
    const std::atomic<bool>* cancel = nullptr;
    ProgressFn progress;
    std::function<void(std::string_view)> log;
    void check() const { if (cancel && *cancel) throw Failure(Error::Cancelled, "Cancelled."); }
    void line(std::string_view s) const { if (log) log(s); }
    void report(Stage stage, double fraction, std::string file = {}) const { if (progress) progress({stage, fraction, std::move(file)}); }
};

// ---- names -------------------------------------------------------------------------------------------------
std::string ascii_lower(std::string_view);
bool valid_utf8(std::string_view);
// True for absolute paths and any ".." component, with either slash.
bool has_traversal(std::string_view);
// A plain relative path with '/' separators that is safe to create below a directory of ours.
bool is_safe_relative(std::string_view);
std::string latin1_to_utf8(std::string_view);

// ---- hashing and files -------------------------------------------------------------------------------------
enum class Digest { Sha256, Md5 }; // MD5 only to compare with the checksums in InstallShield headers
class Hasher {
public:
    explicit Hasher(Digest = Digest::Sha256);
    ~Hasher();
    Hasher(const Hasher&) = delete;
    Hasher& operator=(const Hasher&) = delete;
    void add(std::span<const uint8_t>);
    std::string hex();
private:
    void* context_;
};
struct FileHash { std::string digest; uint64_t size = 0; };
using BytesFn = std::function<void(uint64_t)>;
using Sink = std::function<void(std::span<const uint8_t>)>;
std::string sha256_text(std::string_view);
// nullopt with errno set on I/O errors, with errno == ECANCELED when cancelled. sync also flushes the file to disk.
std::optional<FileHash> hash_file(const fs::path&, const std::atomic<bool>* cancel = nullptr, const BytesFn& on_bytes = {}, bool sync = false);
// Creates `to` (never follows or replaces anything there) and its parent directories; body gets a sink for the content.
void write_new_file(const fs::path& to, const std::function<void(const Sink&)>& body);
std::string iso_time();
// Free bytes for unprivileged users at path or its nearest existing parent.
uint64_t free_bytes(const fs::path&);
// Test seam for "disk full"; empty = statvfs.
extern std::function<uint64_t(const fs::path&)> free_bytes_override;

// ---- known originals ---------------------------------------------------------------------------------------
struct FileEntry { std::string path; uint64_t size = 0; std::string digest; };
struct Edition {
    std::string_view id, label, region;
    Program program;
    std::string_view exe;          // SHA-256
    std::string_view setup_header; // SHA-256 of data1.hdr; empty when there is no disc
    std::string_view volume_date;  // creation time in the ISO 9660 volume descriptor
};
inline constexpr unsigned kUsa = 1, kEu = 2, kBoth = 3;
struct KnownFile { std::string_view path; Resource resource; unsigned editions; uint64_t size; std::string_view digest; };
struct Catalogue { std::span<const Edition> editions; std::span<const KnownFile> files; };
const Catalogue& catalogue();
extern const Catalogue* catalogue_override; // test seam: synthetic media cannot have the real hashes
const Edition* edition_by(std::string_view Edition::* key, std::string_view value); // nullptr when unknown
// By a logo that differs between the discs. digest_of gives the SHA-256 of a file below the game folder, or nothing.
const Edition* edition_by_logo(const std::function<std::string(std::string_view)>& digest_of);
bool is_readable(std::string_view exe_sha256);
bool is_program_file(std::string_view path); // of the original, by its name
bool is_custom_level(std::string_view path);

using Presence = std::map<std::string, uint64_t>; // lower-case path below the game folder -> size
// What a complete game of this edition has and `have` lacks. An unknown edition is measured by what all editions share.
std::vector<MissingResource> missing_resources(std::string_view edition, const Presence& have);
Presence presence_of(const fs::path& game_dir, std::string_view edition);
bool is_stand_in(std::string_view path, uint64_t size); // a film far too small to be one
bool is_required(Resource);
Resource resource_of(std::string_view path);
std::string canonical_spelling(std::string_view path); // as the setup writes it, when the file is known
enum class Match { Unknown /* no such file */, Same, Different };
Match compare_with_known(std::string_view path, uint64_t size, std::string_view sha256);
// Adds files whose content is of no known original, such as archives with parts blanked out. Only for known editions.
void add_altered(std::vector<MissingResource>&, std::string_view edition, const std::vector<FileEntry>&);
std::string describe_missing(const std::vector<MissingResource>&); // "music (9 files), films (24 incomplete files)"

// ---- reading media -----------------------------------------------------------------------------------------
class ByteSource {
public:
    virtual ~ByteSource() = default;
    virtual uint64_t size() const = 0;
    virtual void read(uint64_t at, void* to, size_t count) const = 0; // all of it, or a Failure
};
using Source = std::shared_ptr<const ByteSource>;
Source open_file(const fs::path&); // regular file or block device
Source slice(Source, uint64_t at, uint64_t count);
void copy(const ByteSource&, const Sink&, const Context&);
std::vector<uint8_t> read_all(const ByteSource&, uint64_t limit);

struct SectorLayout { uint32_t stride = 2048, header = 0; bool operator==(const SectorLayout&) const = default; };
// Finds the ISO 9660 volume descriptor under every known sector format, whatever the file is called.
std::optional<SectorLayout> detect_sectors(const ByteSource&);
Source user_data(Source raw, SectorLayout); // the 2048 data bytes of each sector
std::string volume_date(const ByteSource& data); // empty when it is no ISO 9660 volume

struct TreeFile { std::string path; uint64_t size = 0, at = 0; };
class Tree {
public:
    virtual ~Tree() = default;
    virtual Source open(const TreeFile&) const = 0;
    virtual std::optional<fs::path> native(const TreeFile&) const { return std::nullopt; }
    const TreeFile* find(std::string_view path) const; // ignores ASCII case
    std::vector<TreeFile> files; // every path is_safe_relative
protected:
    void add(TreeFile); // ignores a second spelling of the same name
private:
    std::map<std::string, size_t> index_;
};
std::shared_ptr<Tree> open_iso(Source data);
std::shared_ptr<Tree> open_directory(const fs::path&);

struct AudioTrack { int number = 0; Source pcm; /* 44.1 kHz, 16 bit, stereo */ bool big_endian = false; };
struct CueTrack { int number = 0; std::string mode; size_t file = 0; std::optional<uint32_t> index0; uint32_t index1 = 0; };
struct CueSheet { struct File { std::string name, type; }; std::vector<File> files; std::vector<CueTrack> tracks; int sessions = 1; };
CueSheet parse_cue(std::string_view text);
struct Extent { uint64_t at = 0, count = 0; };
// Where the track lies in its file. The pregap (index 00) belongs to no track; a CD player skips it as well.
Extent track_extent(const CueSheet&, size_t track, uint64_t file_size);
uint32_t sector_size(std::string_view mode); // 0 when unknown
std::optional<Source> wav_pcm(Source file); // the samples, when it has the CD format
// "Name (Track 02).bin", "track02.wav": the prefix and the number.
struct TrackName { std::string prefix; int number = 0; };
std::optional<TrackName> parse_track_name(std::string_view file_name);
std::vector<AudioTrack> loose_tracks(const fs::path& dir, std::string_view preferred_prefix, std::vector<std::string>& notes);
bool is_silent(const ByteSource&, uint64_t at, uint64_t count);
std::vector<AudioTrack> device_tracks(const fs::path& device);
bool disc_present(const fs::path& device);

// ---- InstallShield cabinets, versions 6 and later ----------------------------------------------------------
struct CabinetFile {
    std::string path;     // below the game folder
    std::string outside;  // where it lies loose on the disc; empty when it is packed
    std::string md5;      // empty when the header has none
    uint64_t size = 0, packed = 0, at = 0;
    uint16_t flags = 0, volume = 0;
    uint32_t index = 0;
};
class Cabinet {
public:
    using Volumes = std::function<Source(int)>; // dataN.cab; nullptr when missing
    Cabinet(std::span<const uint8_t> header, Volumes);
    const std::vector<CabinetFile>& files() const { return files_; }
    void extract(const CabinetFile&, const Sink&, const Context&) const; // checks size and MD5
private:
    std::vector<CabinetFile> files_;
    Volumes volumes_;
};

// ---- archives ----------------------------------------------------------------------------------------------
struct Member { std::string path; uint64_t size = 0; };
bool looks_like_archive(const fs::path&);
std::vector<Member> list_archive(const fs::path&, const Context&); // files only, checked names, without macOS debris
std::vector<uint8_t> read_member(const fs::path&, const std::string& member, size_t limit, const Context&); // its beginning
void unpack_members(const fs::path&, const std::vector<Member>&, const fs::path& to, const Context&);

// ---- media -------------------------------------------------------------------------------------------------
struct Medium {
    MediaInfo info;
    std::shared_ptr<Tree> tree;
    std::string root;              // "" or "FOLDER/": where the setup or the game lies in the tree
    std::shared_ptr<Cabinet> cabinet;
    std::vector<AudioTrack> audio;
    bool temporary = false;        // the tree lies in our scratch directory, so files can be moved instead of copied
};
// Throws Failure. Without a scratch directory archives are only listed, which is enough for info.
Medium open_medium(const fs::path&, const Context&, const fs::path& scratch = {});
void look_at_program(Medium&, const Context&); // for an edition that is not known: names it by its program
struct Item {
    std::string path;
    Resource resource = Resource::GameData;
    uint64_t size = 0;
    std::string md5;
    // Exactly one is set; they point into the medium.
    const CabinetFile* packed = nullptr;
    const TreeFile* loose = nullptr;
    const AudioTrack* track = nullptr;
    bool from_program = false; // the source is the program, and its texts are what is written
};
// Everything of the game that the medium can deliver. Of the program only its texts.
std::vector<Item> items_of(const Medium&);
void write_item(const Medium&, const Item&, const fs::path& to, const Context&, const BytesFn& on_bytes);

// ---- manifest and registry --------------------------------------------------------------------------------
bool has_texts(const std::vector<FileEntry>&); // the file, or a readable program
bool has_texts(const fs::path& game_dir);
std::vector<MissingResource> lacking(std::string_view edition, const std::vector<FileEntry>&); // for a file list, altered files included
struct SourceRecord { std::string kind, path, edition; uint64_t bytes = 0; };
struct Manifest {
    std::string id, imported_at, tool_version;
    GameVersion version;
    std::vector<SourceRecord> sources; // the first one is the medium of the import, the others are supplements
    std::vector<FileEntry> files;
};
std::string to_json(const Manifest&);
std::optional<Manifest> load_manifest(const fs::path& game_dir);

struct Registry { std::vector<std::string> import_roots, directories; }; // absolute paths
Registry load_registry(const Paths&);
bool save_registry(const Paths&, const Registry&);

// ---- installations -----------------------------------------------------------------------------------------
Installation describe(const Paths&, const fs::path& game_dir);
Validation validate(const fs::path& game_dir, bool full_hash, const ProgressFn&, const std::atomic<bool>* cancel);
Installation find_installation(const Paths&, const fs::path& game_dir);
} // namespace hgn::installer::detail
