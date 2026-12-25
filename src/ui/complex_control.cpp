#include "ui/complex_control.h"
#include "base/cell.h"
#include "ui/body.h"
#include "ui/buttons.h"
#include "ui/scroll_bar.h"

namespace hgn::ui::complex_control {
namespace {
// A part of the control that takes the place of the old one. set_owner(part, owner) tells the part.
template <class T, class SetOwner> T* change_part(XIIIComplexControl* c, Ptr<T>& member, T* part, uint32_t set_up, SetOwner set_owner) {
    if (!c->body) return member.get();
    if (member) {
        body::detach(c->body.get(), member.get());
        set_owner(member.get(), nullptr);
        c->end_reference_to(member.get());
        member.value = 0;
    }
    if (!part || !body::attach(c->body.get(), part)) return member.get();
    set_owner(part, c);
    member.value = guest::to_guest(part);
    c->refer_to(part);
    if (c->prevented) member->prevent_animation();
    else if (c->animating) member->start_animation();
    call(c, set_up);
    return member.get();
}
void set_scrolled(XIIIScrollBar* bar, XIIIComplexControl* c) { bar->scrolled.value = guest::to_guest(c); }
XIIIScrollBar* create_bar(XIIIComplexControl* c, bool horizontal) {
    if ((horizontal ? c->horizontal_bar : c->vertical_bar) || !the_engine() || !c->list) return nullptr;
    auto* const bar = call<XIIIScrollBar*>(c, horizontal ? XIIIComplexControl::kNewHorizontalBar : XIIIComplexControl::kNewVerticalBar);
    if (!bar) return nullptr;
    if (c->list->append(bar)) {
        call(bar, XIIIScrollBar::kSetHorizontal, horizontal);
        port::Temporary<control::Bounds> place;
        if (control::find_place_of(c, bar, &place->left, &place->top, &place->width, &place->height, false, true)) {
            scroll_bar::set_up_usual(bar, place->left, place->top, horizontal ? place->width : place->height, 0, 0, 0, horizontal, &the_engine()->colors[5]);
            if (call<addr>(c, horizontal ? XIIIComplexControl::kSetHorizontalBar : XIIIComplexControl::kSetVerticalBar, bar)) return bar;
        }
    }
    destroy_object(bar);
    return nullptr;
}
} // namespace

void do_complete(XIIIComplexControl* c) {
    if (c->horizontal_bar) control::complete(c->horizontal_bar.get());
    if (c->vertical_bar) control::complete(c->vertical_bar.get());
    control::do_complete(c);
}
XIIIScrollBar* set_horizontal_bar(XIIIComplexControl* c, XIIIScrollBar* bar) { return change_part(c, c->horizontal_bar, bar, XIIIComplexControl::kSetUpHorizontalBar, set_scrolled); }
XIIIScrollBar* set_vertical_bar(XIIIComplexControl* c, XIIIScrollBar* bar) { return change_part(c, c->vertical_bar, bar, XIIIComplexControl::kSetUpVerticalBar, set_scrolled); }
XIIINode* new_scroll_bar(XIIINode*) { return create<XIIIScrollBar, scroll_bar::construct>(); }
XIIIScrollBar* create_horizontal_bar(XIIIComplexControl* c) { return create_bar(c, true); }
XIIIScrollBar* create_vertical_bar(XIIIComplexControl* c) { return create_bar(c, false); }
void scroll_horizontal(XIIIComplexControl* c, int32_t x) {
    call(c, XIIIComplexControl::kScrollHorizontal, x);
    call(c, XIIIComplexControl::kOnScrollHorizontal, x);
}
void scroll_vertical(XIIIComplexControl* c, int32_t y) {
    call(c, XIIIComplexControl::kScrollVertical, y);
    call(c, XIIIComplexControl::kOnScrollVertical, y);
}
void scroll_in_view(XIIIComplexControl* c) {
    port::Temporary<Point> to;
    to->x = c->horizontal_bar ? int32_t(c->horizontal_bar->location) : -1;
    to->y = c->vertical_bar ? int32_t(c->vertical_bar->location) : -1;
    if (!call<bool>(c, XIIIComplexControl::kDoScrollInView, &to->x, &to->y)) return;
    if (to->x >= 0) {
        if (c->horizontal_bar) scroll_bar::set_location(c->horizontal_bar.get(), to->x);
        else scroll_horizontal(c, to->x);
    }
    if (to->y >= 0) {
        if (c->vertical_bar) scroll_bar::set_location(c->vertical_bar.get(), to->y);
        else scroll_vertical(c, to->y);
    }
    call(c, XIIIComplexControl::kOnScrollInView, to->x, to->y);
}

XIIIButton* set_refresh_button(XIIIComplexControl* c, XIIIButton* button) { return change_part(c, c->refresh_button, button, XIIIComplexControl::kSetUpRefreshButton, [](XIIIButton*, XIIIComplexControl*) {}); }
XIIINode* new_refresh_button(XIIINode*) { return create<XIIIButton, refresh_button::construct>(); }
XIIIButton* create_refresh_button(XIIIComplexControl* c, int32_t left, int32_t top) {
    if (c->refresh_button || !c->list) return nullptr;
    auto* const button = call<XIIIButton*>(c, XIIIComplexControl::kNewRefreshButton);
    if (!button) return nullptr;
    if (c->list->append(button)) {
        refresh_button::set_up(button, left, top);
        if (call<addr>(c, XIIIComplexControl::kSetRefreshButton, button)) return button;
    }
    destroy_object(button);
    return nullptr;
}
XIIIButton* place_refresh_button(XIIIComplexControl* c) {
    if (c->label && call<addr>(c, XIIIComplexControl::kCreateRefreshButton, 0, 0)) {
        if (call<addr>(c, XIIIControl::kPlacePart, c->refresh_button.get())) return c->refresh_button.get();
        destroy_object(c->refresh_button.get());
    }
    c->refresh_button.value = 0;
    return nullptr;
}
void refresh(XIIIComplexControl* c) {
    call(c, XIIIComplexControl::kDoRefresh);
    call(c, XIIIComplexControl::kOnRefresh);
}
void cascade(XIIIComplexControl* c) {
    if (!c->cascade_receiver) return;
    call(c->cascade_receiver.get(), XIIIComplexControl::kDoCascade, c);
    call(c->cascade_receiver.get(), XIIIComplexControl::kOnCascade, c);
}
XIIIComplexControl* set_cascade_receiver(XIIIComplexControl* c, XIIIComplexControl* receiver, bool now) {
    c->end_reference_to(c->cascade_receiver.get());
    c->cascade_receiver.value = 0;
    if (!receiver || !call<bool>(receiver, XIIIComplexControl::kSetCascadeSender, c)) return nullptr;
    c->cascade_receiver.value = guest::to_guest(receiver);
    c->refer_to(receiver);
    if (now) cascade(c);
    return c->cascade_receiver.get();
}
} // namespace hgn::ui::complex_control
