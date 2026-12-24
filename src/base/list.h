#pragma once
// tList and tNode: a double linked list that owns its nodes, and the small lists built on it.
#include "base/object.h"

namespace hgn::base {
#pragma pack(push, 1)
struct Node : Object {                            // tNode
    static constexpr std::string_view kType = ".?AVtNode@@";
    port::Ptr<Node> previous, next;
    port::Ptr<List> list;

    void unlink();                                // takes the node out of its list
    void clear_links() { previous.value = next.value = list.value = 0; }

    struct Own {
        static bool assign(Node*, Object* other);
        static void free(Node* n) { n->unlink(); }
    };
};
static_assert(sizeof(Node) == 16);

struct List : Node {                              // tList
    static constexpr std::string_view kType = ".?AVtList@@";
    enum Slot : uint32_t { kNodeEntered = kObjectSlots, kNodeLeaving, kClear, kCreateNode, kListSlots };

    port::Ptr<Node> first, last;
    int32_t count;

    void clear() { port::virtual_call<void>(this, kClear); }
    Node* create_node() { return port::virtual_call<Node*>(this, kCreateNode); }

    Node* append(Node* node);                     // returns the node in every case, even when it stays where it is
    Node* insert_before(Node* marker, Node* node); // without marker only into an empty list; null when refused
    Node* insert_after(Node* marker, Node* node);
    Node* move_before(Node* marker, Node* node);
    Node* move_after(Node* marker, Node* node);
    Node* remove(Node* node);                     // the node is not destroyed; null when it is not in this list
    Node* at(int32_t index) const;

    struct Own {
        static bool assign(List*, Object* other); // copies all nodes
        static void free(List*);
        static void clear(List*);
        static Node* create_node(const Library&, List*);
    };

private:
    bool can_take(const Node* node) const { return node && !node->list; }
    Node* link(Node* node, Node* before, Node* after);
};
static_assert(sizeof(List) == 28);

struct DataNode : Node {                          // tDataNode
    addr data;
    struct Own { static void set_data(DataNode* n, addr data) { n->data = data; } };
};
static_assert(sizeof(DataNode) == 20);

struct TextNode : Node {                          // tStrNode
    static constexpr std::string_view kType = ".?AVtStrNode@@";
    port::Ptr<char> text;
    struct Own {
        static bool assign(TextNode*, Object* other);
        static void free(TextNode*);
        static int compare_key(TextNode* n, const char* key) { return compare_text(n->text.get(), key); }
        static int compare(TextNode*, Object* other); // -1 when the other one has no text
        static addr set_text(TextNode* n, const char* text) { return base::set_text(&n->text, text); }
    };
};
static_assert(sizeof(TextNode) == 20);

struct ReferenceNode : Node {                     // tReferenceNode
    port::Ptr<XIIIObject> object;
    bool incoming;                                // the object refers to the owner of the list, not the other way round
};
static_assert(sizeof(ReferenceNode) == 21);

struct ReferenceList : List {                     // tReferenceList
    int32_t incoming;                             // number of incoming references

    ReferenceNode* add(XIIIObject* object, bool from_there);
    bool remove(XIIIObject* object, bool from_there); // the newest one
    struct Own { static Node* create_node(const Library&, ReferenceList*); };
};
static_assert(sizeof(ReferenceList) == 32);
#pragma pack(pop)

Node* construct_node(const Library&, Node*);
List* construct_list(const Library&, List*);
DataNode* construct_data_node(const Library&, DataNode*);
List* construct_data_list(const Library&, List*);
} // namespace hgn::base
