#pragma once
// Names of files as the game writes them: "C:\folder\name.ending". Its folders, and the types of files it knows by their ending.
#include "platform/heap.h"
#include <array>
#include <string>

namespace hgn::platform {
using Path = std::array<char, 260>;
enum class FolderType : int32_t { Default = -2, Shared, Root, Program, Disc, Graphic, Sound, Movie, Compound };
struct FolderNames {                              // each ends with a backslash
    Path program{}, disc{}, graphic{}, sound{}, movie{}, compound{}, standard{}, shared{};
    Path* of(FolderType);                         // nullptr: Root and unknown numbers
};
inline FolderNames g_folder_names;
class Settings;
void read_folder_names(const Settings&);
void read_file_types(const Settings&);            // the usual ones, and up to 238 that the settings add
void release_file_types();

struct FileType {
    Ptr<char> ending, name, icon_name, description;
    addr icon;                                    // set and used by the program
};
static_assert(sizeof(FileType) == 0x14);
inline constexpr uint32_t kFileTypes = 256, kStandardTypes = 19, kExecutableType = 2;
inline std::array<FileType, kFileTypes> g_file_types{};
inline Path g_movie_ending{'a', 'v', 'i'};
inline uint32_t g_custom_types = 0; // from the settings file; they fill the table from its end

bool has_ending(const char* name);
bool is_complete(const char* name);               // with a drive
std::string in_folder(FolderType, const char* name); // unless it is complete
std::string with_ending(std::string path, const char* name, const char* ending); // unless name has one
bool get_file_name(const char* path, char* name);  // without its folder
uint32_t type_of(const char* name);               // 0: unknown

bool get_folder_name(int32_t type, char* name);
bool set_folder_name(int32_t type, const char* name);
addr open_folder(int32_t type, const char* below, char* first); // files and folders in it; first gets the first name. 0: there is none
bool read_folder(addr folder, char* next);
bool validate_file_name(uint32_t type, bool must_exist, const char* name, char* good); // type -1: with any ending
bool absolute_file_name(int32_t folder, const char* name, uint32_t type, char* path);
bool relative_file_name(const char* path, uint32_t type, char* name); // without its folder, with the ending of the type
bool append_to_path(const char* path, const char* name, char* joined);
bool remove_named_file(const char* name);
bool rename_named_file(const char* from, const char* to);

uint32_t get_first_standard_file_info();
uint32_t get_last_standard_file_info();
uint32_t get_first_custom_file_info();            // 0: there are none
uint32_t get_last_custom_file_info();             // one behind the last, a fault of the original
bool get_icon_name(uint32_t type, char* name);
addr get_icon_data(uint32_t type);
addr set_icon_data(uint32_t type, addr icon);
} // namespace hgn::platform
