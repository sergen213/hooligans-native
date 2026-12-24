#include "base/rtti.h"
#include "base/memory.h"
#include <string>

namespace hgn::base {
namespace {
using port::Ptr;
struct TypeName { addr table, undecorated; char decorated[1]; };
struct BaseClass { Ptr<TypeName> type; int32_t bases, offset, virtual_table, virtual_offset; uint32_t flags; };
struct Hierarchy { uint32_t signature, flags; int32_t count; Ptr<Ptr<BaseClass>> bases; };
struct Locator { uint32_t signature; int32_t offset, constructor_offset; Ptr<TypeName> type; Ptr<Hierarchy> hierarchy; };

// The names of the original compiler: "Inner@Outer@@", "?$Template@arguments@@", where $0 comes before a number, H is int and PA a pointer.
std::string read_scopes(std::string_view& s);
std::string read_type(std::string_view& s) {
    if (s.starts_with("PA")) { s.remove_prefix(2); return read_type(s) + " *"; }
    if (s.starts_with("$0")) {                    // one digit is one more than it says, others are in base 16 with letters
        s.remove_prefix(2);
        if (s[0] >= '0' && s[0] <= '9') { const int digit = s[0] - '0' + 1; s.remove_prefix(1); return std::to_string(digit); }
        int value = 0;
        for (; !s.empty() && s[0] != '@'; s.remove_prefix(1)) value = value * 16 + (s[0] - 'A');
        if (!s.empty()) s.remove_prefix(1);
        return std::to_string(value);
    }
    const char kind = s[0];
    s.remove_prefix(1);
    if (kind == 'V') return "class " + read_scopes(s);
    if (kind == 'U') return "struct " + read_scopes(s);
    return kind == 'H' ? "int" : std::string(1, kind);
}
std::string read_part(std::string_view& s) {      // up to and including the '@'
    const bool is_template = s.starts_with("?$");
    if (is_template) s.remove_prefix(2);
    const size_t end = s.find('@');
    std::string name(s.substr(0, end));
    s.remove_prefix(end == s.npos ? s.size() : end + 1);
    if (!is_template) return name;
    name += '<';
    for (const char* comma = ""; !s.empty() && s[0] != '@'; comma = ",") name += comma + read_type(s);
    if (!s.empty()) s.remove_prefix(1);
    return name + (name.ends_with('>') ? " >" : ">");
}
std::string read_scopes(std::string_view& s) {
    std::string name = read_part(s);
    while (!s.empty() && s[0] != '@') name = read_part(s) + "::" + name;
    if (!s.empty()) s.remove_prefix(1);
    return name;
}
} // namespace

addr readable_name(addr type_information) {
    auto& type = guest::ref<TypeName>(type_information);
    if (!type.undecorated) {
        std::string_view decorated = type.decorated + 3; // ".?A"
        const std::string name = read_type(decorated);
        type.undecorated = allocate(uint32_t(name.size()) + 1);
        if (type.undecorated) std::memcpy(guest::ptr(type.undecorated), name.c_str(), name.size() + 1);
    }
    return type.undecorated;
}
const char* class_name_of(const void* object) {
    const addr table = *static_cast<const addr*>(object);
    return guest::ptr<const char>(readable_name(guest::ref<Ptr<Locator>>(table - 4)->type.value)) + 6;
}

addr part_of_class(const void* object, std::string_view decorated) {
    if (!object) return 0;
    const addr table = *static_cast<const addr*>(object);
    const Locator& locator = *guest::ref<Ptr<Locator>>(table - 4);
    const Hierarchy& all = *locator.hierarchy;
    for (int32_t i = 0; i < all.count; ++i) {     // no class of the game has a virtual base
        const BaseClass& base = *all.bases.get()[i];
        if (decorated == base.type->decorated) return guest::to_guest(object) - uint32_t(locator.offset) + uint32_t(base.offset);
    }
    return 0;
}
} // namespace hgn::base
