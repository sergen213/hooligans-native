#include "game/saves.h"
#include "core/atomic_file.h"
#include "core/paths.h"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstring>
#include <ctime>
#include <format>
#include <fstream>
#include <map>
#include <string_view>
#include <strings.h>
#include <system_error>
#include <tuple>
#include <unistd.h>

namespace fs = std::filesystem;
namespace hgn::game {
namespace {
constexpr size_t kHeader = 12, kEntry = 64, kNameBytes = 56;
constexpr uint64_t kLargest = 256u << 20;

std::string utf8(std::string_view s) { // the game's text is one byte per character
    std::string out;
    for (const char ch : s) {
        const auto c = static_cast<unsigned char>(ch);
        if (c < 0x80) out += ch;
        else { out += char(0xc0 | c >> 6); out += char(0x80 | (c & 0x3f)); }
    }
    return out;
}

bool equal_nocase(std::string_view a, std::string_view b) { return a.size() == b.size() && strncasecmp(a.data(), b.data(), a.size()) == 0; }

std::optional<std::string> read_file(const fs::path& file, std::string& why) {
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) { why = "not a file"; return std::nullopt; }
    const auto size = fs::file_size(file, ec);
    if (ec || size > kLargest) { why = ec ? ec.message() : "too large"; return std::nullopt; }
    std::ifstream in(file, std::ios::binary);
    std::string data(size, '\0');
    if (!in || !in.read(data.data(), std::streamsize(size))) { why = "cannot be read"; return std::nullopt; }
    return data;
}

// Bounded reader. After an overrun every value is zero and ok is false.
struct Reader {
    std::string_view data;
    size_t at = 0;
    bool ok = true;
    std::string_view bytes(size_t n) {
        if (!ok || n > data.size() - at) { ok = false; return {}; }
        const auto r = data.substr(at, n);
        at += n;
        return r;
    }
    uint8_t u8() { const auto b = bytes(1); return b.empty() ? 0 : uint8_t(b[0]); }
    uint32_t le32() { const auto b = bytes(4); uint32_t v = 0; if (!b.empty()) std::memcpy(&v, b.data(), 4); return v; }
    uint16_t le16() { const auto b = bytes(2); uint16_t v = 0; if (!b.empty()) std::memcpy(&v, b.data(), 2); return v; }
    uint32_t be32() { return __builtin_bswap32(le32()); }
    std::string_view counted() { return bytes(be32()); }
    std::string_view line() {
        if (!ok) return {};
        const size_t end = data.find("\r\n", at);
        if (end == data.npos) { ok = false; return {}; }
        const auto r = data.substr(at, end - at);
        at = end + 2;
        return r;
    }
    // Every object starts with "XIII", four version bytes and its class name.
    bool object(std::string_view type, std::array<int, 4>* version = nullptr) {
        if (bytes(4) != "XIII") ok = false;
        const auto v = bytes(4);
        if (ok && version) for (size_t i = 0; i < 4; ++i) (*version)[i] = uint8_t(v[i]);
        if (counted() != type) ok = false;
        return ok;
    }
    // The part all engine objects share: flags, name and two numbers.
    void base() { be32(); counted(); be32(); be32(); }
};

struct Entry { std::string name; std::string_view data; };

std::optional<std::vector<Entry>> entries(std::string_view file, std::string& why) {
    Reader r{file};
    if (r.bytes(4) != "PACK") { why = "not a compound file"; return std::nullopt; }
    const uint32_t at = r.le32(), bytes = r.le32();
    if (!r.ok || at < kHeader || at > file.size() || bytes > file.size() - at) { why = "cut off"; return std::nullopt; }
    if (!bytes) { why = "unfinished: the directory was never written"; return std::nullopt; }
    if (bytes % kEntry) { why = "damaged directory"; return std::nullopt; }
    std::vector<Entry> out;
    std::vector<std::pair<uint32_t, uint32_t>> ranges;
    for (size_t i = 0; i < bytes; i += kEntry) {
        const auto record = file.substr(at + i, kEntry);
        Reader place{record.substr(kNameBytes)};
        const uint32_t offset = place.le32(), size = place.le32();
        const auto name = record.substr(0, kNameBytes);
        if (name[0] == 0 || name.find('\0') == name.npos || offset < kHeader || offset > at || size > at - offset) { why = "damaged directory"; return std::nullopt; }
        out.push_back({std::string(name.substr(0, name.find('\0'))), file.substr(offset, size)});
        ranges.emplace_back(offset, size);
    }
    std::ranges::sort(ranges);
    for (size_t i = 1; i < ranges.size(); ++i)
        if (ranges[i].first - ranges[i - 1].first < ranges[i - 1].second) { why = "damaged directory: entries overlap"; return std::nullopt; }
    return out;
}

const Entry* find(const std::vector<Entry>& list, std::string_view name) {
    const auto it = std::ranges::find_if(list, [&](const Entry& e) { return equal_nocase(e.name, name); });
    return it == list.end() ? nullptr : &*it;
}

bool number(std::string_view s, int& out) { const auto r = std::from_chars(s.data(), s.data() + s.size(), out); return r.ec == std::errc{} && r.ptr == s.data() + s.size(); }

void slot_from_name(SaveInfo& info) {
    const std::string name = info.file.filename().string();
    if (name.size() < 14 || !equal_nocase(std::string_view(name).substr(0, 4), "save") || !equal_nocase(std::string_view(name).substr(10, 4), ".x13")) return;
    int a, b;
    if (number(std::string_view(name).substr(4, 3), a) && number(std::string_view(name).substr(7, 3), b) && a >= 0 && b >= 0) { info.profile = a; info.number = b; }
}

// The game reads each line into a block of 260 bytes and stops at the first of these characters.
bool is_line_of_the_game(std::string_view s) { return s.size() < 260 && s.find_first_of(std::string_view("\r\n\0", 3)) == s.npos; }

bool parse_heading(std::string_view data, SaveInfo& info) {
    constexpr int kMissions = 11;
    Reader r{data};
    const auto level = r.line();
    info.mission = int(r.be32());
    const auto title = r.line(), camera = r.line();
    if (!is_line_of_the_game(level) || !is_line_of_the_game(title) || !is_line_of_the_game(camera)) { info.problem = "damaged heading: a text is too long"; return false; }
    info.level = utf8(level);
    info.title = utf8(title);
    const size_t space = camera.find(' ');
    // Year, month, day, day of the week, hour, minute, second, milliseconds.
    SaveTime& t = info.saved;
    t.year = r.le16(); t.month = r.u8(); t.day = r.u8(); r.u8(); t.hour = r.u8(); t.minute = r.u8(); t.second = r.u8(); r.le16();
    if (!r.ok || r.at != data.size()) { info.problem = "damaged heading"; return false; }
    if (space == camera.npos || !number(camera.substr(0, space), info.camera_x) || !number(camera.substr(space + 1), info.camera_y)) { info.problem = "damaged map position"; return false; }
    if (info.mission < 0 || info.mission >= kMissions) { info.problem = "there is no such mission"; return false; }
    if (t.month < 1 || t.month > 12 || t.day < 1 || t.day > 31 || t.hour > 23 || t.minute > 59 || t.second > 60) { info.problem = "damaged date"; return false; }
    return true;
}

void parse_save(std::string_view data, SaveInfo& info) {
    const auto list = entries(data, info.problem);
    if (!list) return;
    // The original never records its "BotList" entry (docs/save-compatibility.md), so that one is not required.
    for (const std::string_view needed : {"save", "logix", "MasterMind"})
        if (const Entry* e = find(*list, needed); !e || e->data.empty()) { info.problem = std::format("the part \"{}\" is missing", needed); return; }
    if (!parse_heading(find(*list, "save")->data, info)) return;
    if (Reader logic{find(*list, "logix")->data}; !logic.object("CLogic", &info.version)) { info.problem = "damaged mission state"; return; }
    if (Reader minds{find(*list, "MasterMind")->data}; !minds.object("HBMasterMind")) { info.problem = "damaged opponent state"; return; }
    info.complete = true;
}

std::optional<fs::path> below(const fs::path& root, std::string_view name) { return root.empty() ? std::nullopt : resolve_nocase(root, name); }

std::vector<fs::path> save_files(const fs::path& root) {
    std::vector<fs::path> out;
    const auto dir = below(root, "save");
    if (!dir) return out;
    std::error_code ec, type;
    for (fs::directory_iterator it(*dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->is_regular_file(type) && it->path().filename().native()[0] != '.' && equal_nocase(it->path().extension().native(), ".x13")) out.push_back(it->path());
    std::ranges::sort(out);
    return out;
}

bool inside(const fs::path& path, const fs::path& folder) {
    std::error_code ec;
    const fs::path p = fs::weakly_canonical(path, ec), f = fs::weakly_canonical(folder, ec);
    return std::mismatch(f.begin(), f.end(), p.begin(), p.end()).first == f.end();
}

bool copy_file(const fs::path& from, const fs::path& to, std::string& why) {
    const auto data = read_file(from, why);
    if (!data) { why = std::format("{}: {}", from.filename().string(), why); return false; }
    if (!write_file_atomic(to, *data)) { why = std::format("cannot write {}", to.string()); return false; }
    return true;
}

// Hidden and gone with the object unless kept.
struct Staging {
    fs::path dir;
    ~Staging() { std::error_code ec; if (!dir.empty()) fs::remove_all(dir, ec); }
};
} // namespace

SaveInfo read_save(const fs::path& file) {
    SaveInfo info;
    info.file = file;
    slot_from_name(info);
    const auto data = read_file(file, info.problem);
    if (!data) return info;
    info.size = data->size();
    parse_save(*data, info);
    return info;
}

bool save_complete(const fs::path& file, std::string& why) {
    SaveInfo info = read_save(file);
    why = std::move(info.problem);
    return info.complete;
}

std::optional<Profiles> read_profiles(const fs::path& file, std::string& why) {
    const auto data = read_file(file, why);
    if (!data) return std::nullopt;
    Reader r{*data};
    Profiles out;
    why = "damaged";
    if (!r.object("XIIIList")) return std::nullopt;
    r.base();
    const uint32_t count = r.be32();
    if (!r.ok || count > 1000) return std::nullopt;
    for (uint32_t i = 0; i < count; ++i) {
        if (!r.object("HGProfileData")) return std::nullopt;
        r.base();
        Profile p;
        p.name = utf8(r.counted());
        p.club = utf8(r.counted());
        r.bytes(6 * 4);                 // shirt, badge, two unknown numbers, menu colours
        p.unlocked_mission = int(r.be32());
        r.bytes(5 * 4 + 2 + 4);         // volumes, scroll and mouse speed, options, network speed
        const uint32_t servers = r.be32();
        if (servers > 10000) return std::nullopt;
        r.bytes(size_t(servers) * 4);   // IPv4 addresses the player added
        if (!r.ok) return std::nullopt;
        out.players.push_back(std::move(p));
    }
    out.current = int(r.be32());
    if (!r.ok || r.at != data->size()) return std::nullopt;
    why.clear();
    return out;
}

bool check_commit(const std::string& name, const fs::path& file, std::string& why) {
    if (equal_nocase(name, "Profiles")) return read_profiles(file, why).has_value();
    const std::string_view n = name;
    if (n.size() < 9 || !equal_nocase(n.substr(0, 5), "save\\") || !equal_nocase(n.substr(n.size() - 4), ".x13")) return true;
    return save_complete(file, why);
}

fs::path ensure_save_folder(const fs::path& root, std::error_code& ec) {
    auto folder = resolve_nocase(root, "save", true);
    fs::create_directories(*folder, ec);
    return std::move(*folder);
}

std::vector<SaveInfo> list_saves(const fs::path& root) {
    std::vector<SaveInfo> out;
    for (const auto& file : save_files(root)) out.push_back(read_save(file));
    const auto when = [](const SaveInfo& s) { return std::tuple(s.saved.year, s.saved.month, s.saved.day, s.saved.hour, s.saved.minute, s.saved.second); };
    std::ranges::stable_sort(out, [&](const SaveInfo& a, const SaveInfo& b) { return when(a) > when(b); });
    return out;
}

std::optional<fs::path> profiles_file(const fs::path& root) {
    std::error_code ec;
    const auto p = below(root, "Profiles");
    return p && fs::is_regular_file(*p, ec) ? p : std::nullopt;
}

BackupResult backup_saves(const fs::path& root, const fs::path& backup_root, const std::string& suffix) {
    BackupResult result;
    const auto profiles = profiles_file(root);
    const auto files = save_files(root);
    if (!profiles && files.empty()) { result.nothing = true; result.detail = "there is nothing to back up"; return result; }
    std::error_code ec;
    fs::create_directories(backup_root, ec);
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local{};
    localtime_r(&now, &local);
    char stamp[32];
    std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &local);
    const fs::path target = backup_root / (stamp + suffix);
    Staging staging{backup_root / std::format(".{}{}.partial", stamp, suffix)};
    if (!fs::create_directory(staging.dir, ec)) {
        result.detail = std::format("cannot create {}: {}", staging.dir.string(), ec ? ec.message() : "it exists");
        staging.dir.clear();
        return result;
    }
    if (profiles && !copy_file(*profiles, staging.dir / "Profiles", result.detail)) return result;
    for (const auto& f : files) if (!copy_file(f, staging.dir / "save" / f.filename(), result.detail)) return result;
    // Renaming onto an empty folder succeeds, so an existing target is refused first.
    if (fs::exists(target, ec)) { result.detail = std::format("{} exists", target.string()); return result; }
    fs::rename(staging.dir, target, ec);
    if (ec) { result.detail = std::format("cannot create {}: {}", target.string(), ec.message()); return result; }
    result.ok = true;
    result.folder = target;
    result.saves = int(files.size());
    return result;
}

ImportResult import_saves(const fs::path& from, const fs::path& root, const fs::path& backup_root) {
    ImportResult result;
    const auto refuse = [&](std::string detail) { result.ok = false; result.detail = std::move(detail); return result; };
    std::error_code ec;
    if (!fs::is_directory(from, ec)) return refuse("the source is not a folder");
    if (inside(from, root)) return refuse("the source is the save folder that is in use");
    const auto source_profiles = profiles_file(from);
    std::vector<fs::path> files;
    for (auto& info : [&] { std::vector<SaveInfo> all; for (const auto& f : save_files(from)) all.push_back(read_save(f)); return all; }()) {
        if (info.complete) files.push_back(info.file);
        else result.damaged.push_back(std::move(info));
    }
    if (!source_profiles) return refuse(files.empty() && result.damaged.empty() ? "the source has neither player profiles nor saves" : "the source has saves but no file \"Profiles\"; without it the saves belong to no player");
    std::string why;
    const auto players = read_profiles(*source_profiles, why);
    if (!players) return refuse("the file \"Profiles\" of the source cannot be used: " + why);

    const BackupResult backup = backup_saves(root, backup_root, "-before-import");
    if (!backup.ok && !backup.nothing) return refuse("the present saves could not be backed up: " + backup.detail);
    result.backup = backup.folder;

    fs::create_directories(root, ec);
    // The new set is written completely beside the old one; then both parts are exchanged by renames.
    Staging staging{root / std::format(".import-{}", ::getpid())};
    fs::remove_all(staging.dir, ec);
    if (!fs::create_directories(staging.dir / "save", ec)) { const auto d = staging.dir; staging.dir.clear(); return refuse(std::format("cannot create {}: {}", d.string(), ec.message())); }
    if (!copy_file(*source_profiles, staging.dir / "Profiles", why)) return refuse(why);
    std::map<std::string, fs::path> lower; // two names that differ in case only are one file for the game
    for (const auto& f : files) {
        std::string key = f.filename().string();
        std::ranges::transform(key, key.begin(), [](unsigned char c) { return char(std::tolower(c)); });
        if (!lower.emplace(key, f).second) continue;
        if (!copy_file(f, staging.dir / "save" / f.filename(), why)) return refuse(why);
    }
    const fs::path old = staging.dir / "old";
    if (!fs::create_directory(old, ec)) return refuse(ec.message());

    const auto old_profiles = below(root, "Profiles");
    const fs::path save_dir = ensure_save_folder(root, ec);
    if (ec) return refuse(std::format("cannot create {}: {}", save_dir.string(), ec.message()));
    const auto old_files = save_files(root);
    std::vector<std::pair<fs::path, fs::path>> moved; // from, to
    const auto move = [&](const fs::path& a, const fs::path& b) { fs::rename(a, b, ec); if (!ec) moved.emplace_back(a, b); return !ec; };
    bool ok = true;
    if (old_profiles) ok = move(*old_profiles, old / "Profiles");
    for (const auto& f : old_files) ok = ok && move(f, old / f.filename());
    for (const auto& [key, f] : lower) ok = ok && move(staging.dir / "save" / f.filename(), save_dir / f.filename());
    ok = ok && move(staging.dir / "Profiles", root / "Profiles");
    if (!ok) {
        const std::string detail = ec.message();
        std::error_code undo;
        for (auto it = moved.rbegin(); it != moved.rend(); ++it) {
            fs::rename(it->second, it->first, undo);
            if (undo) { // keep what could not be put back
                const auto kept = staging.dir;
                staging.dir.clear();
                return refuse(std::format("exchanging the files failed ({}) and could not be undone; they are in {} and in the backup", detail, kept.string()));
            }
        }
        return refuse("exchanging the files failed: " + detail);
    }
    result.ok = true;
    result.saves = int(lower.size());
    result.profiles = int(players->players.size());
    result.detail = std::format("{} saves and {} players imported", result.saves, result.profiles);
    if (!result.damaged.empty()) result.detail += std::format("; {} damaged saves left out", result.damaged.size());
    return result;
}
} // namespace hgn::game
