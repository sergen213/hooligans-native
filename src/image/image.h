#pragma once
// A module of the original game that is not loaded: we reserve its address range and build there what our functions use, at the addresses
// of the original. Nothing is copied. Each kind of thing has a description in C++:
//   functions        nothing at first; port::install puts the numbers of our functions there
//   virtual tables   with the type information in front of them (base/rtti.h), as differences from the table of another class
//   variables        by name, with their start values; everything else is zero
//   imports, exports for the other modules
//   number tables and names of files, as in the original; what a player reads is not here but comes from his own files (player_texts.h)
// The registry of classes is filled by our own registering functions, as the start code of the original did.
#include "runtime/guest.h"
#include <filesystem>
#include <initializer_list>
#include <span>

namespace hgn::image {
using guest::addr;
// Addresses are those of the original at its preferred base. Names of classes are given without ".?AV" and "@@".
struct Base { const char* name; uint32_t offset; bool is_virtual = false; }; // virtual: the object has a table that tells where it is
struct Type { const char* name; std::initializer_list<Base> bases; };  // the bases come first in the list
struct Slot { uint32_t slot; addr function; };
struct Table { addr at; const char* type; uint32_t offset, slots; addr like; std::initializer_list<Slot> own; }; // like: 0, or a table before this one
struct ShortTable { addr at; std::initializer_list<addr> functions; };   // without type information
struct Variable { addr at; uint32_t bytes; const char* name; uint32_t start = 0; };
struct DoubleInitializer {
    addr entry, at;
    double value;
    void run(addr relocation) const { guest::ref<double>(at + relocation) = value; }
};
struct Import { addr at; const char *module, *name; };
struct Export { const char* name; addr at; };
struct Name { addr at; const char* text; };
struct Row { addr at; const char* use; const char* columns; std::initializer_list<int64_t> values; }; // columns: "" for words; else b is a byte. Addresses are in base 16
struct PlayerTexts { const char* use; std::initializer_list<addr> places; };
struct Description {
    const char* module;
    addr preferred, code_end, free, end;           // functions up to code_end; from `free` on the original has nothing that we need
    std::span<const Type> types;
    std::span<const Table> tables;
    std::span<const ShortTable> short_tables;
    std::span<const Variable> variables;
    std::span<const Import> imports;
    std::span<const Export> exports;
    std::span<const Name> names{};
    std::span<const Row> rows{};
    std::span<const PlayerTexts> player_texts{};
    std::span<const DoubleInitializer> double_initializers{};
    bool is_program = false;                       // has to be at its address
};
extern const DoubleInitializer kRadians[11];
extern const Description kLogix, kHooligans;

// Before the modules that import from it. `start` replaces the start code; it runs on the first thread of the game.
bool build(const Description&, addr start, std::string& error);
bool is_built(std::string_view module);
// Puts the texts for the player at their places: those of the game folder, or words of ours (player_texts.h).
void read_player_texts(const Description&, const std::filesystem::path& game_dir);
addr text(std::string_view module, std::string_view); // kept once, inside the module; 0 when it is not built
} // namespace hgn::image
