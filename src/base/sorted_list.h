#pragma once
// XIIISortedList: a list of nodes with an index that is sorted by name.
#include "base/node.h"
#include "base/objects.h"

namespace hgn::base {
#pragma pack(push, 1)
struct XIIISortedList : XIIIList {
    static constexpr std::string_view kType = ".?AVXIIISortedList@@";
    static constexpr uint32_t kIndexLater = 2;    // flag: the caller enters the next node into the index himself

    port::Ptr<XIIIObjects> index;                 // does not own the nodes

    bool find_place(const char* text, int32_t* place) const; // where a name is, or where it belongs
    XIIINode* add_at(int32_t place, XIIINode* node);         // a new node with a known place in the index; null when that fails

    struct Own {
        static void do_free(XIIISortedList*);
        static bool do_prepare(XIIISortedList*, XIIIObject* object); // a loaded node gets into the index
        static void do_clear(XIIISortedList* l) { l->index->array.reserve(0, 4); }
        static void do_attach(XIIISortedList*, XIIINode*);
        static void do_detach(XIIISortedList*, XIIINode*);
        static XIIINode* find_name(XIIISortedList*, const char* text);
        static XIIINode* add_named(XIIISortedList*, const char* text);
    };

private:
    void enter(XIIINode* node);
};
static_assert(sizeof(XIIISortedList) == 56);
#pragma pack(pop)

XIIISortedList* construct_sorted_list(const Library&, XIIISortedList*);
XIIISortedList* create_sorted_list(const Library&);
} // namespace hgn::base
