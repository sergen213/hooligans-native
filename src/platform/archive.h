#pragma once
// Archives of the game (".x13"): files in one file, with a list of their names at the end. Pictures and sounds are looked up in the
// current archive first.
#include "platform/files.h"

namespace hgn::platform {
struct Archive {
    enum Flag : uint32_t { kWritable = 1, kChanged = 2, kAppending = 4 };
    struct Entry { char name[56]; uint32_t at, bytes; }; // sorted by name, without regard to case
    addr file;
    Ptr<char> name;
    struct Head { char signature[4]; uint32_t entries_at, entries_bytes; } head; // as at the start of the file
    Ptr<Entry> entries;
    uint32_t count, flags;

    std::span<Entry> list() const { return {entries.get(), count}; }
    Entry* find(const char* name) const;
};
static_assert(sizeof(Archive) == 0x20 && sizeof(Archive::Entry) == 0x40);
inline Ptr<Archive> g_archive;

Archive* open_compound(const char* name, bool writable);
Archive* create_compound(const char* name);
bool close_compound(Archive*);                    // writes the list when something was added
Archive* get_compound();
Archive* set_compound(Archive*);
addr get_compound_file(Archive*);
addr lookup_compound(Archive*, const char* name, int32_t* at, uint32_t* bytes); // the file of the archive, at the start of the content; 0: not found
addr append_compound(Archive*, const char* name, int32_t* at); // the file, at the place for the new content
bool update_compound(Archive*, uint32_t bytes);   // ends that; 0 bytes: nothing was added
int32_t get_compound_count(Archive*);
uint32_t get_compound_info(Archive*, int32_t index, char* name); // the type of the file
bool get_compound_name(Archive*, char* name);
} // namespace hgn::platform
