#pragma once
// The class of an object, by the type information that the original compiler left in front of each virtual table.
#include "port/port.h"
#include <string_view>

namespace hgn::base {
using port::addr;
// Address of the object's part that belongs to the class `decorated` (".?AVtNode@@"), 0 when it has none. Null gives 0.
addr part_of_class(const void* object, std::string_view decorated);
addr readable_name(addr type_information);        // type_info::name of the original: "class tNode"; made once and kept
const char* class_name_of(const void* object);    // "tNode"
// Pointer to `Class`, or null when the object is of another class. `Class::kType` is the decorated name.
template <class Class> Class* object_cast(const void* object) { return guest::ptr<Class>(part_of_class(object, Class::kType)); }
} // namespace hgn::base
