#pragma once
// The folders of the game as its one drive. Reading looks into the save folder first and then into the installation; everything that is
// written goes to the save folder, so an original installation is never modified.
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace hgn::platform {
struct Folders { std::filesystem::path game, saves; };
void set_folders(Folders);

// Saved games and the players' progress are written to a temporary file, which replaces the old one when it is closed. The check sees
// the complete new file; when it returns false the old one stays. A saved game is checked again before the game reads it.
using CommitCheck = bool (*)(const std::string& name /* below the game folder, backslashes */, const std::filesystem::path& file, std::string& why);
void set_commit_check(CommitCheck);
void set_problem_handler(std::function<void(const std::string& text)>); // tells the player that saving failed
void tell_player(const std::string& text);        // by the same way
void remove_partial_saves();                      // leftovers of a killed process

inline constexpr std::string_view kProgramFolder = R"(C:\Hooligans)", kSystemFolder = R"(C:\WINDOWS)", kDiscFolder = R"(D:\)"; // as the game names them

// "save\save0.x13" or "C:\Hooligans\..." to a real path; empty when it does not exist or lies outside the game's folder.
std::filesystem::path host_path(std::string_view name, bool for_write);

enum class Access : uint8_t { Read, Write, Both };
class DriveFile {
public:
    static std::unique_ptr<DriveFile> open(std::string_view name, Access, bool create); // create: empties an old one
    ~DriveFile();
    int64_t read(void* to, uint32_t bytes);        // negative: error, here and below
    int64_t write(const void* from, uint32_t bytes);
    int64_t seek(int64_t to, int origin);          // as in lseek
    bool truncate();                               // ends the file at the current position
    bool sync();
private:
    DriveFile() = default;
    void commit();
    int fd_ = -1;
    std::string name_;
    std::filesystem::path target_;                 // replaced by the temporary file behind fd_ at the end; empty: written in place
    bool failed_ = false, changed_ = false;        // a file that was only read is not committed
};
bool remove_file(std::string_view name);           // a save is kept as the older generation
bool rename_file(std::string_view from, std::string_view to);
std::vector<std::string> list_folder(std::string_view pattern); // names in code page 1252, sorted; "." and ".." belong to every folder but the first
uint32_t file_error();                             // of the last call that failed, with the numbers of Windows
} // namespace hgn::platform
