#pragma once
// HGResourceSet and what it holds: the pictures and sounds of all kinds of things in a mission.
#include "base/resources.h"
#include "base/stream.h"
#include "ui/calls.h"

namespace hgn::play {
using namespace hgn::ui;
struct Tile;
#pragma pack(push, 1)
struct ResourceMove : XIIIObjects {               // HGResourceMove: the sequences of one kind of thing for one move, by rows with all colours
    Ptr<XIIIMediaNode> sound;
    int16_t number;                               // of the move
    int32_t sequences, colors;                    // sequences: directions, or parts
    int32_t repeats;                              // of the sound; -2: once
    bool moves;                                   // the picture goes to the next cell
    int32_t bytes;
    bool has_masks;                               // the first colour has a ColorMask for each frame; its address is the id of the frame

    Sequence* sequence(int32_t row, int32_t color) const {
        return row >= 0 && row < sequences && color >= 0 && color < colors ? static_cast<Sequence*>(static_cast<XIIIObject*>(items()[row * colors + color].get())) : nullptr;
    }
};
static_assert(sizeof(ResourceMove) == 0x3c);
struct ResourceSet;
struct ResourceNode : XIIINode { int32_t own; };  // HGResourceNode: the data is a ThingResource, the id counts its users; own > 0: it is in the file of the level
static_assert(sizeof(ResourceNode) == 0x2c);
struct ResourceList : XIIISortedList {            // HGResourceList
    static constexpr std::string_view kType = ".?AVHGResourceList@@";
    Ptr<ResourceSet> set;
};
struct ResourceSet : XIIIObject {                 // HGResourceSet
    Ptr<FileResources> graphics, sounds;
    Ptr<ResourceList> things;
};
static_assert(sizeof(ResourceSet) == 0x14);
#pragma pack(pop)

namespace resources {
ResourceSet* of_mission();
ThingResource* use(ResourceSet*, const char* name); // counts the user
void stop_using(ResourceSet*, ThingResource*);
void stop_using_node(ResourceSet*, ResourceNode*);
bool add_user(ResourceNode*);                     // true for the first one
bool remove_user(ResourceNode*);                  // true for the last one
XIIIObject* load_file(ResourceSet*, const char* name); // a thing that has a file of its own

ResourceSet* create_set();
bool load_bytes(ResourceSet*, XIIIStream*);       // for the gauge
bool save_bytes(ResourceSet*, XIIIStream*);
bool load_things(ResourceSet*, XIIIStream*);
bool save_things(ResourceSet*, XIIIStream*);
bool on_register_object(ResourceSet*, XIIIObject*, bool accepted);
void on_free(ResourceSet*);

ResourceList* create_list();
ResourceNode* create_node_class();
ResourceNode* create_node(XIIIList*);
void set_own(ResourceNode*, int32_t);
void on_free_node(ResourceNode*);
bool load_data(ResourceNode*, XIIIStream*);
bool save_data(ResourceNode*, XIIIStream*);
FileResource* create_graphic_node(XIIIList*);
FileResource* create_sound_node(XIIIList*);

ResourceMove* create_move();
bool load_sound(ResourceMove*, XIIIStream*);
bool save_sound(ResourceMove*, XIIIStream*);
bool load_masks(ResourceMove*, XIIIStream*);
bool save_masks(ResourceMove*, XIIIStream*);
bool on_load_from(ResourceMove*, XIIIObject*);
void do_deactivate_move(ResourceMove*);
Sequence* sequence(ResourceMove*, int32_t row, int32_t color);
Sequence* animation(ResourceMove*, int32_t direction, int32_t color); // 0 to 7
Sequence* part(ResourceMove*, int32_t number, int32_t color);
Sequence* find(ResourceMove*, int32_t row, int32_t color); // makes it from the first colour when it is missing
Sequence* store(ResourceMove*, int32_t row, int32_t color, Sequence*); // null takes the row away
void drop(ResourceMove*, int32_t row, int32_t color);
Sequence* copy_colored(ResourceMove*, const Sequence*, uint32_t color);
Sequence* copy_transparent(ResourceMove*, const Sequence*); // every fourth pixel is left out
} // namespace resources
} // namespace hgn::play
