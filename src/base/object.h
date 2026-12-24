#pragma once
// tObject and XIIIObject, the roots of all classes of the game.
//
// Every object is still made with a virtual table of the original program. The plain member functions call through that table; the
// functions in `Own` are what the class itself puts into it. A derived class calls the version of its base as `Base::Own::name(this)`.
// Names come from the messages of the original. Members are packed: some classes of the game have members at odd addresses.
#include "base/library.h"
#include "base/memory.h"
#include "base/rtti.h"
#include "base/text.h"

namespace hgn::base {
struct List;
struct Object;
struct XIIIList;
struct XIIIObject;
struct Property;
struct XIIIStream;

void destroy_object(Object* object);              // free() and delete; null is allowed

#pragma pack(push, 1)
struct Object {                                   // tObject
    static constexpr std::string_view kType = ".?AVtObject@@";
    enum Slot : uint32_t { kEntered, kLeaving, kDelete, kClassName, kFree, kCompareKey, kCompare, kAssign, kObjectSlots };

    addr table;

    void entered(List* list) { port::virtual_call<void>(this, kEntered, list); }
    void leaving(List* list) { port::virtual_call<void>(this, kLeaving, list); }
    void delete_this() { port::virtual_call<void>(this, kDelete, 1); }  // destructor, and the memory is given back
    const char* class_name() { return port::virtual_call<const char*>(this, kClassName); }
    void free() { port::virtual_call<void>(this, kFree); }              // gives everything back that the object holds
    int compare_key(const char* key) { return port::virtual_call<int>(this, kCompareKey, key); }
    int compare(Object* other) { return port::virtual_call<int>(this, kCompare, other); }
    bool assign(Object* other) { return port::virtual_call<bool>(this, kAssign, other); }

    struct Own {
        static const char* class_name(Object*);
        static int compare(Object*, void*) { return 0; }                // compare_key as well
        static bool assign(Object*, Object*) { return true; }
    };
};
static_assert(sizeof(Object) == 4);

struct ReferenceList;
struct XIIIObject : Object {
    static constexpr std::string_view kType = ".?AVXIIIObject@@";
    enum Slot : uint32_t {
        kDoAssign = kObjectSlots, kDoDeactivate, kDoFree, kDoAbortReferenceTo, kDoRegisterObject, kDoUnregisterObject, kDoPrepare, kDoLoadFrom, kDoSaveTo,
        kDoLoadPropertyFrom, kDoSavePropertyTo, kDereference, kOnAssign, kOnFree, kOnAbortReferenceTo, kOnRegisterObject, kOnPrepare, kOnLoadFrom, kOnSaveTo, kXIIIObjectSlots
    };

    port::Ptr<ReferenceList> references;          // both directions; exists only while there are any

    void dereference() { port::virtual_call<void>(this, kDereference); } // ends all references from and to this object
    void do_deactivate() { port::virtual_call<void>(this, kDoDeactivate); }
    void on_free() { port::virtual_call<void>(this, kOnFree); }
    void do_free() { port::virtual_call<void>(this, kDoFree); }
    bool do_assign(XIIIObject* other) { return port::virtual_call<bool>(this, kDoAssign, other); }
    bool on_assign(XIIIObject* other) { return port::virtual_call<bool>(this, kOnAssign, other); }
    void on_abort_reference_to(XIIIObject* other) { port::virtual_call<void>(this, kOnAbortReferenceTo, other); }
    void do_abort_reference_to(XIIIObject* other) { port::virtual_call<void>(this, kDoAbortReferenceTo, other); }
    bool load_property(XIIIStream* stream, const Property* property, void* value) { return port::virtual_call<bool>(this, kDoLoadPropertyFrom, stream, property, value); }
    bool save_property(XIIIStream* stream, const Property* property, const void* value) { return port::virtual_call<bool>(this, kDoSavePropertyTo, stream, property, value); }

    bool is_referenced() const;                   // another object refers to this one
    XIIIObject* refer_to(XIIIObject* target);     // null when that is not possible
    void end_reference_to(XIIIObject* target);
    bool register_object(XIIIObject* object);     // takes over a loaded object; one that is refused in the end is destroyed
    bool load_from(XIIIStream* stream);
    bool prepare(XIIIObject* object);
    bool save_to(XIIIStream* stream);

    struct Own {
        static bool assign(XIIIObject*, Object* other);
        static void free(XIIIObject*);
        static void do_free(XIIIObject* o) { o->dereference(); }
        static void dereference(XIIIObject*);
        static bool on_register_object(XIIIObject*, XIIIObject*, bool accepted) { return accepted; }
        static bool do_load_from(const Library&, XIIIObject*, XIIIStream*);
        static bool do_save_to(const Library&, XIIIObject*, XIIIStream*);
        static bool do_load_property(const Library&, XIIIObject*, XIIIStream*, const Property*, void* value);
        static bool do_save_property(const Library&, XIIIObject*, XIIIStream*, const Property*, const void* value);
    };
};
static_assert(sizeof(XIIIObject) == 8);
#pragma pack(pop)

Object* construct_object(const Library&, Object*);
void destruct_object(const Library&, Object*);     // all destructors of the library end here

XIIIObject* load_object(const Library&, XIIIStream* stream, XIIIObject* owner); // of any class; the stream says which
bool save_object(const Library&, XIIIObject* object, XIIIStream* stream, uint32_t version); // version 0: that of the class
} // namespace hgn::base
