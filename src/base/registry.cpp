#include "base/registry.h"

namespace hgn::base {
namespace {
port::Ptr<Class>& first_class(const Library& library) { return guest::ref<port::Ptr<Class>>(library.at(library.first_class)); }
port::Ptr<Property>& last_property(const Library& library) { return guest::ref<port::Ptr<Property>>(library.at(library.last_property)); }
} // namespace

Class* construct_class(const Library& library, Class* c) {
    c->table = library.at(library.class_base);
    c->version = 0x1040000;
    c->name.value = c->base_name.value = c->first_property.value = 0;
    c->next = first_class(library);
    first_class(library).value = guest::to_guest(c);
    last_property(library).value = 0;
    return c;
}
Property* construct_property(const Library& library, Property* p) {
    p->table = library.at(library.property_base);
    p->since = 0x1070800;
    p->type = PropertyType::Object;
    p->type_name.value = p->name.value = 0;
    if (Class* const c = first_class(library).get(); c && !c->first_property) c->first_property.value = guest::to_guest(p);
    if (Property* const last = last_property(library).get()) last->next.value = guest::to_guest(p);
    p->next.value = 0;
    last_property(library).value = guest::to_guest(p);
    return p;
}
Class* find_class(const Library& library, const char* name) {
    if (!name) return nullptr;
    Class* c = first_class(library).get();
    while (c && std::strcmp(c->name.get(), name) != 0) c = c->next.get();
    return c;
}
} // namespace hgn::base
