#pragma once
// XIIILabel: the caption beside a control.
#include "ui/control.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct Label : XIIIPage {
    static constexpr std::string_view kType = ".?AVXIIILabel@@";
    enum Slot : uint32_t { kDoShowActivated = kXIIIPageSlots, kDoShowHilited, kDoShowDimmed, kOnShowActivated, kOnShowHilited, kOnShowDimmed, kLabelSlots };
    Ptr<char> caption;
};
static_assert(sizeof(Label) == 0x15a);
#pragma pack(pop)

namespace label {
Label* construct(Label*);
void destruct(Label*);
addr set_caption(Label*, const char*);
// Of the label itself, or of a part that is put beside the last one of its organization.
bool calculate_bounds(Label*, XIIISprite* part, int32_t* left, int32_t* top, int32_t* width, int32_t* height, int32_t own_left, int32_t own_top, int32_t own_width, int32_t own_height);
template <XIIIFontNode::Colors Colors> void do_show(Label*); // draws the caption in the colours of a state
void show_activated(Label*);
void show_hilited(Label*);                        // while the control has the focus
void show_dimmed(Label*);                         // while it is not enabled
bool do_mouse_down(Label*, Input*);               // gives the focus to the control
} // namespace label
} // namespace hgn::ui
