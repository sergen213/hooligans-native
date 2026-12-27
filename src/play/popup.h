#pragma once
// What belongs to the mouse in a mission: the pointer, the menu of icons around a thing, and the mark where people go.
#include "play/world.h"

namespace hgn::play {
#pragma pack(push, 1)
struct PopupIcon : XIIISprite {                   // HGPopupIcon
    int32_t command;
    Ptr<const char> file, lit_file;
    Ptr<Sequence> usual, lit;
};
struct PushArrow : XIIISprite {                   // HGPushPopupArrow: where to push a baricade
    int32_t direction;
    Ptr<Sequence> usual, lit;
};
static_assert(sizeof(PopupIcon) == 0xd0 && sizeof(PushArrow) == 0xc8);
struct PopupMenu : XIIISprite {                   // HGPopupMenu
    static constexpr int32_t kIcons = 24, kArrows = 8, kPlaces = 8;
    Ptr<PopupIcon> icons[kIcons];                 // by Command
    Ptr<PushArrow> arrows[kArrows];
    bool hidden, stays_hidden;                    // stays_hidden: closed again before it was shown
    Ptr<XIIICommandNode> opening;                 // shows it a few steps after the button was pressed
    Ptr<Thing> thing;                             // null: a place on the ground
    int32_t x, y;                                 // that place
};
static_assert(offsetof(PopupMenu, hidden) == 0x13c && offsetof(PopupMenu, thing) == 0x142 && sizeof(PopupMenu) == 0x14e);
struct ShowPopup : XIIICommandNode { Ptr<PopupMenu> menu; }; // HGCommandShowPopup
static_assert(sizeof(ShowPopup) == 0x5d);
struct MousePointer : XIIISprite {                // HGMouse
    Ptr<Sequence> pictures[24];                   // by Command
    Ptr<XIIIPage> text;                           // beside it
    Ptr<XIIIFontNode> font;
};
static_assert(sizeof(MousePointer) == 0x124);
struct TargetMark : XIIISprite { Ptr<Sequence> marks; }; // HGTargetDesignator
static_assert(sizeof(TargetMark) == 0xc0);
#pragma pack(pop)

namespace popup {
inline PopupMenu* menu() { return variable<PopupMenu>(0x5451e0).get(); }
PopupMenu* construct(PopupMenu*);
void on_populate(PopupMenu*);
bool on_mouse_up(PopupMenu*, Input*);
void open(PopupMenu*, int32_t x, int32_t y, Thing*);
void show(PopupMenu*);
void hide(PopupMenu*);
void cancel(PopupMenu*);
void show_later(ShowPopup*);
inline void (*opened)(PopupMenu*) = nullptr;       // ours: it knows its icons and will be shown soon
bool is_shown(const XIIISprite*);                 // an icon or arrow
bool takes_button(XIIISprite*, int32_t x, int32_t y); // whether its order is given when the button is let go here
void on_populate_icon(PopupIcon*);
void on_populate_arrow(PushArrow*);
template <class T> bool light(T* s, Input*) { s->select_sequence(s->lit.get()); return true; }
template <class T> bool dim(T* s, Input*) { s->select_sequence(s->usual.get()); return true; }
} // namespace popup
namespace pointer {
inline MousePointer* the() { return variable<MousePointer>(0x5451c8).get(); }
inline void (*moved)(MousePointer*) = nullptr;    // of the program around it, which draws the pointer itself
void on_populate(MousePointer*);
void select(MousePointer*, int32_t command);
void show_text(MousePointer*, const char*);       // null: none
void do_select_frame(MousePointer*);
} // namespace pointer
namespace target_mark {
inline TargetMark* the() { return variable<TargetMark>(0x5451c4).get(); }
void on_populate(TargetMark*);
void show(TargetMark*, int32_t x, int32_t y);     // in cells
} // namespace target_mark
} // namespace hgn::play
