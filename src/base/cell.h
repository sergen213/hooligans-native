#pragma once
// XIIICell: a rectangle of the screen with sprites. Its inside can be larger and is scrolled then. Commands are things that happen at a
// certain step of its clock.
#include "base/control.h"
#include "base/media.h"

namespace hgn::base {
struct XIIICell;
#pragma pack(push, 1)
struct XIIICommandNode : XIIINode {
    static constexpr std::string_view kType = ".?AVXIIICommandNode@@";
    enum Slot : uint32_t {
        kSetFrame = 56, kSetKind, kDoExecute, kDoUser, kDoTerminate, kDoSequence, kSetSequence, kDoSprite, kSetSprite, kSetMotion, kDoMotion, kSetMedia, kSetAction, kDoMedia,
        kSetCell, kSetControl, kDoPrint, kDefineUser, kDefineTerminate, kDefineSequence, kDefineSprite, kDefineMotion, kDefineMedia, kDefinePrint, kXIIICommandNodeSlots
    };
    enum Kind : int32_t { kUser, kTerminate, kSequence, kSprite, kMotion, kMedia, kPrint };

    uint32_t frame;                               // when it is done
    int32_t kind;
    port::Ptr<XIIIList> sequence;                 // child of the sprite that shows it from then on
    port::Ptr<XIIISprite> sprite;                 // for media: who hears about it
    int32_t repeats;
    int32_t x, y, duration;
    port::Ptr<XIIIMediaNode> media;
    int32_t action;
    port::Ptr<XIIICell> cell;                     // to print
    port::Ptr<XIIIControl> control;               // had the focus before
    bool had_cursor;

    bool execute(uint32_t now);                   // false when it is too early
    void define(uint32_t when, Kind);

    struct Own {
        static void do_execute(XIIICommandNode*);
        static void do_terminate(XIIICommandNode*);
        static void do_sequence(XIIICommandNode*);
        static void set_sequence(XIIICommandNode* n, XIIIList* list) { n->sequence.value = guest::to_guest(list); }
        static void do_sprite(XIIICommandNode*);
        static void set_sprite(XIIICommandNode*, XIIISprite*, int32_t repeats);
        static void set_motion(XIIICommandNode*, XIIISprite*, int32_t x, int32_t y, int32_t duration);
        static void do_motion(XIIICommandNode*);
        static void set_media(XIIICommandNode* n, XIIIMediaNode* media) { n->media.value = guest::to_guest(media); }
        static void set_action(XIIICommandNode* n, int32_t action) { n->action = action; }
        static void do_media(XIIICommandNode*);
        static void set_cell(XIIICommandNode* n, XIIICell* cell) { n->cell.value = guest::to_guest(cell); }
        static void set_control(XIIICommandNode* n, XIIIControl* control) { n->control.value = guest::to_guest(control); }
        static void do_print(XIIICommandNode*);
        static void define_user(XIIICommandNode* n, uint32_t when) { n->define(when, kUser); }
        static void define_terminate(XIIICommandNode* n, uint32_t when) { n->define(when, kTerminate); }
        static void define_sequence(XIIICommandNode*, uint32_t when, XIIIList* sequence);
        static void define_sprite(XIIICommandNode*, uint32_t when, XIIISprite*, int32_t repeats);
        static void define_motion(XIIICommandNode*, uint32_t when, XIIISprite*, int32_t x, int32_t y, int32_t duration);
        static void define_media(XIIICommandNode*, uint32_t when, int32_t action, XIIIMediaNode*, XIIISprite* receiver);
        static void define_print(XIIICommandNode*, uint32_t when, XIIICell*);
    };
};
static_assert(sizeof(XIIICommandNode) == 0x59);

struct XIIICommandList : XIIIList {               // sorted by the frame
    static constexpr std::string_view kType = ".?AVXIIICommandList@@";
    enum Slot : uint32_t { kSetCurrent = kXIIIListSlots, kSetOnce, kXIIICommandListSlots };

    port::Ptr<XIIICommandNode> current;           // the next one to do
    bool once;                                    // commands are destroyed when they are done

    void check(uint32_t now);                     // does everything that is due
    void rewind() { port::virtual_call<void>(this, kSetCurrent, first.value); }
    XIIICommandNode* add_user(uint32_t when, XIIICommandNode* node);
    XIIICommandNode* add_print(uint32_t when, XIIICell* cell); // null while something is printed

    struct Own {
        static void do_detach(XIIICommandList*, XIIINode*);
        static void set_current(XIIICommandList* l, XIIINode* node) { l->current.value = guest::to_guest(node); }
        static void set_once(XIIICommandList* l, bool once) { l->once = once; }
    };

private:
    XIIICommandNode* insert(uint32_t when, XIIICommandNode* node);
    void go_back(XIIINode* from, uint32_t now);
};
static_assert(sizeof(XIIICommandList) == 0x39);

struct XIIICell : XIIIAnimator {                  // the data is its viewport
    static constexpr std::string_view kType = ".?AVXIIICell@@";
    enum Slot : uint32_t {
        kSetBounds = kXIIIAnimatorSlots, kSetVirtualSize, kScrollTo, kGetFocus, kGetFirstFocus, kGetLastFocus, kGetPreviousFocus, kGetNextFocus,
        kBeforePrinting, kAfterPrinting, kOnPrintError, kOnVirtualScroll, kXIIICellSlots
    };

    port::Ptr<XIIIList> controls;                 // nodes with the controls as data, in the order of the Tab key
    port::Ptr<XIIICommandList> commands;
    int32_t left, top, width, height;
    int32_t virtual_width, virtual_height;
    int32_t offset_x, offset_y;                   // how far the inside is scrolled

    void move_to(int32_t x, int32_t y) { port::virtual_call<void>(this, kSetBounds, x, y, int32_t(width), int32_t(height)); }
    XIIISprite* add_sprite(int32_t x, int32_t y);
    XIIIControl* disable_all();                   // returns the one with the focus
    XIIIControl* enable_all(XIIIControl* focus);  // and gives the focus back
    XIIIControl* focus_first(bool no_options);
    XIIIControl* focus_previous(XIIIControl* from, bool no_options);
    XIIIControl* focus_next(XIIIControl* from, bool no_options);
    XIIIControl* leave_all();
    void print(bool later);

    struct Own {
        static void do_free(XIIICell*);
        static void do_clear(XIIICell*);
        static void do_abort_reference_to(XIIICell*, XIIIObject*);
        static void do_attach(XIIICell*, XIIINode*);
        static XIIINode* create_node(const Library&, XIIICell*);
        static void load(XIIICell*);
        static void do_unload(XIIICell*);
        static void set_bounds(XIIICell*, int32_t left, int32_t top, int32_t width, int32_t height);
        static void set_virtual_size(XIIICell*, int32_t width, int32_t height);
        static void scroll_to(XIIICell*, int32_t x, int32_t y);
        static void do_activate(XIIICell*);
        static void do_select_frame(XIIICell*);
        static bool can_start(XIIICell*);
        static void do_start(XIIICell*);
        static void do_stop(XIIICell*);
        static XIIIControl* get_focus(XIIICell*);
        static XIIIControl* get_first_focus(XIIICell*, bool no_options);
        static XIIIControl* get_last_focus(XIIICell*, bool no_options);
        static XIIIControl* get_previous_focus(XIIICell*, XIIIControl* from, bool no_options);
        static XIIIControl* get_next_focus(XIIICell*, XIIIControl* from, bool no_options);
    };

private:
    bool has_size() const { return width > 0 && height > 0; }
    XIIIControl* find_focus(XIIINode* start, port::Ptr<XIIINode> XIIINode::* direction, bool no_options, const XIIIControl* end, bool* reached_end) const;
    XIIIControl* turn_focus(XIIIControl* from, port::Ptr<XIIINode> XIIINode::* direction, port::Ptr<XIIINode> XIIIList::* wrap, bool no_options);
};
static_assert(sizeof(XIIICell) == 0x68);
#pragma pack(pop)

XIIICommandNode* construct_command_node(const Library&, XIIICommandNode*);
XIIICommandNode* create_command_node(const Library&, XIIIList*);
XIIICommandList* construct_command_list(const Library&, XIIICommandList*);
XIIICell* construct_cell(const Library&, XIIICell*);
XIIICell* create_cell(const Library&);
} // namespace hgn::base
