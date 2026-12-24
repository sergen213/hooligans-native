#include "base/list.h"

namespace hgn::base {
void Node::unlink() { if (list) list->remove(this); }
bool Node::Own::assign(Node* node, Object* other) {
    if (!object_cast<Node>(other)) return false;
    node->unlink();
    return true;
}

Node* List::link(Node* node, Node* before, Node* after) {
    node->previous.value = guest::to_guest(before);
    node->next.value = guest::to_guest(after);
    node->list.value = guest::to_guest(this);
    (before ? before->next : first).value = guest::to_guest(node);
    (after ? after->previous : last).value = guest::to_guest(node);
    ++count;
    port::virtual_call<void>(this, kNodeEntered, node);
    node->entered(this);
    return node;
}
Node* List::append(Node* node) { return can_take(node) ? link(node, last.get(), nullptr) : node; }
Node* List::insert_before(Node* marker, Node* node) {
    if (!can_take(node)) return nullptr;
    if (!marker) return count ? nullptr : append(node);
    return marker->list.get() == this ? link(node, marker->previous.get(), marker) : nullptr;
}
Node* List::insert_after(Node* marker, Node* node) {
    if (!can_take(node)) return nullptr;
    if (!marker) return count ? nullptr : append(node);
    return marker->list.get() == this ? link(node, marker, marker->next.get()) : nullptr;
}
Node* List::move_before(Node* marker, Node* node) { return node && marker != node ? insert_before(marker, remove(node)) : nullptr; }
Node* List::move_after(Node* marker, Node* node) { return node && marker != node ? insert_after(marker, remove(node)) : nullptr; }
Node* List::remove(Node* node) {
    if (!node || node->list.get() != this) return nullptr;
    node->leaving(this);
    port::virtual_call<void>(this, kNodeLeaving, node);
    const port::Ptr<Node> before = node->previous, after = node->next;
    node->clear_links();
    if (before) before->next = after;
    if (after) after->previous = before;
    if (first.get() == node) first = after;
    if (last.get() == node) last = before;
    --count;
    return node;
}
Node* List::at(int32_t index) const {
    if (index < 0 || index >= count) return nullptr;
    Node* node = first.get();
    while (node && index-- > 0) node = node->next.get();
    return node;
}
bool List::Own::assign(List* list, Object* other) {
    list->clear();
    if (!Node::Own::assign(list, other)) return false;
    const List* const source = object_cast<List>(other);
    if (!source) return false;
    for (Node* from = source->first.get(); from; from = from->next.get()) {
        Node* const node = list->create_node();
        if (!node) { list->clear(); return false; }
        node->assign(from);
        list->append(node);
    }
    return true;
}
void List::Own::free(List* list) { list->clear(); list->unlink(); }
void List::Own::clear(List* list) { while (list->last) destroy_object(list->last.get()); }

Object* construct_object(const Library& library, Object* object) { object->table = library.at(library.object); return object; }
void destruct_object(const Library& library, Object* object) { object->table = library.at(library.object); }
Node* construct_node(const Library& library, Node* node) {
    node->table = library.at(library.node);
    node->clear_links();
    return node;
}
List* construct_list(const Library& library, List* list) {
    construct_node(library, list);
    list->table = library.at(library.list);
    list->first.value = list->last.value = 0;
    list->count = 0;
    return list;
}
DataNode* construct_data_node(const Library& library, DataNode* node) {
    construct_node(library, node);
    node->table = library.at(library.data_node ? library.data_node : library.text_node);
    node->data = 0;
    return node;
}
List* construct_data_list(const Library& library, List* list) {
    construct_list(library, list);
    list->table = library.at(library.data_list ? library.data_list : library.text_list);
    return list;
}
Node* List::Own::create_node(const Library& library, List*) {
    const auto node = guest::ptr<Node>(allocate(sizeof(Node)));
    return node ? construct_node(library, node) : nullptr;
}

bool TextNode::Own::assign(TextNode* node, Object* other) {
    if (!Node::Own::assign(node, other)) return false;
    const TextNode* const source = object_cast<TextNode>(other);
    if (!source) return false;
    base::set_text(&node->text, source->text.get());
    return true;
}
void TextNode::Own::free(TextNode* node) { release(&node->text); node->unlink(); }
int TextNode::Own::compare(TextNode* node, Object* other) {
    const TextNode* const source = object_cast<TextNode>(other);
    return source ? node->compare_key(source->text.get()) : -1;
}

ReferenceNode* ReferenceList::add(XIIIObject* object, bool from_there) {
    auto* const node = static_cast<ReferenceNode*>(append(create_node()));
    if (!node) return nullptr;
    node->object.value = guest::to_guest(object);
    node->incoming = from_there;
    incoming += from_there;
    return node;
}
bool ReferenceList::remove(XIIIObject* object, bool from_there) {
    for (auto* node = static_cast<ReferenceNode*>(last.get()); node; node = static_cast<ReferenceNode*>(node->previous.get())) {
        if (node->object.get() != object || node->incoming != from_there) continue;
        incoming -= node->incoming;
        destroy_object(node);
        return true;
    }
    return false;
}
Node* ReferenceList::Own::create_node(const Library& library, ReferenceList*) {
    const auto node = guest::ptr<ReferenceNode>(allocate(sizeof(ReferenceNode)));
    if (!node) return nullptr;
    construct_node(library, node);
    node->table = library.at(library.reference_node);
    node->object.value = 0;
    node->incoming = false;
    return node;
}
} // namespace hgn::base
