#pragma once
// Texts of the original program that a player reads: names of teams, a few labels, the words of the cheats and the credits.
// They are not in our sources. The importer reads them once from the user's own program of the USA disc and writes them to a file in the
// game folder. Without them the game shows words of ours.
#include "image/image.h"
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace hgn::image {
inline constexpr std::string_view kTextsFile = "program-texts.txt";
// SHA-256 of the only program whose texts we read. The European one is protected, others are changed by third parties.
inline constexpr std::string_view kReadableProgram = "59688f445ef3bd9de47673c093f1ae2e0c4c684976e9b9f67c6e41c697e88a48";

using PlayerWords = std::map<addr, std::string>; // code page 1252, by the address in the original; one for each place of the description
uint32_t room_for_text(const Description&, addr); // bytes up to the next thing, with the final 0

// Finds the texts through the section table; the program is only data here. The caller knows which program it is.
std::optional<PlayerWords> words_of_program(const Description&, std::span<const uint8_t> file);
// The file is ASCII: a line with the format and its version, a line "ADDRESS TEXT" for each text in the order of the addresses, and a line
// with their number. What is not printable ASCII, a backslash, and a space at the end are written as \xHH.
std::string to_file(const PlayerWords&);
std::optional<PlayerWords> words_of_file(const Description&, std::string_view); // nullopt: another version, incomplete or damaged
// Empty: the original has a text here and we have none.
PlayerWords own_words(const Description&);
// What the game shows: the file in the game folder, else a readable program there, else words of ours.
PlayerWords find_player_words(const Description&, const std::filesystem::path& game_dir);
} // namespace hgn::image
