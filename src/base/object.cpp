#include "base/object.h"
#include "base/debug.h"
#include "base/list.h"
#include "base/node.h"
#include "base/registry.h"
#include "base/stream.h"

namespace hgn::base {
void destroy_object(Object* object) {
    if (!object) return;
    object->free();
    object->delete_this();
}
const char* Object::Own::class_name(Object* object) { return class_name_of(object); }

bool XIIIObject::is_referenced() const { return references && references->incoming > 0; }
namespace {
ReferenceList* references_of(XIIIObject* object) {
    if (!object->references) {
        const auto list = guest::ptr<ReferenceList>(allocate(sizeof(ReferenceList)));
        if (list) {
            construct_list(kProgram, list);
            list->table = kProgram.at(kProgram.reference_list);
            list->incoming = 0;
        }
        object->references.value = guest::to_guest(list);
    }
    return object->references.get();
}
void drop_reference(XIIIObject* object, XIIIObject* other, bool incoming) {
    if (!object->references || !object->references->remove(other, incoming) || object->references->count) return;
    destroy_object(object->references.get());
    object->references.value = 0;
}
} // namespace
XIIIObject* XIIIObject::refer_to(XIIIObject* target) {
    if (!target) return nullptr;
    ReferenceList* const mine = references_of(this);
    ReferenceNode* const node = mine ? mine->add(target, false) : nullptr;
    if (!node) return nullptr;
    ReferenceList* const theirs = references_of(target);
    if (theirs && theirs->add(this, true)) return target;
    destroy_object(node);
    return nullptr;
}
void XIIIObject::end_reference_to(XIIIObject* target) {
    if (!target) return;
    drop_reference(target, this, true);
    drop_reference(this, target, false);
}
void XIIIObject::Own::dereference(XIIIObject* object) {
    if (!object->references) return;
    while (object->references && object->references->last) {
        auto* const node = static_cast<ReferenceNode*>(object->references->last.get());
        XIIIObject* const other = node->object.get();
        if (node->incoming) {
            other->on_abort_reference_to(object);
            other->do_abort_reference_to(object);
            drop_reference(other, object, false);
        } else {
            drop_reference(other, object, true);
            object->on_abort_reference_to(other);
            object->do_abort_reference_to(other);
        }
        destroy_object(node);
    }
    destroy_object(object->references.get());
    object->references.value = 0;
}

bool XIIIObject::Own::assign(XIIIObject* object, Object* other) {
    auto* const source = object_cast<XIIIObject>(other);
    return source && object->do_assign(source) && object->on_assign(source);
}
void XIIIObject::Own::free(XIIIObject* object) {
    object->do_deactivate();
    object->on_free();
    object->do_free();
}
bool XIIIObject::register_object(XIIIObject* object) {
    const bool taken = port::virtual_call<bool>(this, kDoRegisterObject, object);
    if (port::virtual_call<bool>(this, kOnRegisterObject, object, taken)) return true;
    if (!taken) return false;
    port::virtual_call<void>(this, kDoUnregisterObject, object);
    destroy_object(object);
    return false;
}
bool XIIIObject::load_from(XIIIStream* stream) { return port::virtual_call<bool>(this, kDoLoadFrom, stream) && port::virtual_call<bool>(this, kOnLoadFrom, stream); }
bool XIIIObject::prepare(XIIIObject* object) { return port::virtual_call<bool>(this, kDoPrepare, object) && port::virtual_call<bool>(this, kOnPrepare, object); }
bool XIIIObject::save_to(XIIIStream* stream) { return port::virtual_call<bool>(this, kDoSaveTo, stream) && port::virtual_call<bool>(this, kOnSaveTo, stream); }

namespace {
template <class Use> bool for_each_property(const Library& library, XIIIObject* object, Use use) { // those of the base classes first
    XIIIList* const classes = class_and_bases(library, object->class_name());
    bool good = true;
    for (XIIINode* node = classes ? classes->last.get() : nullptr; good && node; node = node->previous.get())
        for (Property* p = guest::ptr<Class>(node->data)->first_property.get(); good && p; p = p->next.get()) good = use(p);
    destroy_object(classes);
    return good;
}
} // namespace
bool XIIIObject::Own::do_load_from(const Library& library, XIIIObject* object, XIIIStream* stream) {
    return for_each_property(library, object, [&](Property* p) { return p->load(stream, object); });
}
bool XIIIObject::Own::do_save_to(const Library& library, XIIIObject* object, XIIIStream* stream) {
    return for_each_property(library, object, [&](Property* p) { return p->save(stream, object); });
}
XIIIList* class_and_bases(const Library& library, const char* name) {
    if (!name) return nullptr;
    const auto list = guest::ptr<XIIIList>(allocate(sizeof(XIIIList)));
    if (!list) return nullptr;
    construct_xiii_list(library, list);
    for (Class* c = find_class(library, name); c; c = find_class(library, c->base_name.get())) {
        XIIINode* const node = list->create_node();
        if (!node || !node->set_name(c->name.get())) { destroy_object(list); return nullptr; }
        node->set_data(guest::to_guest(c));
        list->append(node);
    }
    return list;
}

XIIIObject* load_object(const Library& library, XIIIStream* stream, XIIIObject* owner) {
    const uint32_t version = stream->version;
    if (!stream->read_header()) { debug("LoadObject() Not a XIIIObject stream (Stream={:08X})\n", guest::to_guest(stream)); return nullptr; }
    port::Temporary<port::Ptr<char>> name;
    if (!stream->read_text(&*name)) {
        debug("LoadObject() Cannot read the object name (Stream={:08X})\n", guest::to_guest(stream));
        stream->set_version(version);
        return nullptr;
    }
    Class* const c = find_class(library, name->get());
    XIIIObject* object = c ? c->create() : nullptr;
    if (object && owner && !owner->register_object(object)) object = nullptr;
    const char* complaint = nullptr;
    if (!object) complaint = "Invalid object name";
    else if (!object->load_from(stream) || (owner && !owner->prepare(object))) {
        destroy_object(object);
        object = nullptr;
        complaint = "Cannot load the object from the stream";
    }
    if (complaint) debug("LoadObject() {} (Name={}, Stream={:08X})\n", complaint, *name ? name->get() : "(null)", guest::to_guest(stream));
    release(&*name);
    stream->set_version(version);
    return object;
}
bool save_object(const Library& library, XIIIObject* object, XIIIStream* stream, uint32_t version) {
    const auto complain = [&](const char* what) {
        debug("XIIIObject::SaveObject() {} (Object={}, Stream={:08X})\n", what, name_of(object), guest::to_guest(stream));
        return false;
    };
    Class* const c = find_class(library, object->class_name());
    if (!c) return complain("Cannot save an unregistered object");
    const uint32_t before = stream->version;
    if (!stream->write_header(version ? version : c->version)) return complain("Cannot write the version");
    const bool named = stream->write_text(c->name.get());
    const bool good = named && object->save_to(stream);
    if (!good) complain(named ? "Cannot save the object to the stream" : "Cannot write the object name");
    stream->set_version(before);
    return good;
}
} // namespace hgn::base
