#include "platform/archive.h"
#include "platform/names.h"
#include "platform/text.h"
#include <algorithm>

namespace hgn::platform {
namespace {
constexpr char kSignature[] = "PACK";
bool by_name(const Archive::Entry& a, const Archive::Entry& b) { return compare(a.name, b.name) < 0; }
bool by_place(const Archive::Entry& a, const Archive::Entry& b) { return a.at < b.at; }

std::string path_of(const char* name) { return with_ending(in_folder(FolderType::Compound, name), name, ".x13"); }
bool read_list(Archive* a) {
    if (!read_all(a->file, &a->head, sizeof a->head) || std::strncmp(a->head.signature, kSignature, 4) != 0) return false;
    if (seek_file(a->file, int32_t(a->head.entries_at), kFromStart) == -1) return false;
    a->count = a->head.entries_bytes / sizeof(Archive::Entry);
    if (!a->count) return true;
    a->entries.value = allocate(a->head.entries_bytes);
    if (!a->entries) return false;
    if (!read_all(a->file, a->entries.get(), a->head.entries_bytes)) { release(a->entries); return false; }
    std::ranges::sort(a->list(), by_name);
    return true;
}
// Closes the gaps between the contents. Returns the end of the last one, 0 after an error.
uint32_t move_together(Archive* a) {
    std::ranges::sort(a->list(), by_place);
    uint32_t end = sizeof a->head, room = 0;
    addr block = 0;
    bool good = true;
    for (Archive::Entry& e : a->list()) {
        if (!e.name[0]) continue;                 // deleted
        if (e.at != end) {
            if (e.bytes > room) block = guest::realloc(block, room = e.bytes, false);
            good = seek_file(a->file, int32_t(e.at), kFromStart) != -1 && read_all(a->file, guest::ptr(block), e.bytes)
                && seek_file(a->file, int32_t(end), kFromStart) != -1 && write_all(a->file, guest::ptr(block), e.bytes);
            if (!good) break;
            e.at = end;
        }
        end += e.bytes;
    }
    release(block);
    return good ? end : 0;
}
// Contents, then the list, then the head, and nothing behind the list.
bool pack(Archive* a) {
    if (!a->file || !(a->flags & Archive::kWritable)) return false;
    if (!(a->flags & (Archive::kChanged | Archive::kAppending))) return true;
    a->flags &= ~(Archive::kChanged | Archive::kAppending);
    if (!a->count) return true;
    const uint32_t end = move_together(a);
    if (!end || seek_file(a->file, int32_t(end), kFromStart) == -1) return false;
    std::ranges::sort(a->list(), by_name);
    uint32_t kept = 0;
    for (const Archive::Entry& e : a->list()) {
        if (!e.name[0]) continue;
        if (!write_all(a->file, &e, sizeof e)) return false;
        a->entries.get()[kept++] = e;
    }
    a->count = kept;
    a->head.entries_at = end;
    a->head.entries_bytes = kept * uint32_t(sizeof(Archive::Entry));
    a->entries.value = guest::realloc(a->entries.value, a->head.entries_bytes, false);
    if (!truncate_file(a->file) || seek_file(a->file, 0, kFromStart) == -1 || !write_all(a->file, &a->head, sizeof a->head)) return false;
    close_file(a->file);                          // a saved game takes its place under its name here
    a->file = open_file(a->name.get(), kReadWrite, kExisting, 0);
    return a->file != 0;
}
} // namespace

Archive::Entry* Archive::find(const char* wanted) const {
    const auto all = list();
    const auto at = std::ranges::lower_bound(all, wanted, [](const char* a, const char* b) { return compare(a, b) < 0; }, [](const Entry& e) { return e.name; });
    return at != all.end() && same(at->name, wanted) ? &*at : nullptr;
}

Archive* open_compound(const char* name, bool writable) {
    if (!name) return nullptr;
    const std::string path = path_of(name);
    Archive* const a = make<Archive>();
    if (!a) return nullptr;
    a->file = open_file(path.c_str(), writable ? kReadWrite : kRead, kExisting, writable ? 0 : 1);
    a->flags = writable ? uint32_t(Archive::kWritable) : 0;
    if (a->file) {
        a->name.value = copy_of(path);
        if (a->name && read_list(a)) return a;
        release(a->name);
        close_file(a->file);
    }
    guest::free(guest::to_guest(a));
    return nullptr;
}
Archive* create_compound(const char* name) {
    if (!name) return nullptr;
    const std::string path = path_of(name);
    Archive* const a = make<Archive>();
    if (!a) return nullptr;
    a->file = open_file(name, kReadWrite, kCreate, 0); // fault of the original: not the path above, so the name must be complete
    if (a->file) {
        a->name.value = copy_of(path);
        a->head = {{'P', 'A', 'C', 'K'}, sizeof a->head, 0};
        a->flags = Archive::kWritable;
        if (a->name && write_all(a->file, &a->head, sizeof a->head)) return a;
        release(a->name);
        close_file(a->file);
    }
    guest::free(guest::to_guest(a));
    return nullptr;
}
bool close_compound(Archive* a) {
    if (!a) return false;
    if (a->flags & Archive::kChanged) pack(a);
    if (g_archive.get() == a) g_archive.value = 0;
    close_file(a->file);
    release(a->name);
    release(a->entries);
    guest::free(guest::to_guest(a));
    return true;
}
Archive* get_compound() { return g_archive.get(); }
Archive* set_compound(Archive* a) { g_archive.value = guest::to_guest(a); return a; }
addr get_compound_file(Archive* a) { return a ? a->file : 0; }

addr lookup_compound(Archive* a, const char* name, int32_t* at, uint32_t* bytes) {
    if (!a || !a->count || a->flags & Archive::kAppending || !name) return 0;
    const Archive::Entry* const e = a->find(name);
    if (!e || seek_file(a->file, int32_t(e->at), kFromStart) == -1) return 0;
    *at = int32_t(e->at);
    *bytes = e->bytes;
    return a->file;
}
addr append_compound(Archive* a, const char* name, int32_t* at) {
    if (!a || !(a->flags & Archive::kWritable) || a->flags & Archive::kAppending || !name) return 0;
    if (std::strlen(name) >= sizeof Archive::Entry::name || a->find(name)) return 0;
    const addr longer = guest::realloc(a->entries.value, a->head.entries_bytes + uint32_t(sizeof(Archive::Entry)), false);
    if (!longer) return 0;
    a->entries.value = longer;
    if (seek_file(a->file, int32_t(a->head.entries_at), kFromStart) == -1) return 0; // the new content overwrites the old list
    *at = int32_t(a->head.entries_at);
    a->flags |= Archive::kAppending;
    Archive::Entry& e = a->entries.get()[a->count] = {};
    put(e.name, name);
    return a->file;
}
bool update_compound(Archive* a, uint32_t bytes) {
    if (!a || !(a->flags & Archive::kAppending)) return false;
    a->flags &= ~Archive::kAppending;
    if (!bytes) return true;
    a->flags |= Archive::kChanged;
    a->head.entries_bytes += uint32_t(sizeof(Archive::Entry));
    Archive::Entry& e = a->entries.get()[a->count++];
    e.at = a->head.entries_at;
    e.bytes = bytes;
    a->head.entries_at += bytes;
    std::ranges::sort(a->list(), by_name);
    return true;
}
int32_t get_compound_count(Archive* a) { return a ? int32_t(std::min(a->count, uint32_t(INT32_MAX))) : 0; }
uint32_t get_compound_info(Archive* a, int32_t index, char* name) {
    if (!a || index < 0 || uint32_t(index) >= a->count || !name) return 0;
    put(name, a->list()[size_t(index)].name);
    return type_of(name);
}
bool get_compound_name(Archive* a, char* name) {
    if (!a || !name) return false;
    put(name, a->name.get());
    return true;
}
} // namespace hgn::platform
