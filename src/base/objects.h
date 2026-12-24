#pragma once
// XIIIObjects: an object that holds others in an array. Places may be empty.
#include "base/array.h"
#include "base/node.h"

namespace hgn::base {
#pragma pack(push, 1)
struct XIIIObjects : XIIIObject {
    static constexpr std::string_view kType = ".?AVXIIIObjects@@";
    enum Slot : uint32_t { kLoadGrowth = kXIIIObjectSlots, kSaveGrowth, kLoadObjects, kSaveObjects, kXIIIObjectsSlots };

    Array array;

    port::Ptr<XIIIObject>* items() const { return guest::ptr<port::Ptr<XIIIObject>>(array.data.value); }

    struct Own {
        static bool assign(XIIIObjects*, Object* other); // both hold the same objects afterwards
        static void do_deactivate(XIIIObjects* o) { o->array.reserve(0, 4); }
        static bool do_register_object(XIIIObjects*, XIIIObject*);
        static bool do_unregister_object(XIIIObjects*, XIIIObject*);
        static bool load_growth(XIIIObjects*, XIIIStream*);
        static bool save_growth(XIIIObjects*, XIIIStream*);
        static bool load_objects(const Library&, XIIIObjects*, XIIIStream*);
        static bool save_objects(const Library&, XIIIObjects*, XIIIStream*);
    };
};
static_assert(sizeof(XIIIObjects) == 36);
#pragma pack(pop)

XIIIObjects* construct_objects(const Library&, XIIIObjects*, bool owns); // owns: objects that go away are destroyed
void destruct_objects(const Library&, XIIIObjects*);
} // namespace hgn::base
