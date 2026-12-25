#include "ui/body.h"
#include "ui/tables.h"

namespace hgn::ui {
namespace body {
Body* construct(Body* b) {
    construct_xiii_list(kProgram, b);
    use_table(b, tables::kBody);
    b->owner.value = 0;
    return b;
}
void do_clear(Body* b) {
    for (XIIINode* node = b->last.get(); node; node = node->previous.get()) {
        auto* const part = guest::ptr<XIIISprite>(node->data);
        if (!part) continue;
        part->member_of.value = 0;
        b->end_reference_to(part);
        destroy_object(part);
        node->set_data(0);
    }
}
void do_abort_reference_to(XIIIList* list, XIIIObject* object) { destroy_object(list->find_data(guest::to_guest(object))); }
XIIINode* attach(Body* b, XIIISprite* part) {
    if (!part || part->member_of || part == b->owner.get()) return nullptr;
    if (XIIINode* const node = b->find_data(guest::to_guest(part))) return node;
    XIIINode* const node = b->create_node();
    if (b->append(node)) {
        part->member_of.value = guest::to_guest(b);
        node->set_data(guest::to_guest(part));
        b->refer_to(part);
    }
    return node;
}
void detach(Body* b, XIIISprite* part) {
    XIIINode* const node = part ? b->find_data(guest::to_guest(part)) : nullptr;
    if (!node) return;
    part->member_of.value = 0;
    b->end_reference_to(part);
    destroy_object(node);
}
XIIINode* construct_part(XIIINode* node) {
    construct_xiii_node(kProgram, node);
    use_table(node, tables::kPart);
    return node;
}
} // namespace body

namespace organization {
XIIIList* construct(XIIIList* list) {
    construct_xiii_list(kProgram, list);
    use_table(list, tables::kOrganization);
    return list;
}
void do_clear(XIIIList* list) { for (XIIINode* node = list->first.get(); node; node = node->next.get()) list->end_reference_to(guest::ptr<XIIIObject>(node->data)); }
XIIINode* add(XIIIList* list, XIIIObject* object) {
    if (!object || list->find_data(guest::to_guest(object))) return nullptr;
    XIIINode* const node = list->create_node();
    if (!node) return nullptr;
    list->append(node);
    node->set_data(guest::to_guest(object));
    list->refer_to(object);
    return node;
}
XIIINode* construct_member(XIIINode* node) {
    construct_xiii_node(kProgram, node);
    use_table(node, tables::kMember);
    return node;
}
addr set_data(XIIINode* node, addr object) {
    if (node->data) return 0;
    XIIINode::Own::set_data(node, object);
    return object;
}
} // namespace organization
} // namespace hgn::ui
