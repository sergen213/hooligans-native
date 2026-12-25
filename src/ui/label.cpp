#include "ui/label.h"
#include "base/list.h"
#include "ui/tables.h"

namespace hgn::ui::label {
Label* construct(Label* l) {
    construct_page(kProgram, l);
    use_table(l, tables::kLabel);
    l->caption.value = 0;
    sprite::set_uses_input(l, true);
    control::set_usual_bevel(l);
    return l;
}
void destruct(Label* l) {
    release(&l->caption);
    destruct_object(kProgram, l);
}
addr set_caption(Label* l, const char* text) { return set_text(&l->caption, text); }
namespace {
XIIIControl* owner_of(const Label* l) { return l->member_of ? object_cast<XIIIControl>(l->member_of->owner.get()) : nullptr; }
} // namespace
bool calculate_bounds(Label* l, XIIISprite* part, int32_t* left, int32_t* top, int32_t* width, int32_t* height, int32_t own_left, int32_t own_top, int32_t own_width, int32_t own_height) {
    if (control::calculate_bounds(l, part, left, top, width, height, own_left, own_top, own_width, own_height)) return true;
    const XIIIControl* const owner = part ? owner_of(l) : nullptr;
    if (!owner) return false;
    const auto bounds_of = [](XIIISprite* s) {
        port::Temporary<control::Bounds> b;
        call(s, XIIISprite::kGetMaximumBounds, &b->left, &b->top, &b->width, &b->height, true, true);
        return *b;
    };
    const XIIINode* const last = l->organization ? l->organization->last.get() : nullptr;
    XIIISprite* const neighbour = last ? guest::ptr<XIIISprite>(last->data) : nullptr;
    const control::Bounds beside = neighbour ? bounds_of(neighbour) : control::Bounds{};
    const control::Bounds size = bounds_of(part);
    *width = size.width;
    *height = size.height;
    control::set_no_bevel(static_cast<XIIIControl*>(part));
    const int32_t middle = own_height / 2 - size.height / 2 + own_top, bottom = own_height - size.height + own_top, right = own_width - size.width + own_left;
    const int32_t side = owner->label_side;
    switch (side) {
    case XIIIControl::kLeft:
        *left = (neighbour ? beside.left : own_left) - l->label_distance - size.width;
        *top = middle;
        return true;
    case XIIIControl::kTop:
        *left = neighbour ? beside.left - size.width : right;
        *top = bottom;
        return true;
    case XIIIControl::kRight:                     // the next ones go to the left, as in the original
        *left = neighbour ? beside.left - l->label_distance - size.width : l->label_distance + own_width + own_left;
        *top = middle;
        return true;
    case XIIIControl::kBottom:
        *left = neighbour ? beside.left - size.width : right;
        *top = own_top;
        return true;
    }
    return false;
}
template <XIIIFontNode::Colors Colors> void do_show(Label* l) {
    if (!l->paper || !l->text_font) return;
    call(l->paper.get(), XIIIGraphicNode::kSetFillColor, &l->text_font->paper);
    call(l, XIIIPage::kClearPaper);
    if (l->caption) l->print(l->caption.get());
    const XIIIFontNode* const font = l->text_font.get();
    l->paper->replace_ink_and_paper(0, 0, l->paper->width, l->paper->height, &font->ink, &font->colors[Colors], &font->paper, &font->colors[Colors + 1]);
}
template void do_show<XIIIFontNode::kActivated>(Label*);
template void do_show<XIIIFontNode::kHilited>(Label*);
template void do_show<XIIIFontNode::kDimmed>(Label*);
void show_activated(Label* l) {
    call(l, Label::kDoShowActivated);
    call(l, Label::kOnShowActivated);
}
void show_hilited(Label* l) {
    call(l, Label::kDoShowHilited);
    call(l, Label::kOnShowHilited);
}
void show_dimmed(Label* l) {
    call(l, Label::kDoShowDimmed);
    call(l, Label::kOnShowDimmed);
}
bool do_mouse_down(Label* l, Input* input) {
    const bool done = control::do_mouse_down(l, input);
    if (!l->mouse_inside) return done;
    if (XIIIControl* const owner = owner_of(l)) control::focus(owner);
    return true;
}
} // namespace hgn::ui::label
