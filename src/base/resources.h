#pragma once
// Pictures and sounds of the things in a mission: what a level needs, sequences that are loaded only while they are shown, and the marks
// around selected people.
#include "base/control.h"
#include "base/graphic.h"
#include "base/media.h"

namespace hgn::base {
struct XIIISequence;                              // a XIIIList of frames, not rewritten yet
struct Thing;                                     // of the simulation
#pragma pack(push, 1)
// ---- circles under selected people: a sequence for each colour, size and state of health -----------------
struct SelectionResource : XIIIObjects {          // HGSelectionResource
    int32_t colors, sizes, steps;

    void load(int32_t color_count, int32_t size_count, int32_t step_count);
    addr circle(int32_t color, int32_t size, float health) const; // health 0 to 1. There is no check of color and size

    struct Own { static void set_steps(SelectionResource* r, int32_t n) { r->steps = n; } };
};
static_assert(sizeof(SelectionResource) == 48);
struct SelectionMark : XIIISprite {               // HGSelectionMark
    port::Ptr<Thing> thing;
    float health;                                 // that the mark shows

    struct Own {
        static void do_populate(SelectionMark*);
        static void on_select_frame(SelectionMark*);
    };

private:
    void show();
};
static_assert(sizeof(SelectionMark) == 0xc4);

// ---- blood, in two sorts with ten steps ------------------------------------------------------------------
struct GoreResource : XIIIObject { port::Ptr<XIIIGraphicNode> graphic; };
static_assert(sizeof(GoreResource) == 12);
struct GoreResourceSet : XIIIObjects {            // HGGoreResourceSet
    int32_t sorts;

    void load();
    XIIIGraphicNode* stain(int32_t sort, float part) const; // sort from 1 on, part 0 to 1

    struct Own { static void do_deactivate(GoreResourceSet*); };
};
static_assert(sizeof(GoreResourceSet) == 40);

// ---- the sequences of one kind of thing --------------------------------------------------------------------
struct ThingResource : XIIIObjects {              // HGThingResource
    int32_t type;                                 // not in the file
    port::Ptr<char> name;
    int32_t min_x, min_y, max_x, max_y;
    int32_t kind, color_mode;
    bool parts;                                   // several sequences for one direction

    XIIIObject* at(int32_t index) const { return index >= 0 && index < array.count ? items()[index].get() : nullptr; }
    addr animation(int32_t index, int32_t direction, int32_t color) const;
    int32_t frames_of(int32_t index) const;
    int32_t part_count() const;

    struct Own {
        static void set_color_mode(ThingResource* r, int32_t mode) { r->color_mode = mode; }
    };
};
static_assert(sizeof(ThingResource) == 0x45);

// ---- sequences that share the memory for their pixels ------------------------------------------------------
struct CachedSequence : XIIINode {                // HGCachedSequence
    static constexpr std::string_view kType = ".?AVHGCachedSequence@@";
    port::Ptr<XIIIList> source;
    int32_t users;                                // -1234 after the last one has gone
    port::Ptr<XIIIObject> owner;
    int32_t owner_argument1, owner_argument2;

    void use();
    void release();

    struct Own { static void do_deactivate(CachedSequence*); };
};
static_assert(sizeof(CachedSequence) == 60);
struct SequenceCache : XIIIList {                 // HGDynamicResourceController: sequences without users stand in front of `first_used`
    port::Ptr<XIIIGraphicList> graphics;
    int32_t node_bytes, pixel_bytes;
    port::Ptr<CachedSequence> first_used;

    CachedSequence* add(XIIIList* source);
    XIIIGraphicNode* add_graphic(int32_t w, int32_t h); // null when there is no memory

    struct Own {
        static void do_deactivate(SequenceCache* c) { destroy_object(c->graphics.get()); }
        static void do_clear(SequenceCache* c) { c->node_bytes = c->pixel_bytes = 0; }
    };
};
static_assert(sizeof(SequenceCache) == 68);

// ---- which files a level needs, written into its file --------------------------------------------------------
struct FileResource : XIIINode {                  // HGResourceGraphic, HGResourceSound: the name is the file, the id counts who needs it
    struct Own {
        static bool load_graphic(FileResource*, XIIIStream*); // while the level loads: also moves the gauge
        static bool load_sound(FileResource*, XIIIStream*);
    };
};
struct FileResources : XIIISortedList {           // HGGraphicResource, HGSoundResource
    int32_t size;                                 // for the gauge

    void need_graphic(XIIIGraphicNode*);
    void need_sound(XIIIMediaNode*);
    void drop_graphic(const XIIINode*);
    void drop_sound(const XIIINode*);

    struct Own {
        static bool load_size(FileResources*, XIIIStream*); // reads over it
        static bool save_size(FileResources*, XIIIStream*);
    };

private:
    void need(XIIINode* loaded, int32_t loaded_size);
    XIIINode* drop(const XIIINode*);
};
static_assert(sizeof(FileResources) == 60);

// ---- sprites -------------------------------------------------------------------------------------------------
struct ColorMask : XIIIObject {                   // HGColorMask: which pixels of a picture get the colour of the player
    static constexpr std::string_view kType = ".?AVHGColorMask@@";
    port::Ptr<uint8_t> runs;                      // lengths, in turns outside and inside; ends with two zeros

    void paint(uint32_t color, XIIIGraphicNode* graphic) const;

    struct Own {
        static void do_deactivate(ColorMask* m) { if (m->runs) guest::free(m->runs.value); }
        static bool load(ColorMask*, XIIIStream*);
        static bool save(ColorMask*, XIIIStream*);
    };
};
static_assert(sizeof(ColorMask) == 12);
struct Shadow : XIIISprite {                      // HGShadow
    int32_t number;

    struct Own { static void do_populate(Shadow*); };
};
struct ScrollField : XIIISprite {                 // HGScroll: a border of the screen where the map begins to move
    int32_t direction;
    port::Ptr<XIIINode> frame_without_picture;

    static inline bool is_used = true;            // a setting of ours
    void set_size(int32_t w, int32_t h);

    struct Own {
        static void do_populate(ScrollField*);
        static bool on_mouse_enter(ScrollField*, addr);
        static bool on_mouse_leave(ScrollField*, addr);
    };
};
static_assert(sizeof(ScrollField) == 0xc4);
#pragma pack(pop)

SelectionResource* create_selection_resource(const Library&);
SelectionMark* construct_selection_mark(const Library&, SelectionMark*, Thing*);
GoreResource* create_gore_resource(const Library&);
GoreResourceSet* create_gore_resource_set(const Library&);
ThingResource* create_thing_resource(const Library&);
FileResource* create_graphic_file_resource(const Library&);
FileResource* create_sound_file_resource(const Library&);
FileResources* create_graphic_file_resources(const Library&);
FileResources* create_sound_file_resources(const Library&);
ColorMask* create_color_mask(const Library&);
ScrollField* construct_scroll_field(const Library&, ScrollField*);
} // namespace hgn::base
