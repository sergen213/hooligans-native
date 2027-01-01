#include "base/node.h"
#include "base/debug.h"
#include "base/stream.h"
#include <exception>
#include <iterator>

namespace hgn::base {
void XIIINode::unlink() { if (list) list->remove(this); }
void XIIINode::clear_fields() {
    previous.value = next.value = list.value = name.value = 0;
    flags = 0;
    data = 0;
    tag = id = 0;
}
bool XIIINode::handle_message(int32_t message, XIIINode* sender) {
    if (!sender) return false;
    const bool first = port::virtual_call<bool>(this, kDoMessage, message, sender);
    return port::virtual_call<bool>(this, kOnMessage, message, sender) || first;
}
bool XIIINode::Own::do_assign(XIIINode* node, XIIIObject* other) {
    auto* const source = object_cast<XIIINode>(other);
    if (!source) return false;
    node->unlink();
    set_text(&node->name, source->name.get());
    node->flags = source->flags;
    node->tag = source->tag;
    node->id = source->id;
    node->set_data(source->copy_data());
    return !source->name || node->name;
}
void XIIINode::Own::do_free(XIIINode* node) {
    node->unlink();
    node->do_unload();
    release(&node->name);
    XIIIObject::Own::do_free(node);
}
int XIIINode::Own::compare(XIIINode* node, Object* other) {
    const auto* const source = object_cast<XIIINode>(other);
    return source ? node->compare_key(source->name.get()) : -1;
}
addr XIIINode::Own::unload(XIIINode* node) {
    if (node->data) node->do_unload();
    return node->data;
}
XIIINode* XIIINode::Own::move_before(XIIINode* node, XIIINode* marker) { return node->list && node->list->move_before(marker, node) ? marker : nullptr; }
XIIINode* XIIINode::Own::move_after(XIIINode* node, XIIINode* marker) { return node->list && node->list->move_after(marker, node) ? marker : nullptr; }
void XIIINode::Own::move_to_first(XIIINode* node) { if (node->list) port::virtual_call<void>(node, kMoveBefore, node->list->first.get()); }
void XIIINode::Own::move_to_last(XIIINode* node) { if (node->list) port::virtual_call<void>(node, kMoveAfter, node->list->last.get()); }
namespace {
void move_to_list(XIIINode* node, port::Ptr<XIIINode> XIIIList::* end) {
    if (!node->list || !node->list->list) return;
    auto* const target = static_cast<XIIIList*>((node->list->list.get()->*end).get());
    if (!target) return;
    node->list->remove(node);
    target->append(node);
}
} // namespace
void XIIINode::Own::move_to_first_list(XIIINode* node) { move_to_list(node, &XIIIList::first); }
void XIIINode::Own::move_to_last_list(XIIINode* node) { move_to_list(node, &XIIIList::last); }
bool XIIINode::Own::send_message(XIIINode* node, int32_t message, XIIINode* receiver) { return (receiver ? receiver : node)->handle_message(message, node); }

void XIIINode::Own::debug_dump(XIIINode* node, bool only_missing) {
    if (!debug_mode() || (only_missing && (!node->name || node->data))) return;
    const auto neighbour = [](const char* what, const XIIINode* other) {
        debug(", {}={:08X}", what, guest::to_guest(other));
        if (other && other->name) debug(":{}", other->name.get());
    };
    debug("{}", only_missing ? "*** MISSING DATA" : "DUMP");
    debug(": {} (Object={:08X}", node->class_name(), guest::to_guest(node));
    port::virtual_call<void>(node, kDumpHead);
    debug(", Data={:08X}", node->data);
    if (node->name) debug(", Name={}", node->name.get());
    neighbour("Parent", node->list.get());
    neighbour("Previous", node->previous.get());
    neighbour("Next", node->next.get());
    debug(", Tag={}, ID={}, Flags={:X}", node->tag, node->id, node->flags);
    port::virtual_call<void>(node, kDumpFields);
    port::virtual_call<void>(node, kDumpTail);
    debug(")\n");
}

// ---- lists ---------------------------------------------------------------------------------------------
XIIINode* XIIIList::link(XIIINode* node, XIIINode* before, XIIINode* after) {
    node->previous.value = guest::to_guest(before);
    node->next.value = guest::to_guest(after);
    node->list.value = guest::to_guest(this);
    (before ? before->next : first).value = guest::to_guest(node);
    (after ? after->previous : last).value = guest::to_guest(node);
    ++count;
    port::virtual_call<void>(this, kDoAttach, node);
    port::virtual_call<void>(this, kOnAttach, node);
    return node;
}
XIIINode* XIIIList::append(XIIINode* node) { return node && !node->list ? link(node, last.get(), nullptr) : node; }
XIIINode* XIIIList::insert_before(XIIINode* marker, XIIINode* node) {
    if (!node || node->list) return nullptr;
    if (marker && marker->list.get() == this) return link(node, marker->previous.get(), marker);
    return count ? nullptr : append(node);
}
XIIINode* XIIIList::insert_after(XIIINode* marker, XIIINode* node) {
    if (!node || node->list) return nullptr;
    if (marker && marker->list.get() == this) return link(node, marker, marker->next.get());
    return count ? nullptr : append(node);
}
XIIINode* XIIIList::move_before(XIIINode* marker, XIIINode* node) {
    if (!has(node) || !has(marker)) return nullptr;
    return marker == node ? node : insert_before(marker, remove(node));
}
XIIINode* XIIIList::move_after(XIIINode* marker, XIIINode* node) {
    if (!has(node) || !has(marker)) return nullptr;
    return marker == node ? node : insert_after(marker, remove(node));
}
XIIINode* XIIIList::remove(XIIINode* node) {
    if (!has(node)) return nullptr;
    port::virtual_call<void>(this, kDoDetach, node);
    port::virtual_call<void>(this, kOnDetach, node);
    const port::Ptr<XIIINode> before = node->previous, after = node->next;
    node->previous.value = node->next.value = node->list.value = 0;
    if (before) before->next = after;
    if (after) after->previous = before;
    if (first.get() == node) first = after;
    if (last.get() == node) last = before;
    --count;
    return node;
}
XIIINode* XIIIList::at(int32_t index) const {
    if (index < 0 || index >= count) return nullptr;
    if (index < count / 2) {
        XIIINode* node = first.get();
        while (node && index-- > 0) node = node->next.get();
        return node;
    }
    XIIINode* node = last.get();
    for (int32_t back = count - 1 - index; node && back > 0; --back) node = node->previous.get();
    return node;
}
int32_t XIIIList::index_of(const XIIINode* node) const {
    int32_t i = 0;
    for (const XIIINode* p = first.get(); node && p; p = p->next.get(), ++i) if (p == node) return i;
    return -1;
}
void XIIIList::clear() {
    port::virtual_call<void>(this, kOnClear);
    port::virtual_call<void>(this, kDoClear);
    while (last) destroy_object(last.get());
}
ListPopulation::ListPopulation(XIIIList* list) noexcept : list_(list), exceptions_(std::uncaught_exceptions()) {}
ListPopulation::~ListPopulation() noexcept {
    if (std::uncaught_exceptions() > exceptions_) list_->report_population_failure(step);
}
void XIIIList::report_population_failure(int32_t step) {
    static constexpr const char* stages[] = {
        "unknown step", "clearing children", "applying parameters", "building children",
        "notifying population", "preparing activation", "notifying activation", "activating children"
    };
    debug("List population failed: ");
    debug("{}", stages[uint32_t(step) < std::size(stages) ? step : 0]);
    // The virtual lookup runs even if the debug file is disabled.
    const char* const type = class_name();
    debug(" [{:08X}:{}]\n", guest::to_guest(this), type);
}
void XIIIList::begin_population(int32_t* step) {
    *step = 1;
    clear();
    *step = 2;
}
void XIIIList::populate_nodes(int32_t* step) {
    *step = 3;
    port::virtual_call<void>(this, kDoPopulate);
    *step = 4;
    port::virtual_call<void>(this, kOnPopulate);
}
void XIIIList::activate_nodes(int32_t* step) {
    *step = 6;
    port::virtual_call<void>(this, kOnActivate);
    *step = 7;
    port::virtual_call<void>(this, kDoActivate);
}
void XIIIList::populate() {
    ListPopulation population(this);
    population.begin();
    population.finish();
}
XIIINode* XIIIList::add_loaded(const char* text) {
    XIIINode* const node = add_named(text);
    if (!node || node->data) return node;
    node->load();
    if (node->data) return node;
    destroy_object(node);
    return nullptr;
}
void XIIIList::load_all() {
    for (XIIINode* n = first.get(); n; n = n->next.get()) if (n->name && !n->data) n->load();
}
void XIIIList::unload_all() {
    for (XIIINode* n = last.get(); n; n = n->previous.get()) if (n->name) n->do_unload();
}
void XIIIList::raise_tags() { for (XIIINode* n = first.get(); n; n = n->next.get()) n->set_tag(n->tag + 1); }
void XIIIList::lower_tags() { for (XIIINode* n = first.get(); n; n = n->next.get()) n->set_tag(n->tag - 1); }
void XIIIList::destroy_tagged() {
    for (XIIINode *n = last.get(), *before; n; n = before) {
        before = n->previous.get();
        if (n->tag) destroy_object(n);
    }
}

bool XIIIList::Own::do_assign(XIIIList* list, XIIIObject* other) {
    list->clear();
    // The original calls assign() instead of the base's do_assign() and with it itself, until the stack is full. Nothing copies a list.
    if (!XIIINode::Own::do_assign(list, other)) return false;
    const auto* const source = object_cast<XIIIList>(other);
    if (!source) return false;
    for (XIIINode* from = source->first.get(); from; from = from->next.get()) {
        XIIINode* const node = list->create_node();
        if (!node) { list->clear(); return false; }
        node->assign(from);
        list->append(node);
    }
    return true;
}
bool XIIIList::Own::do_register_object(XIIIList* list, XIIIObject* object) {
    return list->append(object_cast<XIIINode>(object)) != nullptr;
}
void XIIIList::Own::do_unregister_object(XIIIList* list, XIIIObject* object) { list->remove(object_cast<XIIINode>(object)); }
void XIIIList::Own::dereference(XIIIList* list) {
    for (XIIINode* n = list->last.get(); n; n = n->previous.get()) n->dereference();
    XIIIObject::Own::dereference(list);
}
void XIIIList::Own::dump_fields(XIIIList* list) {
    const auto end = [](const char* what, const XIIINode* node) {
        debug(", {}={:08X}", what, guest::to_guest(node));
        if (node && node->name) debug(":{}", node->name.get());
    };
    debug(", Count={}", list->count);
    end("First", list->first.get());
    end("Last", list->last.get());
    debug(", Unique={}", list->flags & kUnique);
}
void XIIIList::Own::debug_dump(XIIIList* list, bool only_missing) {
    if (!debug_mode()) return;
    XIIINode::Own::debug_dump(list, only_missing);
    for (XIIINode* n = list->first.get(); n; n = n->next.get()) n->debug_dump(only_missing);
}
bool XIIIList::Own::load_nodes(const Library& library, XIIIList* list, XIIIStream* stream) {
    port::Temporary<int32_t> count;
    if (!stream->read_integer(&*count) || *count < 0) return false;
    for (int32_t left = *count; left > 0; --left) if (!load_object(library, stream, list)) return false;
    return true;
}
bool XIIIList::Own::save_nodes(const Library& library, XIIIList* list, XIIIStream* stream) {
    if (!stream->write_integer(uint32_t(list->count))) return false;
    for (XIIINode* n = list->first.get(); n; n = n->next.get()) if (!save_object(library, n, stream, 0)) return false;
    return true;
}
bool XIIIList::Own::set_unique(XIIIList* list, bool unique) {
    if (list->flags & kUnique) return true;
    if (unique) list->flags |= kUnique;
    return unique;
}
template <class Matches> XIIINode* XIIIList::find(Matches matches) const {
    XIIINode* node = first.get();
    while (node && !matches(node)) node = node->next.get();
    return node;
}
XIIINode* XIIIList::Own::find_name(XIIIList* list, const char* text) {
    return text ? list->find([&](XIIINode* n) { return n->compare_key(text) == 0; }) : nullptr;
}
XIIINode* XIIIList::Own::find_data(XIIIList* list, addr data) { return list->find([&](const XIIINode* n) { return n->data == data; }); }
XIIINode* XIIIList::Own::find_id(XIIIList* list, int32_t id) { return list->find([&](const XIIINode* n) { return n->id == id; }); }
XIIINode* XIIIList::Own::create_node(const Library& library, XIIIList*) {
    const auto node = guest::ptr<XIIINode>(allocate(sizeof(XIIINode)));
    return node ? construct_xiii_node(library, node) : nullptr;
}
XIIINode* XIIIList::Own::create_named(XIIIList* list, const char* text) {
    XIIINode* const node = text ? list->create_node() : nullptr;
    if (!node || node->set_name(text)) return node;
    destroy_object(node);
    return nullptr;
}
XIIINode* XIIIList::Own::add_named(XIIIList* list, const char* text) {
    if (list->flags & kUnique) if (XIIINode* const known = list->find_name(text)) return known;
    return list->append(list->create_named(text));
}

XIIIObject* construct_xiii_object(const Library& library, XIIIObject* object) {
    object->table = library.at(library.xiii_object);
    object->references.value = 0;
    return object;
}
XIIINode* construct_xiii_node(const Library& library, XIIINode* node) {
    construct_xiii_object(library, node);
    node->table = library.at(library.xiii_node);
    node->clear_fields();
    return node;
}
XIIIList* construct_xiii_list(const Library& library, XIIIList* list) {
    construct_xiii_node(library, list);
    list->table = library.at(library.xiii_list);
    list->count = 0;
    list->first.value = list->last.value = 0;
    return list;
}
} // namespace hgn::base
