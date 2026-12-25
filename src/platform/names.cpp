#include "platform/names.h"
#include "platform/drive.h"
#include "platform/settings.h"
#include "platform/table.h"
#include "platform/text.h"
#include <algorithm>

namespace hgn::platform {
namespace {
// Behind the last dot of the name. nullptr: there is no dot; an ending without letters counts as none.
const char* ending_of(const char* name) {
    if (!name || std::strlen(name) < 2) return nullptr;
    const char* p = name + std::strlen(name) - 1;
    if (*p == '.') return nullptr;
    for (;; --p) {
        if (*p == ':' || *p == '\\') return nullptr;
        if (*p == '.') return p + 1;
        if (p == name) return nullptr;
    }
}
const char* ending_of_type(uint32_t type) { return type < kFileTypes ? g_file_types[type].ending.get() : nullptr; }
std::string_view trim_end(std::string_view s, char c) { while (s.ends_with(c)) s.remove_suffix(1); return s; }
void cut_ending(char* name) {
    if (!has_ending(name)) return;
    const std::string_view s = trim_end(name, ' ');
    name[s.rfind('.')] = 0;
}
void add_ending(char* name, const char* ending) { std::strcat(std::strcat(name, "."), ending); }
bool has_wildcards(const char* s) { return s && std::strpbrk(s, "?*"); }

// Checks everything behind "C:\". Tells where the last dot and the last backslash are.
bool good_characters(const char* path, size_t& dot, size_t& separator) {
    dot = 0;
    separator = 2;
    char before = '\\';
    for (size_t i = 3; path[i]; ++i) {
        const char c = path[i];
        if (c < ' ' || std::strchr("\"*+,/?[]|\x7f:;<=>", c)) return false; // also letters above 127
        if (c == '.' || c == '\\') {
            if (before == '.' || before == '\\') return false;
            (c == '.' ? dot : separator) = i;
        }
        before = c;
    }
    return before != '.' && before != '\\';
}

struct Listing { std::vector<std::string> names; size_t next = 0; };
Table<Listing> g_listings;
constexpr uint32_t kFolderBytes = 0x34a;          // as large as in the original; only the first number is used. The program never gives it back
} // namespace

bool has_ending(const char* name) { return ending_of(name) != nullptr; }
bool is_complete(const char* name) { return std::strlen(name) >= 3 && name[1] == ':'; }
std::string in_folder(FolderType folder, const char* name) { return is_complete(name) ? name : std::string((*g_folder_names.of(folder)).data()) + name; }
std::string with_ending(std::string path, const char* name, const char* ending) { return has_ending(name) ? path : path + ending; }

uint32_t type_of(const char* name) {
    const char* const ending = ending_of(name);
    if (!ending) return 0;
    const auto& types = g_file_types;
    for (uint32_t type = 0; type < kStandardTypes; ++type) if (same(ending, types[type].ending.get())) return type;
    for (uint32_t type = kFileTypes - g_custom_types; type < kFileTypes; ++type) if (same(ending, types[type].ending.get())) return type;
    for (const char* const program : {"exe", "com", "lnk", "pif", "bat"}) if (same(ending, program)) return kExecutableType;
    return 0;                                     // the original also asked Windows for a program that opens the file
}

// ---- folders ----------------------------------------------------------------------------------------------
Path* FolderNames::of(FolderType type) {
    switch (type) {
    case FolderType::Default: return &standard;
    case FolderType::Shared: return &shared;
    case FolderType::Program: return &program;
    case FolderType::Disc: return &disc;
    case FolderType::Graphic: return &graphic;
    case FolderType::Sound: return &sound;
    case FolderType::Movie: return &movie;
    case FolderType::Compound: return &compound;
    default: return nullptr;
    }
}
void read_folder_names(const Settings& settings) {
    FolderNames& f = g_folder_names;
    const auto set = [](Path& path, std::string name) {
        if (!name.ends_with('\\')) name += '\\';
        path = {};
        name.copy(path.data(), path.size() - 1);
    };
    const auto existing = [&](const char* key) { // else the folder of the program
        const auto name = settings.text("Source", key);
        return name && !host_path(*name, false).empty() ? *name : std::string(kProgramFolder);
    };
    set(f.program, std::string(kProgramFolder));
    set(f.disc, std::string(kDiscFolder) + "Media");
    set(f.shared, existing("Shared"));
    set(f.standard, existing("Default"));
    constexpr std::pair<const char*, Path FolderNames::*> kSources[] = {
        {"Graphic", &FolderNames::graphic}, {"Sound", &FolderNames::sound}, {"Movie", &FolderNames::movie}, {"Compound", &FolderNames::compound}};
    for (const auto& [key, folder] : kSources) {
        const std::string source = settings.text("Source", key).value_or("");
        f.*folder = same_text(source, "CDROM") ? f.disc : same_text(source, "Shared") ? f.shared : f.program;
    }
}
void read_file_types(const Settings& settings) {
    if (const auto ending = settings.text("Extensions", "Movie"))
        for (const char* const known : {"avi", "qt", "mov", "mpg", "mpeg", "m1v", "m13"}) if (same_text(*ending, known)) g_movie_ending = {}, ending->copy(g_movie_ending.data(), g_movie_ending.size() - 1);
    const auto set = [](uint32_t type, std::string_view ending, std::string_view name, std::string_view icon, std::string_view description) {
        g_file_types[type] = {{copy_of(ending)}, {copy_of(name)}, {copy_of(icon)}, {copy_of(description)}, 0};
    };
    struct Known { const char *ending, *name, *what; }; // what: for the icon and the description
    constexpr Known kKnown[kStandardTypes] = {
        {"*", "File", "Unknown"}, {"x13", "Compound", "Compound"}, {"???", "File", "Executable"}, {"*", "Document", "Document"}, {"txt", "Text", "Text"}, {"d13", "Data", "Data"},
        {"bmp", "Graphic", "Graphic"}, {"wav", "Sound", "Sound"}, {nullptr, "Movie", "Movie"}, {"q13", "Sequence", "Sequence"}, {"s13", "Sprite", "Sprite"}, {"c13", "Cell", "Cell"},
        {"l13", "Level", "Level"}, {"e13", "Engine", "Engine"}, {"k13", "Control", "Control"}, {"a13", "Alpha", "Alpha"}, {"g13", "GraphicInfo", "Graphic info"},
        {"w13", "SoundInfo", "Sound info"}, {"v13", "MovieInfo", "Movie info"}};
    for (uint32_t type = 0; type < kStandardTypes; ++type) {
        const Known& k = kKnown[type];
        std::string icon = "_" + std::string(k.what) + "File";
        if (const size_t space = icon.find(' '); space != icon.npos) { icon.erase(space, 1); icon[space] = 'I'; }
        set(type, k.ending ? k.ending : g_movie_ending.data(), k.name, icon, std::string(k.what) + " files");
    }
    const auto lowered = [](std::string s) { std::ranges::transform(s, s.begin(), lower); return s; };
    for (uint32_t type = kFileTypes - 1; type >= kStandardTypes; --type) {
        const std::string key = std::to_string(type);
        const auto ending = settings.text("Extensions", key), icon = settings.text("Icons", key), description = settings.text("Descriptions", key);
        if (!ending || !icon || !description) break;
        set(type, lowered(*ending), lowered(settings.text("Names", key).value_or("File")), lowered(*icon), *description);
        ++g_custom_types;
    }
}
void release_file_types() {
    for (FileType& t : g_file_types) {
        for (Ptr<char>* const text : {&t.ending, &t.name, &t.icon_name, &t.description}) release(*text);
        t.icon = 0;
    }
}
bool get_folder_name(int32_t type, char* name) {
    if (!name) return false;
    if (FolderType(type) == FolderType::Root) { put(name, std::string{g_folder_names.standard[0]} + R"(:\)"); return true; }
    const Path* const folder = g_folder_names.of(FolderType(type));
    if (folder) put(name, folder->data());
    return folder != nullptr;
}
bool set_folder_name(int32_t type, const char* name) {
    if (!name || !*name) return false;
    const auto which = FolderType(type);
    if (which != FolderType::Default && which < FolderType::Graphic) return false;
    Path* const folder = g_folder_names.of(which);
    if (!folder || std::strlen(name) + 2 > folder->size()) return false;
    std::string path(name);
    if (!path.ends_with('\\')) path += '\\';
    put(folder->data(), path);
    if (which == FolderType::Default) Settings::set("Source", "Default", path);
    return true;
}
addr open_folder(int32_t type, const char* below, char* first) {
    if (!first) return 0;
    const Path* const folder = g_folder_names.of(FolderType(type));
    std::string path = folder ? folder->data() : "";
    if (below) {
        path += below;
        if (!path.empty() && !path.ends_with('\\') && !path.ends_with(':')) path += '\\';
    }
    const addr block = allocate(kFolderBytes);
    if (!block) return 0;
    auto listing = std::make_unique<Listing>(list_folder(path + "*.*"));
    const auto found = std::ranges::find_if(listing->names, [](const std::string& n) { return n != "." && n != ".."; });
    if (found == listing->names.end()) { guest::free(block); return 0; }
    put(first, *found);
    listing->next = size_t(found - listing->names.begin()) + 1;
    guest::ref<uint32_t>(block) = g_listings.add(std::move(listing));
    return block;
}
bool read_folder(addr folder, char* next) {
    if (!folder || !next) return false;
    Listing* const l = g_listings.get(guest::ref<uint32_t>(folder));
    if (!l || l->next == l->names.size()) return false;
    put(next, l->names[l->next++]);
    return true;
}

// ---- names ------------------------------------------------------------------------------------------------
// The rest of the text is taken as it is, except one backslash at the end.
bool get_file_name(const char* path, char* name) {
    if (!path || !name) return false;
    const std::string_view s = trim_end(trim_end(path, ' '), '\\');
    const size_t start = s.rfind('\\') + 1;       // 0: no folder
    if (start) {
        if (start >= sizeof(Path)) return false;
        std::string rest(path + start);
        if (rest.ends_with('\\')) rest.pop_back();
        put(name, rest);
        return true;
    }
    if (s.empty() || s.size() >= sizeof(Path)) return false;
    put(name, s);
    return true;
}
bool validate_file_name(uint32_t type, bool must_exist, const char* name, char* good) {
    constexpr uint32_t kAny = ~0u;
    if (!name || !good || (type != kAny && type >= kFileTypes)) return false;
    put(good, trim_end(name + std::strspn(name, " "), ' '));
    if (std::strlen(good) < 4 || good[1] != ':' || good[2] != '\\') return false;
    const char drive = upper(good[0]);
    if (drive != 'C' && drive != 'D') return false; // the drives there are
    good[0] = drive;
    size_t dot, separator;
    if (!good_characters(good, dot, separator)) return false;
    if (dot < separator) {
        if (type != kAny) {
            const char* const ending = ending_of_type(type);
            if (!ending) return false;
            if (!has_wildcards(ending)) add_ending(good, ending);
        }
    } else {
        if (!type_of(good + separator + 1)) return false;
        for (char* p = good + dot + 1; *p; ++p) *p = lower(*p);
    }
    if (must_exist) {
        const auto found = list_folder(good);
        if (found.empty()) return false;
        put(good + separator + 1, found.front()); // as it is spelled on the disk
    }
    return true;
}
bool absolute_file_name(int32_t folder, const char* name, uint32_t type, char* path) {
    Path start;
    if (!get_folder_name(folder, start.data()) || !append_to_path(start.data(), name, path)) return false;
    cut_ending(path);
    const char* const ending = ending_of_type(type);
    if (ending) add_ending(path, ending);
    return ending != nullptr;
}
bool relative_file_name(const char* path, uint32_t type, char* name) {
    if (!path || !name) return false;
    if ((path[0] && path[1] == ':') || std::strncmp(path, R"(\\)", 2) == 0) {
        const size_t folder = trim_end(trim_end(path, ' '), '\\').rfind('\\') + 1;
        if (!folder || folder >= sizeof(Path) || !get_file_name(path, name)) return false;
    } else put(name, path);
    if (!type) return true;
    const char* const ending = ending_of_type(type);
    if (!ending) return false;
    cut_ending(name);
    add_ending(name, ending);
    return true;
}
bool append_to_path(const char* path, const char* name, char* joined) {
    if (!path || !name || !joined) return false;
    const std::string_view a = trim_end(path, '\\'), b = trim_end(name, '\\');
    if (a.empty() || b.empty() || a.size() + b.size() + 2 > sizeof(Path)) return false;
    put(joined, std::string(a) + '\\' + std::string(b));
    return true;
}
bool remove_named_file(const char* name) { return name && remove_file(name); }
bool rename_named_file(const char* from, const char* to) { return from && to && rename_file(from, to); }

// ---- types ------------------------------------------------------------------------------------------------
uint32_t get_first_standard_file_info() { return 0; }
uint32_t get_last_standard_file_info() { return kStandardTypes - 1; }
uint32_t get_first_custom_file_info() { return g_custom_types ? kFileTypes - g_custom_types : 0; }
uint32_t get_last_custom_file_info() { return g_custom_types ? kFileTypes : 0; }
bool get_icon_name(uint32_t type, char* name) {
    const char* const icon = type < kFileTypes ? g_file_types[type].icon_name.get() : nullptr;
    if (!name || !icon) return false;
    put(name, icon);
    return true;
}
addr get_icon_data(uint32_t type) { return type < kFileTypes ? g_file_types[type].icon : 0; }
addr set_icon_data(uint32_t type, addr icon) { return type < kFileTypes ? g_file_types[type].icon = icon : 0; }
} // namespace hgn::platform
