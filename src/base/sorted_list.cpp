#include "base/sorted_list.h"

namespace hgn::base {
bool XIIISortedList::find_place(const char* text, int32_t* place) const {
    const Array& a = index->array;
    port::Temporary<int32_t> at;
    const bool found = a.find_sorted(&Array::compare_key, text, a.data.get(), a.count, 4, &*at);
    *place = *at;
    return found;
}
void XIIISortedList::enter(XIIINode* node) {
    Array& a = index->array;
    port::Temporary<addr> wanted;
    *wanted = guest::to_guest(node);
    port::Temporary<int32_t> at;
    if (a.find_sorted(&Array::compare, &*wanted, a.data.get(), a.count, 4, &*at) && flags & kUnique) return;
    a.insert(*at, 1, 4);
    index->items()[*at].value = guest::to_guest(node);
}
XIIINode* XIIISortedList::add_at(int32_t place, XIIINode* node) {
    flags |= kIndexLater;
    append(node);
    flags &= ~kIndexLater;
    if (!node) return nullptr;
    if (place >= 0 && place < index->array.count + 1) {
        index->array.insert(place, 1, 4);
        index->items()[place].value = guest::to_guest(node);
    }
    if (index->array.count) return node;
    destroy_object(node); // no memory for the index
    return nullptr;
}
void XIIISortedList::Own::do_free(XIIISortedList* list) {
    destroy_object(list->index.get());
    list->index.value = 0;
    XIIINode::Own::do_free(list);
}
bool XIIISortedList::Own::do_prepare(XIIISortedList* list, XIIIObject* object) {
    auto* const node = object_cast<XIIINode>(object);
    if (!node || node->list.get() != list) return false;
    list->enter(node);
    return true;
}
void XIIISortedList::Own::do_attach(XIIISortedList* list, XIIINode* node) {
    if (!(list->flags & kIndexLater) && node->name) list->enter(node);
}
void XIIISortedList::Own::do_detach(XIIISortedList* list, XIIINode* node) {
    if (!node->name) return;
    Array& a = list->index->array;
    int32_t place = -1;
    for (int32_t i = 0; a.data && i < a.count && place < 0; ++i) if (list->index->items()[i].get() == node) place = i;
    a.remove(place, 1, 4);
}
XIIINode* XIIISortedList::Own::find_name(XIIISortedList* list, const char* text) {
    int32_t place;
    return text && list->find_place(text, &place) && place >= 0 ? static_cast<XIIINode*>(list->index->items()[place].get()) : nullptr;
}
XIIINode* XIIISortedList::Own::add_named(XIIISortedList* list, const char* text) {
    if (!text) return nullptr;
    int32_t place;
    if (list->find_place(text, &place) && list->flags & kUnique) return static_cast<XIIINode*>(list->index->items()[place].get());
    return list->add_at(place, list->create_named(text));
}

XIIISortedList* construct_sorted_list(const Library& library, XIIISortedList* list) {
    construct_xiii_list(library, list);
    list->table = library.at(library.sorted_list);
    const auto index = guest::ptr<XIIIObjects>(allocate(sizeof(XIIIObjects)));
    list->index.value = index ? guest::to_guest(construct_objects(library, index, false)) : 0;
    return list;
}
XIIISortedList* create_sorted_list(const Library& library) {
    const auto list = guest::ptr<XIIISortedList>(allocate(sizeof(XIIISortedList)));
    return list ? construct_sorted_list(library, list) : nullptr;
}
} // namespace hgn::base
