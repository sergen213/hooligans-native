#pragma once
// The classes that a file can contain, and their properties. Each module has a registry of its own, filled before the program starts.
#include "base/library.h"

namespace hgn::base {
struct XIIIObject;
struct XIIIStream;

enum class PropertyType : uint32_t {              // how the value is stored in a file; numbers have the high byte first
    Object = 0, Bool, Text, Mark, Byte, Short, Integer, Integer64,
    Single, Double,                               // low byte first
    String, Block, UnsignedByte, UnsignedShort, Set,
    Pointer,                                      // never stored: only the name is known
    FourBytes                                     // as in memory
};

struct Property {
    addr table;
    uint32_t since;                               // files with a lower version do not contain the property
    PropertyType type;                            // the lowest byte counts
    port::Ptr<const char> type_name, name;
    port::Ptr<Property> next;                     // of the same class

    bool load(XIIIStream* stream, XIIIObject* object) { return port::virtual_call<bool>(this, 0, stream, object); }
    bool save(XIIIStream* stream, XIIIObject* object) { return port::virtual_call<bool>(this, 1, stream, object); }
};
static_assert(sizeof(Property) == 24);

struct Class {
    addr table;
    uint32_t version;                             // of the file that an object of this class is saved to
    port::Ptr<const char> name, base_name;
    port::Ptr<Class> next;                        // registered before this one
    port::Ptr<Property> first_property;

    XIIIObject* create() { return port::virtual_call<XIIIObject*>(this, 0); }
};
static_assert(sizeof(Class) == 24);

Class* construct_class(const Library&, Class*);   // and puts it in front of the registry
Property* construct_property(const Library&, Property*); // and adds it to the class that was registered last
Class* find_class(const Library&, const char* name); // null when nobody registered the name
} // namespace hgn::base
