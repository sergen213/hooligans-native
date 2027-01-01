#include "base/objects.h"
#include "base/stream.h"

namespace hgn::base {
namespace {
constexpr int32_t kGrowth = 16;
}
XIIIObjects* construct_objects(const Library& library, XIIIObjects* object, bool owns) {
    construct_xiii_object(library, object);
    object->table = library.at(library.xiii_objects);
    Array& a = object->array;
    a.destroy = owns ? library.at(library.destroy_object_element) : 0;
    a.compare = library.at(library.compare_object_elements);
    a.compare_key = library.at(library.compare_key_with_object);
    a.data.value = 0;
    a.capacity = a.count = 0;
    a.step = kGrowth;
    return object;
}
void destruct_objects(const Library& library, XIIIObjects* object) {
    object->table = library.at(library.xiii_objects); // visible to the element destructors
    object->array.reserve(0, 4);
    destruct_object(library, object);
}
bool XIIIObjects::Own::assign(XIIIObjects* object, Object* other) {
    const auto* const source = object_cast<XIIIObjects>(other);
    if (!source) return false;
    if (object->array.reserve(source->array.count, 4)) std::memmove(object->array.data.get(), source->array.data.get(), size_t(source->array.count) * 4);
    object->array.step = source->array.step > 1 ? source->array.step : kGrowth;
    XIIIObject::Own::assign(object, other);
    return true;
}
bool XIIIObjects::Own::do_register_object(XIIIObjects* object, XIIIObject* added) {
    if (object->array.resize(object->array.count + 1, 4)) object->items()[object->array.count - 1].value = guest::to_guest(added);
    return true;
}
bool XIIIObjects::Own::do_unregister_object(XIIIObjects* object, XIIIObject* removed) {
    const Array& a = object->array;
    int32_t i = a.data ? 0 : a.count;
    while (i < a.count && object->items()[i].get() != removed) ++i;
    return i < a.count && object->array.remove(i, 1, 4);
}
bool XIIIObjects::Own::load_growth(XIIIObjects* object, XIIIStream* stream) {
    port::Temporary<int32_t> value;
    if (!stream->read_integer(&*value) || *value < 0) return false;
    object->array.step = *value > 1 ? *value : kGrowth;
    return object->array.step == *value;
}
bool XIIIObjects::Own::save_growth(XIIIObjects* object, XIIIStream* stream) { return stream->write_integer(uint32_t(object->array.step)); }

// Number of places, number of objects, the objects, then their places from the last to the first.
bool XIIIObjects::Own::load_objects(const Library& library, XIIIObjects* object, XIIIStream* stream) {
    port::Temporary<int32_t> places, value;
    if (!stream->read_integer(&*places) || *places < 0 || !stream->read_integer(&*value) || *value < 0) return false;
    const int32_t n = *value;
    for (int32_t i = 0; i < n; ++i) if (!load_object(library, stream, object)) return false;
    object->array.reserve(*places, 4);
    for (int32_t i = n - 1; i >= 0; --i) {
        if (!stream->read_integer(&*value)) return false;
        if (*value == i) continue;
        object->items()[*value] = object->items()[i];
        object->items()[i].value = 0;
    }
    return true;
}
bool XIIIObjects::Own::save_objects(const Library& library, XIIIObjects* object, XIIIStream* stream) {
    const Array& a = object->array;
    if (!stream->write_integer(uint32_t(a.count))) return false;
    uint32_t n = 0;
    for (int32_t i = 0; i < a.count; ++i) n += bool(object->items()[i]);
    if (!stream->write_integer(n)) return false;
    for (int32_t i = 0; i < a.count; ++i)
        if (XIIIObject* const item = object->items()[i].get(); item && !save_object(library, item, stream, 0)) return false;
    for (int32_t i = a.count - 1; i >= 0; --i)
        if (object->items()[i] && !stream->write_integer(uint32_t(i))) return false;
    return true;
}
} // namespace hgn::base
