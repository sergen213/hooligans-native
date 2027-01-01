#pragma once
// XIIINode and XIIIList: the tree that levels, pages and resources are made of. A list is a node as well and owns its children.
#include "base/object.h"

namespace hgn::base {
#pragma pack(push, 1)
struct XIIINode : XIIIObject {
    static constexpr std::string_view kType = ".?AVXIIINode@@";
    enum Slot : uint32_t {
        kLoadName = kXIIIObjectSlots, kSaveName, kLoadTag, kSaveTag, kLoadId, kSaveId, kLoadFlags, kSaveFlags,
        kDumpHead, kDumpFields, kDumpTail, kDoMessage, kDebugDump, kSetName, kSetData, kUnload, kDoUnload, kLoad, kCopyData, kSetTag, kSetId,
        kMoveBefore, kMoveAfter, kMoveToFirst, kMoveToLast, kMoveToFirstList, kMoveToLastList, kSendMessage, kOnMessage, kXIIINodeSlots
    };

    port::Ptr<XIIINode> previous, next;
    port::Ptr<XIIIList> list;
    uint32_t flags;
    port::Ptr<char> name;
    addr data;                                    // what the name stands for, for example a loaded resource
    int32_t tag, id;                              // resources with a tag are no longer needed

    addr set_name(const char* text) { return port::virtual_call<addr>(this, kSetName, text); }
    void set_data(addr value) { port::virtual_call<void>(this, kSetData, value); }
    addr copy_data() { return port::virtual_call<addr>(this, kCopyData); }
    addr unload() { return port::virtual_call<addr>(this, kUnload); }   // returns what is left: nothing
    void do_unload() { port::virtual_call<void>(this, kDoUnload); }
    void load() { port::virtual_call<void>(this, kLoad); }
    void set_tag(int32_t value) { port::virtual_call<void>(this, kSetTag, value); }
    void set_id(int32_t value) { port::virtual_call<void>(this, kSetId, value); }
    void debug_dump(bool only_missing) { port::virtual_call<void>(this, kDebugDump, only_missing); }

    void unlink();
    bool handle_message(int32_t message, XIIINode* sender); // true when somebody used the message
    void clear_fields();

    struct Own {
        static bool do_assign(XIIINode*, XIIIObject* other);
        static void do_free(XIIINode*);
        static int compare_key(XIIINode* n, const char* key) { return compare_text(n->name.get(), key); }
        static int compare(XIIINode*, Object* other); // -1 when the other one is not a node
        static addr set_name(XIIINode* n, const char* text) { return set_text(&n->name, text); }
        static void set_data(XIIINode* n, addr data) { n->data = data; }
        static addr unload(XIIINode*);
        static void do_unload(XIIINode* n) { n->data = 0; }
        static addr load(XIIINode* n) { return n->unload(); } // classes with something to load replace this
        static void set_tag(XIIINode* n, int32_t tag) { n->tag = tag; }
        static void set_id(XIIINode* n, int32_t id) { n->id = id; }
        static XIIINode* move_before(XIIINode*, XIIINode* marker);
        static XIIINode* move_after(XIIINode*, XIIINode* marker);
        static void move_to_first(XIIINode*);
        static void move_to_last(XIIINode*);
        static void move_to_first_list(XIIINode*); // into the first list beside the own one
        static void move_to_last_list(XIIINode*);
        static bool send_message(XIIINode*, int32_t message, XIIINode* receiver); // without receiver: to itself
        static void debug_dump(XIIINode*, bool only_missing);
    };
};
static_assert(sizeof(XIIINode) == 40);

struct XIIIList : XIIINode {
    static constexpr std::string_view kType = ".?AVXIIIList@@";
    static constexpr uint32_t kUnique = 1;        // flag: every name only once
    enum Slot : uint32_t {
        kLoadNodes = kXIIINodeSlots, kSaveNodes, kDoClear, kDoAttach, kDoDetach, kDoPopulate, kDoActivate, kSetUnique, kFindName, kFindData, kFindId,
        kCreateNode, kCreateNamed, kAddNamed, kOnClear, kOnAttach, kOnDetach, kOnPopulate, kOnActivate, kXIIIListSlots
    };

    int32_t count;
    port::Ptr<XIIINode> first, last;

    XIIINode* find_name(const char* text) { return port::virtual_call<XIIINode*>(this, kFindName, text); }
    XIIINode* find_data(addr value) { return port::virtual_call<XIIINode*>(this, kFindData, value); }
    XIIINode* find_id(int32_t value) { return port::virtual_call<XIIINode*>(this, kFindId, value); }
    XIIINode* create_node() { return port::virtual_call<XIIINode*>(this, kCreateNode); }
    XIIINode* create_named(const char* text) { return port::virtual_call<XIIINode*>(this, kCreateNamed, text); }
    XIIINode* add_named(const char* text) { return port::virtual_call<XIIINode*>(this, kAddNamed, text); }

    void clear();                                 // destroys all children, the last one first
    XIIINode* append(XIIINode* node);             // returns the node in every case, even when it stays where it is
    XIIINode* insert_before(XIIINode* marker, XIIINode* node); // without marker only into an empty list; null when refused
    XIIINode* insert_after(XIIINode* marker, XIIINode* node);
    XIIINode* move_before(XIIINode* marker, XIIINode* node); // both must be in this list
    XIIINode* move_after(XIIINode* marker, XIIINode* node);
    XIIINode* remove(XIIINode* node);             // the node is not destroyed; null when it is not in this list
    XIIINode* remove_at(int32_t index) { return remove(at(index)); }
    XIIINode* at(int32_t index) const;
    int32_t index_of(const XIIINode* node) const; // -1 when it is not here
    bool contains(const XIIINode* node) const { return index_of(node) >= 0; }
    void populate();                              // fills the list again
    void begin_population(int32_t* step);
    void populate_nodes(int32_t* step);
    void activate_nodes(int32_t* step);
    void report_population_failure(int32_t step);

    // Lists of resources: the name is the file, the data the loaded content. A tag that is not 0 marks
    // what is no longer needed.
    XIIINode* add_loaded(const char* text);       // null when it cannot be loaded
    void load_all();
    void unload_all();
    void raise_tags();
    void lower_tags();
    void destroy_tagged();

    struct Own {
        static bool do_assign(XIIIList*, XIIIObject* other);
        static bool do_register_object(XIIIList*, XIIIObject*);
        static void do_unregister_object(XIIIList*, XIIIObject*);
        static void dereference(XIIIList*);
        static void dump_fields(XIIIList*);
        static void debug_dump(XIIIList*, bool only_missing);
        static bool load_nodes(const Library&, XIIIList*, XIIIStream*);
        static bool save_nodes(const Library&, XIIIList*, XIIIStream*);
        static bool set_unique(XIIIList*, bool unique); // cannot be taken back
        static XIIINode* find_name(XIIIList*, const char* text);
        static XIIINode* find_data(XIIIList*, addr data);
        static XIIINode* find_id(XIIIList*, int32_t id);
        static XIIINode* create_node(const Library&, XIIIList*);
        static XIIINode* create_named(XIIIList*, const char* text);
        static XIIINode* add_named(XIIIList*, const char* text);
    };

private:
    bool has(const XIIINode* node) const { return node && node->list.get() == this; }
    XIIINode* link(XIIINode* node, XIIINode* before, XIIINode* after);
    template <class Matches> XIIINode* find(Matches) const;
};
static_assert(sizeof(XIIIList) == 52);
#pragma pack(pop)

// The current step belongs to the call, not the list: callbacks can populate another list.
class ListPopulation {
public:
    explicit ListPopulation(XIIIList* list) noexcept;
    ListPopulation(const ListPopulation&) = delete;
    ListPopulation& operator=(const ListPopulation&) = delete;
    ~ListPopulation() noexcept;

    int32_t step = 0;
    void begin() { list_->begin_population(&step); }
    void finish() { list_->populate_nodes(&step); list_->activate_nodes(&step); }

private:
    XIIIList* list_;
    int exceptions_;
};

XIIIObject* construct_xiii_object(const Library&, XIIIObject*);
XIIINode* construct_xiii_node(const Library&, XIIINode*);
XIIIList* construct_xiii_list(const Library&, XIIIList*);
XIIIList* class_and_bases(const Library&, const char* name); // one node with the class as data for each; empty for an unknown name
} // namespace hgn::base
