#pragma once
// Save games and player profiles of the original game, read without the game (docs/save-compatibility.md).
// A save root holds `Profiles` and the folder `save`. The names of saves carry the index of a profile, so the two
// belong together: backups and imports always handle them as one set. Needs no guest runtime.
#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace hgn::game {
struct SaveTime { int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0; }; // local time of the computer that saved

struct SaveInfo {
    std::filesystem::path file;
    uint64_t size = 0;
    int profile = -1, number = -1;  // from the name SaveNNNMMM.x13; -1 for other names
    std::string level, title;       // UTF-8; level is "Level1" and so on, empty in saves of a match for two or more; title is typed by the player
    int mission = -1;               // index of the selected mission, 0 to 10
    int camera_x = 0, camera_y = 0; // map pixels
    SaveTime saved;
    std::array<int, 4> version{};   // version mark of the logic state: 1.6.0.6 for the known editions
    bool complete = false;
    std::string problem;            // why it is not complete
};

struct Profile {
    std::string name, club;         // UTF-8
    int unlocked_mission = 0;       // highest mission that can be selected, 0 to 10
};
struct Profiles { std::vector<Profile> players; int current = -1; };

// Never throws and never changes the file.
SaveInfo read_save(const std::filesystem::path& file);
bool save_complete(const std::filesystem::path& file, std::string& why);
std::optional<Profiles> read_profiles(const std::filesystem::path& file, std::string& why);
// win32::CommitCheck: name is the game's relative path with backslashes. Files that are not saves pass.
bool check_commit(const std::string& name, const std::filesystem::path& file, std::string& why);

// Reuse the spelling found on disk so a new empty directory cannot hide Windows saves.
std::filesystem::path ensure_save_folder(const std::filesystem::path& root, std::error_code& ec);
// The saves below root, newest first, damaged ones included. Upper and lower case do not matter.
std::vector<SaveInfo> list_saves(const std::filesystem::path& root);
std::optional<std::filesystem::path> profiles_file(const std::filesystem::path& root);

struct BackupResult {
    bool ok = false, nothing = false;        // nothing: there is neither a profile nor a save
    std::string detail;
    std::filesystem::path folder;
    int saves = 0;
};
// Copies the set to backup_root/<yyyyMMdd-HHmmss><suffix>, never into an existing folder.
BackupResult backup_saves(const std::filesystem::path& root, const std::filesystem::path& backup_root, const std::string& suffix = {});

struct ImportResult {
    bool ok = false;
    std::string detail;
    std::filesystem::path backup;            // of the previous set; empty when there was none
    int saves = 0, profiles = 0;
    std::vector<SaveInfo> damaged;           // left out
};
// Replaces the set in root by the one in `from` (a game folder, a save root or a backup). `from` is only read. The present set is
// backed up first; other files in root stay. On failure root is as before.
ImportResult import_saves(const std::filesystem::path& from, const std::filesystem::path& root, const std::filesystem::path& backup_root);
} // namespace hgn::game
