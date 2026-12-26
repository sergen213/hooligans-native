#include "base/text.h"
#include "base/memory.h"
#include <bit>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace hgn::base {
namespace {
constexpr int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }
constexpr int upper(int c) { return c >= 'a' && c <= 'z' ? c - 32 : c; }
template <int (*Change)(int)> char* change_case(char* text) {
    for (char* p = text; p && *p; ++p) *p = char(Change(static_cast<signed char>(*p)));
    return text;
}
template <class T> T take(const uint32_t*& arguments) {
    T v;
    std::memcpy(&v, arguments, sizeof v);
    arguments += sizeof(T) / 4;
    return v;
}
} // namespace

int compare_text(const char* a, const char* b) {
    if (!a) return b != nullptr;
    if (!b) return -1;
    for (;; ++a, ++b) {
        const int difference = lower(static_cast<signed char>(*a)) - lower(static_cast<signed char>(*b));
        if (difference || !*a || !*b) return difference;
    }
}
char* make_lower(char* text) { return change_case<lower>(text); }
char* make_upper(char* text) { return change_case<upper>(text); }
char* next_part(char* text, const char* between) {
    static thread_local char* rest = nullptr;
    return text || rest ? strtok_r(text, between, &rest) : nullptr;
}

addr set_text(port::Ptr<char>* text, const char* value) {
    if (!text) return 0;
    if (text->value && text->get() == value) return text->value;
    release(text);
    if (!value) return 0;
    const uint32_t bytes = uint32_t(std::strlen(value)) + 1;
    text->value = allocate(bytes);
    if (*text) std::memcpy(text->get(), value, bytes);
    return text->value;
}
addr reserve_text(port::Ptr<char>* text, uint32_t length) {
    if (!text) return 0;
    release(text);
    return length ? text->value = allocate(length + 1) : 0;
}

std::string format_text(const char* format, const uint32_t* arguments) {
    std::string out;
    for (const char* p = format; *p; ++p) {
        if (*p != '%') { out += *p; continue; }
        std::string spec = "%";
        for (++p; *p && std::strchr("-+ #0123456789.*", *p); ++p) {
            if (*p == '*') spec += std::to_string(take<int32_t>(arguments));
            else spec += *p;
        }
        bool wide = false, half = false;
        if (std::strncmp(p, "I64", 3) == 0) { wide = true; p += 3; }
        for (; *p == 'l' || *p == 'h' || *p == 'L'; ++p) half = *p == 'h';
        char piece[512];
        const auto put = [&](auto value) {
            const int n = std::snprintf(piece, sizeof piece, spec.c_str(), value);
            if (n < int(sizeof piece)) { out.append(piece, size_t(n > 0 ? n : 0)); return; }
            std::string large(size_t(n), 0);
            std::snprintf(large.data(), large.size() + 1, spec.c_str(), value);
            out += large;
        };
        switch (*p) {
        case 0: return out;
        case 'd': case 'i':
            if (wide) { spec += "lld"; put(static_cast<long long>(take<int64_t>(arguments))); }
            else { spec += 'd'; const int32_t v = take<int32_t>(arguments); put(half ? int16_t(v) : v); }
            break;
        case 'u': case 'x': case 'X': case 'o':
            if (wide) { spec += "ll"; spec += *p; put(static_cast<unsigned long long>(take<uint64_t>(arguments))); }
            else { spec += *p; const uint32_t v = take<uint32_t>(arguments); put(half ? uint16_t(v) : v); }
            break;
        case 'p': spec = "%08X"; put(take<uint32_t>(arguments)); break;
        case 'c': spec += 'c'; put(int(take<uint32_t>(arguments) & 0xff)); break;
        case 's': {
            const char* const text = guest::ptr<const char>(take<uint32_t>(arguments));
            spec += 's';
            put(text ? text : "(null)");
            break;
        }
        case 'e': case 'E': case 'f': case 'g': case 'G': spec += *p; put(take<double>(arguments)); break;
        default: out += *p; break;                // "%%", and unknown letters without the sign
        }
    }
    return out;
}

void Text::clear() { release(&data); capacity = length = 0; }
bool Text::resize(int32_t wanted) {
    if (wanted == length) return true;
    if (wanted <= 0) { clear(); return false; }
    const int32_t room = (wanted + 32) / 32 * 32;
    if (room != capacity && !reallocate(&data, uint32_t(room))) { capacity = length = 0; return false; }
    const int32_t keep = wanted > length ? length : wanted;
    std::memset(data.get() + keep, 0, size_t(room - keep));
    capacity = room;
    length = wanted;
    return true;
}
Text* Text::assign(const Text& other) {
    if (!other.data) { clear(); return this; }
    if (!reallocate(&data, uint32_t(other.capacity))) { capacity = length = 0; return this; }
    capacity = other.capacity;
    std::memmove(data.get(), other.data.get(), size_t(capacity));
    length = other.length;
    return this;
}
Text* Text::assign(const char* text) {
    if (!text) { clear(); return this; }
    if (resize(int32_t(std::strlen(text)))) std::memmove(data.get(), text, size_t(length));
    return this;
}
Text* Text::append(const char* text) {
    const int32_t before = length, more = text ? int32_t(std::strlen(text)) : 0;
    if (more && resize(before + more)) std::memcpy(data.get() + before, text, size_t(more));
    return this;
}

int32_t Block::resize(int32_t wanted) {
    if (wanted <= 0) release(&data);
    else if (wanted != size && replace_block(&data.value, uint32_t(wanted))) return size = wanted;
    size = 0;                                     // fault of the original: a block that already has the size loses it, and that counts as failed
    return 0;
}
void Block::clear() { release(&data); size = 0; }
namespace {
// The last dot of a name without folders; null when there is none or when nothing comes behind it.
const char* extension_of(const char* name) {
    if (!name || std::strlen(name) < 2) return nullptr;
    for (const char* c = name + std::strlen(name) - 1;; --c) {
        if (*c == '.') return c[1] ? c : nullptr;
        if (c == name || *c == ':' || *c == '\\') return nullptr;
    }
}
} // namespace
bool has_extension(const char* name) { return extension_of(name) != nullptr; }
bool copy_extension(const char* name, char* extension) {
    const char* const dot = extension ? extension_of(name) : nullptr;
    if (dot) std::strcpy(extension, dot + 1);
    return dot != nullptr;
}
bool has_wildcards(const char* name) { return name && std::strpbrk(name, "?*"); }

// Short texts have places of their own: a block of the game's heap would move the addresses of all later objects.
namespace {
constexpr size_t kPlaceSize = 256, kPlaces = 64;
std::mutex g_places_mutex;
guest::addr g_places = 0;
uint64_t g_taken = 0;
guest::addr take_place() {
    std::lock_guard lock(g_places_mutex);
    if (!g_places) g_places = guest::alloc_pages(kPlaceSize * kPlaces);
    const int free = std::countr_one(g_taken);
    if (!g_places || free == int(kPlaces)) return 0;
    g_taken |= uint64_t(1) << free;
    return g_places + guest::addr(free * kPlaceSize);
}
} // namespace
GuestText::GuestText(const std::string& text) : block_(text.size() < kPlaceSize ? take_place() : 0) {
    if (!block_) block_ = guest::alloc(text.size() + 1);
    if (block_) std::memcpy(guest::ptr(block_), text.c_str(), text.size() + 1);
}
GuestText::~GuestText() {
    const size_t offset = size_t(block_) - g_places;
    if (!g_places || block_ < g_places || offset >= kPlaceSize * kPlaces) {
        guest::free(block_);
        return;
    }
    std::memset(guest::ptr(block_), 0, std::strlen(guest::ptr<char>(block_))); // as it was: the original has no such text, and the comparison would see it
    std::lock_guard lock(g_places_mutex);
    g_taken &= ~(uint64_t(1) << (offset / kPlaceSize));
}
void reserve_texts() { GuestText(""); }
} // namespace hgn::base
