// Recognises what the user chose, by content rather than by name, and lists what of the game it can deliver.
#include "installer/internal.h"
#include <algorithm>
#include <cstring>
#include <fstream>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include "core/log.h"

namespace hgn::installer {
namespace detail {
namespace {
constexpr uint64_t kMaxHeader = 16u << 20, kMaxCue = 1u << 20;
constexpr size_t kVolumeProbe = 40 * 2448; // enough of an image for its volume descriptor in every sector format

std::string base_name(std::string_view path) { return std::string(path.substr(path.rfind('/') + 1)); }
std::string folder_of(std::string_view path) { const size_t s = path.rfind('/'); return s == path.npos ? std::string() : std::string(path.substr(0, s + 1)); }
std::string extension_of(std::string_view path) { const std::string n = ascii_lower(base_name(path)); const size_t d = n.rfind('.'); return d == n.npos ? std::string() : n.substr(d + 1); }

class Memory final : public ByteSource {
public:
    explicit Memory(std::vector<uint8_t> d) : data_(std::move(d)) {}
    uint64_t size() const override { return data_.size(); }
    void read(uint64_t at, void* to, size_t count) const override {
        if (at > data_.size() || count > data_.size() - at) throw Failure(Error::InvalidData, "A file in the archive is incomplete.");
        if (count) std::memcpy(to, data_.data() + at, count);
    }
private:
    std::vector<uint8_t> data_;
};

// The files of an archive that has not been unpacked; good enough to recognise an edition.
class MemberTree final : public Tree {
public:
    MemberTree(fs::path archive, const std::vector<Member>& members, Context context) : archive_(std::move(archive)), context_(std::move(context)) {
        for (const auto& m : members) add({m.path, m.size, 0});
    }
    Source open(const TreeFile& f) const override { return std::make_shared<Memory>(read_member(archive_, f.path, kMaxHeader, context_)); }
private:
    fs::path archive_;
    Context context_;
};

const TreeFile* shallowest(const Tree& tree, std::string_view name) {
    const TreeFile* best = nullptr;
    const auto depth = [](const TreeFile& f) { return std::ranges::count(f.path, '/'); };
    for (const auto& f : tree.files)
        if (ascii_lower(base_name(f.path)) == name && (!best || depth(f) < depth(*best))) best = &f;
    return best;
}

std::string sha256_of(const ByteSource& s, const Context& context) {
    Hasher h;
    copy(s, [&](std::span<const uint8_t> d) { h.add(d); }, context);
    return h.hex();
}

void name_edition(MediaInfo& info, const Edition& e) {
    info.edition = e.id;
    info.label = e.label;
    info.region = e.region;
    info.language = "English";
    info.program = e.program;
    info.exe_sha256 = e.exe;
}

void add_notes(MediaInfo& info) {
    if (info.code != Error::None || info.kind == MediaKind::MusicFolder || info.inside == MediaKind::MusicFolder) return;
    if (info.edition.empty()) info.notes.push_back("This edition is not known. It can be imported, but nobody has tried it.");
    else if (!info.original_texts)
        info.notes.push_back(std::format("{} The game can be played without it; names of teams, a few labels and the credits are then those of hooligans-native. A USA disc has the original ones.",
            info.program == Program::CopyProtected ? "The program on this disc is copy-protected (SafeDisc), so its texts cannot be read." : info.program == Program::Cracked ? "The program of this version was modified by somebody else and is not used." : "The program is not there."));
}

uint64_t size_of_edition(std::string_view edition) {
    std::map<std::string_view, uint64_t> sizes;
    for (const auto& f : catalogue().files) {
        auto& s = sizes[f.path];
        if (edition.empty() || f.editions & (edition == "usa" ? kUsa : kEu)) s = std::max(s, f.size);
    }
    uint64_t sum = 0;
    for (const auto& [path, size] : sizes) sum += size;
    return sum;
}

std::string track_path(int number) { return std::format("music/track{:02}.wav", number); }

// ---- tree -> game --------------------------------------------------------------------------------------------
// Finds the setup or the game in the tree, identifies the edition and fills in the rest of info.
void recognise(Medium& m, const Context& context) {
    MediaInfo& info = m.info;
    if (m.tree) {
        if (const TreeFile* header = shallowest(*m.tree, "data1.hdr")) {
            m.root = folder_of(header->path);
            const auto raw = read_all(*m.tree->open(*header), kMaxHeader);
            m.cabinet = std::make_shared<Cabinet>(raw, [tree = m.tree, root = m.root](int n) -> Source {
                const TreeFile* f = tree->find(std::format("{}data{}.cab", root, n));
                return f ? tree->open(*f) : nullptr;
            });
            if (info.kind == MediaKind::Unknown) info.kind = std::ranges::any_of(m.cabinet->files(), [&](const CabinetFile& f) { return !f.outside.empty() && m.tree->find(m.root + f.outside); }) ? MediaKind::DiscFolder : MediaKind::Setup;
            Hasher h;
            h.add(raw);
            if (const Edition* e = edition_by(&Edition::setup_header, h.hex())) name_edition(info, *e);
            else info.label = "Hooligans: Storm Over Europe (unknown edition)";
            // Another InstallShield disc would get here as well.
            if (std::ranges::none_of(m.cabinet->files(), [](const CabinetFile& f) { return ascii_lower(f.path) == kMainArchive; })) throw Failure(Error::NotHooligans, "This is the setup of another program, not of Hooligans: Storm Over Europe.");
        } else if (const TreeFile* archive = shallowest(*m.tree, kMainArchive)) {
            m.root = folder_of(archive->path);
            if (info.kind == MediaKind::Unknown) info.kind = MediaKind::GameFolder;
            info.label = "Hooligans: Storm Over Europe (unknown edition)";
            const auto digest_of = [&](std::string_view name) {
                const TreeFile* f = m.tree->find(m.root + std::string(name));
                return f && f->size <= kMaxHeader ? sha256_of(*m.tree->open(*f), context) : std::string();
            };
            const std::string exe = digest_of(kExeName);
            const auto native = m.tree->native(*archive);
            const auto manifest = native && exe.empty() ? load_manifest(native->parent_path()) : std::nullopt; // an earlier import
            const Edition* e = !exe.empty() ? edition_by(&Edition::exe, exe) : manifest ? edition_by(&Edition::id, manifest->version.id) : edition_by_logo(digest_of);
            if (e) name_edition(info, *e);
            info.exe_sha256 = manifest ? manifest->version.exe_sha256 : exe;
            if (info.exe_sha256.empty()) info.program = Program::Unknown;
        } else {
            const bool program = shallowest(*m.tree, ascii_lower(kExeName));
            m.tree.reset();
            if (m.audio.empty()) throw Failure(Error::NotHooligans, program ? "There is only a program file here, not the game. Choose the original disc, an image of it, or the installed game." : "Hooligans: Storm Over Europe was not found here.");
        }
    }
    if (!m.tree) {
        if (m.audio.empty() && info.code == Error::None) throw Failure(Error::NotHooligans, "Hooligans: Storm Over Europe was not found here.");
        if (info.code == Error::None) info.kind = MediaKind::MusicFolder;
        info.label = "Music only";
    }

    Presence have;
    info.required_bytes = kHeadroom;
    for (const auto& i : items_of(m)) { have.emplace(ascii_lower(i.path), i.size); info.required_bytes += i.size; }
    info.audio_tracks = int(std::ranges::count_if(have, [](const auto& f) { return f.first.starts_with("music/"); }));
    info.original_texts = have.contains(std::string(kTextsFile));
    info.missing = missing_resources(info.edition, have);
}

// ---- images --------------------------------------------------------------------------------------------------
std::shared_ptr<Tree> mount(Source raw, MediaInfo& info, uint32_t declared) {
    const auto layout = detect_sectors(*raw);
    if (!layout) throw Failure(Error::UnknownMedia, "The image has no CD file system. It is damaged, or not the image of a data CD.");
    if (declared != 0 && declared != layout->stride) info.notes.push_back(std::format("The CUE sheet promises sectors of {} bytes, but the image has {}; the image was believed.", declared, layout->stride));
    return open_iso(user_data(std::move(raw), *layout));
}

std::optional<fs::path> companion(const fs::path& dir, const std::string& name) {
    std::error_code ec;
    if (const auto p = resolve_nocase(dir, name); p && fs::is_regular_file(*p, ec)) return p;
    // Sheets often keep the absolute path of the computer they were made on.
    if (const auto p = resolve_nocase(dir, base_name(name)); p && fs::is_regular_file(*p, ec)) return p;
    return std::nullopt;
}

std::string join_names(const std::vector<std::string>& names) {
    std::string out;
    for (const auto& n : names) out += (out.empty() ? "\"" : ", \"") + n + "\"";
    return out;
}

void open_cue(Medium& m, const fs::path& path) {
    const auto text = read_all(*open_file(path), kMaxCue);
    const CueSheet cue = parse_cue({reinterpret_cast<const char*>(text.data()), text.size()});
    m.info.kind = MediaKind::CueSheet;
    if (cue.sessions > 1) m.info.notes.push_back(std::format("The disc has {} sessions; the first data track is used.", cue.sessions));
    std::vector<Source> files;
    for (const auto& f : cue.files) {
        const auto found = companion(path.parent_path(), f.name);
        files.push_back(found ? open_file(*found) : nullptr);
        if (found) m.info.media_bytes += files.back()->size();
        else m.info.missing_companions.push_back(f.name);
    }
    bool data = false;
    for (size_t i = 0; i < cue.tracks.size(); ++i) {
        const CueTrack& t = cue.tracks[i];
        const Source& file = files[t.file];
        if (t.mode != "audio") {
            if (data) continue;
            data = true;
            if (!file) continue;
            const Extent e = track_extent(cue, i, file->size());
            m.tree = mount(slice(file, e.at, e.count), m.info, sector_size(t.mode));
        } else if (file) try {
            const std::string& type = cue.files[t.file].type;
            const auto wav = wav_pcm(file);
            if (!wav && type != "binary" && type != "motorola") throw Failure(Error::InvalidData, std::format("Track {} has the format \"{}\", which is not supported.", t.number, type));
            const Source& pcm = wav ? *wav : file;
            const Extent e = track_extent(cue, i, pcm->size());
            m.audio.push_back({t.number, slice(pcm, e.at, e.count), !wav && type == "motorola"});
        } catch (const Failure& f) { m.info.notes.push_back(f.message); }
    }
    if (!data) m.info.notes.push_back("The CUE sheet describes a disc without a data track.");
    else if (!m.tree) {
        m.info.code = Error::MissingCompanion;
        m.info.error = std::format("The CUE sheet needs files that are missing: {}. Put them next to it and try again.", join_names(m.info.missing_companions));
    } else if (!m.info.missing_companions.empty()) m.info.notes.push_back(std::format("Files named by the CUE sheet are missing: {}. Their tracks will be missing in the game.", join_names(m.info.missing_companions)));
}

// The sheet beside an image that describes it. A track file alone says nothing about the others.
std::optional<fs::path> cue_beside(const fs::path& image) {
    std::error_code ec;
    size_t entries = 0;
    const std::string wanted = ascii_lower(image.filename().string());
    for (fs::directory_iterator it(image.parent_path().empty() ? "." : image.parent_path(), ec), end; !ec && it != end && entries < kMaxEntries; it.increment(ec), ++entries) {
        std::error_code ignored;
        if (extension_of(it->path().string()) != "cue" || !it->is_regular_file(ignored)) continue;
        try {
            const auto text = read_all(*open_file(it->path()), kMaxCue);
            for (const auto& f : parse_cue({reinterpret_cast<const char*>(text.data()), text.size()}).files)
                if (ascii_lower(base_name(f.name)) == wanted) return it->path();
        } catch (const Failure&) {} // another disc's broken sheet does not matter here
    }
    return std::nullopt;
}

void open_plain_image(Medium& m, const fs::path& path) {
    const Source raw = open_file(path);
    m.info.kind = MediaKind::IsoImage;
    m.info.media_bytes = raw->size();
    m.tree = mount(raw, m.info, 0);
    m.audio = loose_tracks(path.parent_path().empty() ? "." : path.parent_path(), path.stem().string(), m.info.notes);
}

// ---- archives ------------------------------------------------------------------------------------------------
struct Choice { MediaKind kind = MediaKind::Unknown; std::string main; std::vector<Member> take; };

Choice choose(const std::vector<Member>& all) {
    Choice out;
    const auto find = [&](auto&& ok) { // the shallowest, then the largest
        const Member* best = nullptr;
        for (const auto& m : all) {
            if (!ok(m)) continue;
            const auto rank = [](const Member& x) { return std::pair(-std::ranges::count(x.path, '/'), x.size); };
            if (!best || rank(m) > rank(*best)) best = &m;
        }
        return best;
    };
    const auto named = [&](std::string_view name) { return find([&](const Member& m) { return ascii_lower(base_name(m.path)) == name; }); };
    const auto with = [&](std::initializer_list<std::string_view> ext) { return find([&](const Member& m) { return std::ranges::contains(ext, extension_of(m.path)); }); };
    const auto take = [&](const std::string& folder, std::initializer_list<std::string_view> ext) {
        for (const auto& m : all)
            if (m.path.starts_with(folder) && std::ranges::contains(ext, extension_of(m.path))) out.take.push_back(m);
    };
    const Member* found = with({"cue"});
    if (found) out.kind = MediaKind::CueSheet;
    else if ((found = with({"iso", "bin", "img", "mdf"}))) out.kind = MediaKind::IsoImage;
    if (found) {
        out.main = found->path;
        take(folder_of(found->path), {"cue", "iso", "bin", "img", "mdf", "wav", "raw", "cdr"});
        return out;
    }
    if (!(found = named("data1.hdr"))) found = named(kMainArchive);
    if (found) {
        out.main = folder_of(found->path);
        // The game's own kinds of files, and the program for its texts. Nothing else a third party added gets unpacked.
        for (const auto& m : all) {
            const std::string ext = extension_of(m.path), name = ascii_lower(base_name(m.path));
            if (m.path.starts_with(out.main) && (name == ascii_lower(kExeName) || std::ranges::contains(std::initializer_list<std::string_view>{"cab", "hdr", "x13", "m13", "bmp", "ini", "txt", "htm", "html", "gif", "jpg", "wav"}, ext))) out.take.push_back(m);
        }
        return out;
    }
    if (named("hooligans.exe")) throw Failure(Error::NotHooligans, "This archive only holds a program file, not the game.");
    if (with({"zip", "7z", "rar"})) throw Failure(Error::UnknownMedia, "This archive holds another archive. Unpack it first and choose the inner one.");
    throw Failure(Error::NotHooligans, "Hooligans: Storm Over Europe was not found in this archive.");
}

// What can be told about a packed disc image without unpacking it.
void preview_image(Medium& m, const fs::path& path, const Choice& c, const Context& context) {
    MediaInfo& info = m.info;
    std::string image = c.main;
    std::vector<int> tracks;
    const std::string folder = folder_of(c.main);
    if (c.kind == MediaKind::CueSheet) {
        const auto text = read_member(path, c.main, kMaxCue, context);
        const CueSheet cue = parse_cue({reinterpret_cast<const char*>(text.data()), text.size()});
        const auto member = [&](const std::string& name) {
            for (const std::string& n : {folder + name, folder + base_name(name)})
                if (const auto it = std::ranges::find(c.take, ascii_lower(n), [](const Member& x) { return ascii_lower(x.path); }); it != c.take.end()) return it->path;
            return std::string();
        };
        for (const auto& f : cue.files) if (member(f.name).empty()) info.missing_companions.push_back(f.name);
        image.clear();
        for (const auto& t : cue.tracks) {
            const std::string file = member(cue.files[t.file].name);
            if (t.mode == "audio" && !file.empty()) tracks.push_back(t.number);
            if (t.mode != "audio" && image.empty()) image = file;
        }
        if (image.empty()) throw Failure(Error::MissingCompanion, std::format("The disc image in this archive is incomplete; missing: {}.", join_names(info.missing_companions)));
    } else
        for (const auto& t : c.take) if (const auto n = parse_track_name(base_name(t.path)); n && n->number > 1) tracks.push_back(n->number);

    const Memory head(read_member(path, image, kVolumeProbe, context));
    const auto layout = detect_sectors(head);
    if (!layout) throw Failure(Error::UnknownMedia, "The image in this archive has no CD file system.");
    const std::string date = volume_date(*user_data(std::make_shared<Memory>(head), *layout));
    if (const Edition* e = edition_by(&Edition::volume_date, date)) name_edition(info, *e);
    else info.label = "Unknown disc; it is identified after unpacking";
    info.audio_tracks = int(tracks.size());
    info.original_texts = info.program == Program::Readable;
    // A known disc has all its files; only the audio tracks can have been left out.
    if (!info.edition.empty()) {
        Presence have;
        for (const auto& f : catalogue().files) if (f.resource != Resource::Music) have.emplace(ascii_lower(f.path), f.size);
        for (const int t : tracks) have.emplace(track_path(t), 0);
        info.missing = missing_resources(info.edition, have);
    }
    info.required_bytes = kHeadroom + size_of_edition(info.edition);
}

void open_archive(Medium& m, const fs::path& path, const Context& context, const fs::path& scratch) {
    const Choice c = choose(list_archive(path, context));
    uint64_t unpacked = 0;
    for (const auto& t : c.take) unpacked += t.size;
    const MediaInfo chosen = m.info;
    if (!scratch.empty()) {
        context.line(std::format("unpacking {} of the archive's files, {} bytes", c.take.size(), unpacked));
        const fs::path to = scratch / "media";
        unpack_members(path, c.take, to, context);
        m = open_medium(to / c.main, context); // notes included
        if (m.info.kind == MediaKind::Archive) throw Failure(Error::UnknownMedia, "This archive holds another archive. Unpack it first and choose the inner one.");
        m.temporary = true;
    } else if (c.kind != MediaKind::Unknown) {
        preview_image(m, path, c, context);
        m.info.kind = c.kind;
    } else {
        m.tree = std::make_shared<MemberTree>(path, c.take, context);
        recognise(m, context);
    }
    m.info.inside = m.info.kind;
    m.info.kind = MediaKind::Archive;
    m.info.path = chosen.path;
    std::error_code ec;
    m.info.media_bytes = fs::file_size(path, ec);
    m.info.required_bytes += unpacked;
}

// ---- folders and drives --------------------------------------------------------------------------------------
fs::path drive_below(const fs::path& mounted) {
    struct stat st{};
    return ::stat(mounted.c_str(), &st) == 0 && major(st.st_dev) == 11 ? fs::path(std::format("/dev/sr{}", minor(st.st_dev))) : fs::path();
}

void open_folder(Medium& m, const fs::path& dir) {
    m.tree = open_directory(dir);
    if (shallowest(*m.tree, "data1.hdr") || shallowest(*m.tree, kMainArchive)) {
        if (const fs::path drive = drive_below(dir); !drive.empty()) m.audio = device_tracks(drive);
        else if (!shallowest(*m.tree, "track02.wav")) m.audio = loose_tracks(dir, "", m.info.notes);
        for (const auto& f : m.tree->files) m.info.media_bytes += f.size;
        return;
    }
    std::vector<fs::path> cues, images;
    for (const auto& f : m.tree->files) {
        if (f.path.contains('/')) continue;
        const std::string ext = extension_of(f.path);
        if (ext == "cue") cues.push_back(dir / f.path);
        else if (ext == "iso" || (ext == "bin" && !parse_track_name(f.path)) || ext == "img" || ext == "mdf") images.push_back(dir / f.path);
    }
    if (cues.size() + (cues.empty() ? images.size() : 0) > 1) throw Failure(Error::UnknownMedia, "There are several disc images in this folder. Choose one of them.");
    m.tree.reset();
    if (!cues.empty()) open_cue(m, cues.front());
    else if (!images.empty()) open_plain_image(m, images.front());
    else m.audio = loose_tracks(dir, "", m.info.notes);
}
} // namespace

Medium open_medium(const fs::path& path, const Context& context, const fs::path& scratch) {
    Medium m;
    m.info.path = path;
    std::error_code ec;
    const auto status = fs::status(path, ec);
    if (!fs::exists(status)) throw Failure(Error::NotFound, std::format("\"{}\" was not found.", path.string()));
    if (fs::is_block_file(status)) {
        m.info.kind = MediaKind::CdDevice;
        if (!disc_present(path)) throw Failure(Error::NotFound, "There is no disc in the drive.");
        const Source raw = open_file(path);
        m.info.media_bytes = raw->size();
        m.tree = mount(raw, m.info, 0);
        m.audio = device_tracks(path);
    } else if (fs::is_directory(status)) open_folder(m, path);
    else if (fs::is_regular_file(status)) {
        const std::string name = ascii_lower(path.filename().string()), ext = extension_of(name);
        const fs::path dir = path.parent_path().empty() ? "." : path.parent_path();
        if (ext == "cue") open_cue(m, path);
        else if (name == "data1.cab" || name == "data1.hdr" || name == "setup.exe" || name == ascii_lower(kExeName) || name == kMainArchive) open_folder(m, dir);
        else if (looks_like_archive(path)) {
            open_archive(m, path, context, scratch);
            add_notes(m.info);
            return m;
        } else if (const auto cue = cue_beside(path)) open_cue(m, *cue);
        else open_plain_image(m, path);
    } else throw Failure(Error::UnknownMedia, std::format("\"{}\" is neither a file, a folder nor a drive.", path.string()));
    recognise(m, context);
    add_notes(m.info);
    return m;
}

void look_at_program(Medium& m, const Context& context) {
    if (!m.info.edition.empty() || !m.info.exe_sha256.empty() || !m.cabinet) return; // that of a game folder is known already
    const auto exe = std::ranges::find(m.cabinet->files(), ascii_lower(kExeName), [](const CabinetFile& f) { return ascii_lower(f.path); });
    if (exe == m.cabinet->files().end() || !exe->outside.empty()) return;
    Hasher hasher;
    m.cabinet->extract(*exe, [&](std::span<const uint8_t> d) { hasher.add(d); }, context);
    const std::string digest = hasher.hex();
    if (const Edition* e = edition_by(&Edition::exe, digest)) name_edition(m.info, *e);
    m.info.exe_sha256 = digest;
}

std::vector<Item> items_of(const Medium& m) {
    std::vector<Item> out;
    std::map<std::string, size_t> seen;
    const auto add = [&](Item i) {
        // Programs are refused here, once for every kind of medium.
        if (ascii_lower(i.path) == ascii_lower(kExeName) && m.info.program == Program::Readable) { i.path = kTextsFile; i.from_program = true; }
        i.path = canonical_spelling(i.path);
        i.resource = resource_of(i.path);
        if (i.resource == Resource::Program) return;
        if (seen.emplace(ascii_lower(i.path), out.size()).second) out.push_back(std::move(i));
    };
    if (m.cabinet) {
        for (const auto& f : m.cabinet->files()) {
            Item i{f.path, {}, f.size, f.md5};
            if (f.outside.empty()) i.packed = &f;
            else if (!(i.loose = m.tree->find(m.root + f.outside))) continue; // reported as missing
            else i.size = i.loose->size;
            add(std::move(i));
        }
    } else if (m.tree) {
        for (const auto& f : m.tree->files) {
            if (!f.path.starts_with(m.root)) continue;
            std::string rel = f.path.substr(m.root.size());
            std::string lower = ascii_lower(rel);
            if (lower.starts_with("media/")) { rel.erase(0, 6); lower.erase(0, 6); } // films that were copied with their folder
            const std::string folder = folder_of(lower), ext = extension_of(lower);
            const bool known = std::ranges::any_of(catalogue().files, [&](const KnownFile& k) { return ascii_lower(k.path) == lower; });
            // Custom levels and logos are welcome; programs and anything else that is not part of the game stay out.
            const bool kind = ((folder == "level/" || folder == "mplevel/") && ext == "x13") || (folder == "logos/" && ext == "bmp") || (folder.empty() && (ext == "m13" || lower == ascii_lower(kSettingsFile)))
                || (folder.starts_with("manual/") && std::ranges::contains(std::initializer_list<std::string_view>{"htm", "html", "gif", "jpg"}, ext));
            if (known || kind) add({rel, {}, f.size, {}, nullptr, &f});
        }
    }
    for (const auto& t : m.audio)
        if (t.number >= 2) add({track_path(t.number), {}, t.pcm->size() + 44, {}, nullptr, nullptr, &t});
    return out;
}

void write_item(const Medium& m, const Item& item, const fs::path& to, const Context& context, const BytesFn& on_bytes) {
    if (item.resource == Resource::Texts) {
        const auto damaged = [&] { return Failure(Error::InvalidData, std::format("The {} on this medium is damaged.", item.from_program ? "program" : "file")); };
        if (item.size > kMaxProgram) throw damaged();
        std::vector<uint8_t> file;
        const Sink sink = [&](std::span<const uint8_t> d) { file.insert(file.end(), d.begin(), d.end()); };
        if (item.packed) m.cabinet->extract(*item.packed, sink, context);
        else copy(*m.tree->open(*item.loose), sink, context);
        const std::string_view text(reinterpret_cast<const char*>(file.data()), file.size());
        if (item.from_program && !is_readable(sha256_text(text))) throw damaged();
        const auto words = item.from_program ? image::words_of_program(image::kHooligans, file) : image::words_of_file(image::kHooligans, text);
        if (!words) throw damaged();
        const std::string out = image::to_file(*words);
        write_new_file(to, [&](const Sink& s) { s({reinterpret_cast<const uint8_t*>(out.data()), out.size()}); });
        return on_bytes(item.size);
    }
    if (item.loose && m.temporary && item.md5.empty())
        if (const auto native = m.tree->native(*item.loose)) {
            std::error_code ec;
            fs::create_directories(to.parent_path(), ec);
            if (!fs::exists(to, ec) && ::rename(native->c_str(), to.c_str()) == 0) return on_bytes(item.size);
        }
    write_new_file(to, [&](const Sink& file) {
        const Sink sink = [&](std::span<const uint8_t> d) { file(d); on_bytes(d.size()); };
        if (item.packed) return m.cabinet->extract(*item.packed, sink, context);
        if (item.loose) {
            Hasher md5(Digest::Md5);
            copy(*m.tree->open(*item.loose), [&](std::span<const uint8_t> d) { if (!item.md5.empty()) md5.add(d); sink(d); }, context);
            if (!item.md5.empty() && md5.hex() != item.md5) throw Failure(Error::InvalidData, std::format("\"{}\" is damaged on the medium.", item.path));
            return;
        }
        const uint32_t n = uint32_t(item.track->pcm->size());
        std::vector<uint8_t> h;
        const auto text = [&](std::string_view s) { h.insert(h.end(), s.begin(), s.end()); };
        const auto word = [&](uint32_t v, int bytes) { for (int i = 0; i < bytes; ++i) h.push_back(uint8_t(v >> (8 * i))); };
        text("RIFF"); word(n + 36, 4); text("WAVEfmt "); word(16, 4); word(1, 2); word(2, 2); word(44100, 4); word(176400, 4); word(4, 2); word(16, 2); text("data"); word(n, 4);
        sink(h);
        std::vector<uint8_t> swapped;
        copy(*item.track->pcm, [&](std::span<const uint8_t> d) {
            if (!item.track->big_endian) return sink(d);
            swapped.assign(d.begin(), d.end());
            for (size_t i = 0; i + 1 < swapped.size(); i += 2) std::swap(swapped[i], swapped[i + 1]);
            sink(swapped);
        }, context);
    });
}
} // namespace detail

MediaInfo inspect(const std::filesystem::path& media) {
    try {
        return detail::open_medium(media, {}).info;
    } catch (const detail::Failure& f) {
        MediaInfo info;
        info.path = media;
        info.code = f.code;
        info.error = f.message;
        return info;
    } catch (const std::exception& e) {
        MediaInfo info;
        info.path = media;
        info.code = Error::Io;
        info.error = e.what();
        return info;
    }
}

std::vector<MediaInfo> detect_media() {
    namespace fs = std::filesystem;
    std::vector<MediaInfo> out;
    try {
        const auto try_medium = [&](const fs::path& p) {
            MediaInfo i = inspect(p);
            const bool good = i.code == Error::None && i.kind != MediaKind::MusicFolder;
            if (good) out.push_back(std::move(i));
            return good;
        };
        std::vector<std::string> done;
        std::error_code ec;
        for (fs::directory_iterator it("/sys/class/block", ec), end; !ec && it != end; it.increment(ec)) {
            const std::string name = it->path().filename().string();
            if (name.starts_with("sr") && detail::disc_present("/dev/" + name) && try_medium("/dev/" + name)) done.push_back("/dev/" + name);
        }
        // Mounted images, and drives that only the desktop may open.
        std::ifstream mounts("/proc/self/mounts");
        for (std::string line; std::getline(mounts, line);) {
            const size_t a = line.find(' '), b = line.find(' ', a + 1), c = line.find(' ', b + 1);
            if (c == line.npos) continue;
            const std::string device = line.substr(0, a), type = line.substr(b + 1, c - b - 1);
            if ((type != "iso9660" && type != "udf") || std::ranges::contains(done, device)) continue;
            std::string at;
            for (size_t i = a + 1; i < b; ++i) {
                if (line[i] == '\\' && i + 3 < b) { at += char((line[i + 1] - '0') * 64 + (line[i + 2] - '0') * 8 + (line[i + 3] - '0')); i += 3; }
                else at += line[i];
            }
            try_medium(at);
        }
    } catch (const std::exception& e) {
        log::error(log::Cat::Installer, "looking for discs: {}", e.what());
    }
    return out;
}
} // namespace hgn::installer
