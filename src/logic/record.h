#pragma once
// Members of the record format: each class of the original has one function per member and direction, and each member a property
// object whose functions look at the version of the file first.
#include "base/registry.h"
#include "base/object.h"
#include "logic/model.h"
#include <string_view>

namespace hgn::logic {
struct StreamHead {                               // XIIIStream, only its version
    uint8_t reserved[0x40];
    uint32_t version;
};

inline bool load_member(GameObject* object, base::XIIIStream* stream, const base::Property* member, void* value) {
    if (reinterpret_cast<StreamHead*>(stream)->version < member->since) return true;
    return object->load_property(stream, member, value);
}
inline bool save_member(GameObject* object, base::XIIIStream* stream, const base::Property* member, const void* value) {
    if (reinterpret_cast<StreamHead*>(stream)->version < member->since) return true;
    return object->save_property(stream, member, value);
}

// kObject: where the object with the property functions is inside the class.
template <uint32_t kOffset, addr kMember, uint32_t kObject = 0> bool load_value(uint8_t* self, base::XIIIStream* s) {
    static const addr member = port::place("logix", kMember);
    return load_member(reinterpret_cast<GameObject*>(self + kObject), s, guest::ptr<base::Property>(member), self + kOffset);
}
template <uint32_t kOffset, addr kMember, uint32_t kObject = 0> bool save_value(uint8_t* self, base::XIIIStream* s) {
    static const addr member = port::place("logix", kMember);
    return save_member(reinterpret_cast<GameObject*>(self + kObject), s, guest::ptr<base::Property>(member), self + kOffset);
}

// Newer files have a word in front of some values.
void write_label(base::XIIIStream*, std::string_view label);
bool read_label(base::XIIIStream*, std::string_view label, uint32_t longest = 15); // false: it is not there, and nothing was read

// Function of a property: files older than the game's last format have no such value.
inline constexpr uint32_t kSince = 0x1060006;
template <uint32_t kSlot, uint32_t kObject = 0> bool transfer(void*, base::XIIIStream* s, uint8_t* object) {
    if (reinterpret_cast<StreamHead*>(s)->version < kSince) return true;
    return port::virtual_call<bool>(object ? object - kObject : nullptr, kSlot, s);
}
} // namespace hgn::logic
