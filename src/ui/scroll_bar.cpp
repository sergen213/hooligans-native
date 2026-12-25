#include "ui/scroll_bar.h"
#include "base/cell.h"
#include "ui/body.h"
#include "ui/complex_control.h"
#include "ui/tables.h"
#include <algorithm>

namespace hgn::ui {
namespace {
constexpr uint32_t kFramesPerPulse = 12;
const XIIIGraphicNode* first_graphic(const XIIISprite* s) { // of the picture that is shown
    const Frame* const frame = s && s->sequence ? s->sequence->first_frame() : nullptr;
    return frame ? frame->graphic() : nullptr;
}
void start_repeating(XIIIButton* b) {             // while the mouse button is down
    call(b, XIIISprite::kSetMotionDelay, b->sequence ? int32_t(uint32_t(b->sequence->frames_per_pulse) / 2) : 0);
    call(b, XIIISprite::kSetMotionDuration, -1);
    sprite::start_motion(b);
}
void focus_scrolled(const XIIIScrollBar* bar) { if (bar->scrolled && !bar->scrolled->focused) control::focus(bar->scrolled.get()); }
void set_enabled(XIIIControl* c, bool on) {
    if (!c) return;
    if (on) control::enable(c);
    else control::disable(c);
}
} // namespace

namespace scroll_bar {
XIIIScrollBar* construct(XIIIScrollBar* bar) {
    button::construct(bar);
    use_table(bar, tables::kScrollBar);
    bar->scrolled.value = bar->back_button.value = bar->forward_button.value = bar->thumb.value = bar->home_button.value = 0;
    bar->location = bar->maximum = 0;
    bar->step = 1;
    bar->page_step = 8;
    bar->horizontal = false;
    control::set_usual_bevel(bar);
    return bar;
}
void do_abort_reference_to(XIIIScrollBar* bar, XIIIObject* object) {
    button::do_abort_reference_to(bar, object);
    if (object == bar->scrolled.get()) return;    // stays, as in the original
    forget(bar->back_button, object) || forget(bar->forward_button, object) || forget(bar->thumb, object) || forget(bar->home_button, object);
}
void do_complete(XIIIScrollBar* bar) {
    port::Temporary<Point> place;
    if (call<bool>(bar, XIIIScrollBar::kGetHomePlace, &place->x, &place->y)) {
        XIIIList* const cell = bar->list.get();
        if (cell->append(call<XIIINode*>(bar, XIIIScrollBar::kSetHomeButton, call<addr>(bar, XIIIScrollBar::kCreateHomeButton)))) {
            const ButtonFiles off = standard_files(16), on = standard_files(20);
            auto* const home = static_cast<HomeButton*>(bar->home_button.get());
            check_button::set_up(home, place->x, place->y, true, bar->enabled, off.up, on.up, off.hilited, on.hilited, off.dimmed, on.dimmed, off.down, on.down, nullptr, nullptr);
            control::complete(bar->home_button.get());
            set_enabled(bar->home_button.get(), bar->maximum != 0);
            if (bar->prevented) bar->home_button->prevent_animation();
        }
    }
    control::do_complete(bar);
}

// ---- putting it together -------------------------------------------------------------------------------
void set_up(XIIIScrollBar* bar, int32_t left, int32_t top, int32_t size, int32_t maximum, int32_t step, int32_t page_step, bool horizontal, ScrollButton* back, ScrollButton* forward, ScrollButton* thumb, bool enabled,
    const char* file, const char* hilited, const char* dimmed, const char* down, const char* click_sound, const char* hilite_sound) {
    const XIIIGraphicNode *const back_picture = first_graphic(back), *const forward_picture = first_graphic(forward), *const thumb_picture = first_graphic(thumb);
    if (!back_picture || !forward_picture || !thumb_picture) return;
    const auto length = [horizontal](const XIIIGraphicNode* g) { return horizontal ? int32_t(g->width) : int32_t(g->height); };
    if (file) {
        const XIIIGraphicNode* const room = static_cast<XIIILevel*>(bar->list->list.get())->graphics->add_file(file);
        if (!room || !room->data) return;
        size = length(room);
    }
    const int32_t buttons = length(back_picture) + length(forward_picture);
    if (!size || size <= buttons + length(thumb_picture)) return;
    if (!file) size -= buttons;                   // a picture is only for the room between the buttons
    const int32_t width = horizontal ? size : int32_t(back_picture->width), height = horizontal ? int32_t(back_picture->height) : size;
    back->set_location(left, top);
    (horizontal ? left : top) += length(back_picture);
    forward->set_location(horizontal ? left + width : left, horizontal ? top : top + height);
    call(back, ScrollButton::kSetAction, horizontal ? ScrollButton::kStepLeft : ScrollButton::kStepUp);
    call(forward, ScrollButton::kSetAction, horizontal ? ScrollButton::kStepRight : ScrollButton::kStepDown);
    if (file) button::set_up(bar, left, top, enabled, file, hilited, dimmed, down, click_sound, hilite_sound);
    else button::set_up_empty(bar, left, top, width, height, enabled, nullptr, nullptr, nullptr, nullptr, nullptr);
    for (ScrollButton* const part : {back, forward, thumb}) call(part, ScrollButton::kSetScrollBar, bar);
    call(thumb, ScrollButton::kSetAction, ScrollButton::kThumb);
    thumb->set_location(left, top);
    for (ScrollButton* const part : {thumb, forward, back}) call(part, XIIINode::kMoveAfter, bar);
    for (ScrollButton* const part : {back, forward, thumb}) body::attach(bar->body.get(), part);
    change_reference(bar, bar->back_button, back);
    change_reference(bar, bar->forward_button, forward);
    change_reference(bar, bar->thumb, thumb);
    control::set_receives(bar, true);
    call(bar, XIIIScrollBar::kSetHorizontal, horizontal);
    call(bar, XIIIScrollBar::kSetMaximum, maximum);
    call(bar, XIIIScrollBar::kSetStep, step);
    call(bar, XIIIScrollBar::kSetPageStep, page_step);
    set_location(bar, 0);
}
void set_up_plain(XIIIScrollBar* bar, int32_t left, int32_t top, int32_t size, int32_t maximum, int32_t step, int32_t page_step, bool horizontal, ScrollButton* back, ScrollButton* forward, ScrollButton* thumb, bool enabled) {
    set_up(bar, left, top, size, maximum, step, page_step, horizontal, back, forward, thumb, enabled, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr);
}
void set_up_colored(XIIIScrollBar* bar, int32_t left, int32_t top, int32_t size, int32_t maximum, int32_t step, int32_t page_step, bool horizontal, const Color* color, ScrollButton* back, ScrollButton* forward, ScrollButton* thumb,
    bool enabled) {
    if (!back || !forward || !thumb) return;
    set_up_plain(bar, left, top, size, maximum, step, page_step, horizontal, back, forward, thumb, enabled);
    const XIIIGraphicNode* const room = first_graphic(bar);
    if (!room) return;
    const addr graphic = platform::create_graphic(room->width, room->height, color);
    if (!graphic) return;
    const Frame* const frame = bar->sequence->first_frame();
    frame->graphic()->set_data(graphic);
    frame->graphic()->set_fill_color(color);
}
void set_up_usual(XIIIScrollBar* bar, int32_t left, int32_t top, int32_t size, int32_t maximum, int32_t step, int32_t page_step, bool horizontal, const Color* color) {
    if (!bar->list) return;
    ScrollButton* parts[3];                       // back, forward, thumb
    for (int i = 0; i < 3; ++i) {
        parts[i] = call<ScrollButton*>(bar, XIIIScrollBar::kCreateScrollButton);
        if (parts[i]) continue;
        while (i--) destroy_object(parts[i]);
        return;
    }
    for (ScrollButton* const part : parts) bar->list->append(part);
    for (ScrollButton* const part : parts) call(part, XIIISprite::kSetFramesPerPulse, kFramesPerPulse);
    call(bar, XIIISprite::kSetFramesPerPulse, kFramesPerPulse);
    const uint32_t first = horizontal ? 0 : 8, pictures[] = {first, first + 4, 24};
    for (int i = 0; i < 3; ++i) {
        const ButtonFiles files = standard_files(pictures[i]);
        button::set_up(parts[i], 0, 0, true, files.up, files.hilited, files.dimmed, files.down, nullptr, nullptr);
    }
    set_up_colored(bar, left, top, size, maximum, step, page_step, horizontal, color, parts[0], parts[1], parts[2], true);
}

// ---- where it is ---------------------------------------------------------------------------------------
void do_enable(XIIIScrollBar* bar) {
    set_enabled(bar->back_button.get(), bar->location > 0);
    set_enabled(bar->forward_button.get(), bar->location < bar->maximum);
    set_enabled(bar->thumb.get(), bar->maximum != 0);
    set_enabled(bar->home_button.get(), bar->maximum != 0);
}
void do_disable(XIIIScrollBar* bar) { if (bar->home_button) control::disable(bar->home_button.get()); }
int32_t set_location(XIIIScrollBar* bar, int32_t location) {
    call<int32_t>(bar, XIIIScrollBar::kDoSetLocation, location);
    call(bar, XIIIScrollBar::kShowLocation);
    if (bar->changed) call(bar, XIIIControl::kOnChange);
    return bar->location;
}
int32_t do_set_location(XIIIScrollBar* bar, int32_t location) {
    call(bar, XIIIControl::kSetChanged, false);
    if (location < 0) location = 0;
    else if (location > bar->maximum) location = bar->maximum;
    if (location == bar->location) return location;
    bar->location = location;
    if (auto* const scrolled = static_cast<XIIIComplexControl*>(bar->scrolled.get())) {
        if (bar->horizontal) complex_control::scroll_horizontal(scrolled, location);
        else complex_control::scroll_vertical(scrolled, location);
    }
    control::change(bar);
    return bar->location;
}
namespace {
// Room for the thumb to move; false when a picture is missing.
bool get_room(const XIIIScrollBar* bar, int32_t* room) {
    const XIIIGraphicNode *const own = first_graphic(bar), *const thumb = first_graphic(bar->thumb.get());
    if (!own || !thumb) return false;
    *room = bar->horizontal ? own->width - thumb->width : own->height - thumb->height;
    return true;
}
void place_thumb(XIIIScrollBar* bar, int32_t x, int32_t y) { // on the screen
    XIIIButton* const thumb = bar->thumb.get();
    thumb->set_location(sprite::x_in_cell(thumb, x), sprite::y_in_cell(thumb, y));
}
} // namespace
void show_location(XIIIScrollBar* bar) {
    const int32_t x = bar->thumb ? sprite::x_on_screen(bar, bar->left) : 0, y = bar->thumb ? sprite::y_on_screen(bar, bar->top) : 0;
    if (!bar->maximum) {
        if (bar->thumb) {
            place_thumb(bar, x, y);
            control::disable(bar->thumb.get());
        }
    } else if (bar->sequence && bar->thumb && bar->thumb->sequence) {
        if (int32_t room; get_room(bar, &room)) {
            const int32_t distance = std::min(platform::matrix_int(bar->location, room, bar->maximum), room);
            place_thumb(bar, bar->horizontal ? x + distance : x, bar->horizontal ? y : y + distance);
        }
        set_enabled(bar->thumb.get(), bar->enabled);
    }
    set_enabled(bar->back_button.get(), bar->enabled && bar->location > 0);
    set_enabled(bar->forward_button.get(), bar->enabled && bar->location < bar->maximum);
    if (!bar->home_button) return;
    const bool usable = bar->enabled && bar->maximum > 1;
    call<bool>(bar->home_button.get(), CheckButton::kSetChecked, usable && bar->location <= 0); // checked: it goes to the end
    set_enabled(bar->home_button.get(), usable);
}
int32_t location_of_thumb(XIIIScrollBar* bar) {
    int32_t room;
    if (!get_room(bar, &room) || room <= 0) return 0;
    XIIIButton* const thumb = bar->thumb.get();
    const int32_t distance = bar->horizontal ? sprite::x_on_screen(thumb, thumb->left) - sprite::x_on_screen(bar, bar->left) : sprite::y_on_screen(thumb, thumb->top) - sprite::y_on_screen(bar, bar->top);
    return platform::matrix_int(bar->maximum, std::min(std::max(distance, 0), room), room);
}
void follow_thumb(XIIIScrollBar* bar) {
    int32_t room;
    if (!get_room(bar, &room)) return;
    XIIIButton* const thumb = bar->thumb.get();
    const int32_t x = sprite::x_on_screen(bar, bar->left), y = sprite::y_on_screen(bar, bar->top);
    const auto limit = [room](int32_t place, int32_t start) { return place < start ? start : std::min(place, start + room); };
    if (bar->horizontal) place_thumb(bar, limit(sprite::x_on_screen(thumb, thumb->left), x), y);
    else place_thumb(bar, x, limit(sprite::y_on_screen(thumb, thumb->top), y));
    set_location(bar, call<int32_t>(bar, XIIIScrollBar::kLocationOfThumb));
}
void do_step_back(XIIIScrollBar* bar) { set_location(bar, bar->location - bar->step); }
void do_step_forward(XIIIScrollBar* bar) { set_location(bar, bar->location + bar->step); }
void step_back(XIIIScrollBar* bar) { call(bar, XIIIScrollBar::kStepBack); }
void step_forward(XIIIScrollBar* bar) { call(bar, XIIIScrollBar::kStepForward); }
void thumb_moved(XIIIScrollBar* bar) { call(bar, XIIIScrollBar::kFollowThumb); }
bool scroll_to_mouse(XIIIScrollBar* bar, int32_t x, int32_t y) {
    const XIIIButton* const thumb = bar->thumb.get();
    if (!thumb) return false;
    const int32_t mouse = bar->horizontal ? sprite::x_in_cell(bar, x) : sprite::y_in_cell(bar, y), start = bar->horizontal ? thumb->left : thumb->top;
    if (mouse < start) {
        set_location(bar, bar->location - bar->page_step);
        return bar->location > 0;
    }
    const XIIIGraphicNode* const picture = first_graphic(thumb);
    if (!picture || mouse < start + (bar->horizontal ? picture->width : picture->height)) return false;
    set_location(bar, bar->location + bar->page_step);
    return bar->location < bar->maximum;
}
void do_move(XIIIScrollBar* bar) {
    const Point mouse = cursor_position();
    if (!call<bool>(bar, XIIIScrollBar::kScrollToMouse, mouse.x, mouse.y)) sprite::stop_motion(bar);
}
int32_t set_maximum(XIIIScrollBar* bar, int32_t maximum) {
    if (maximum >= 0) {
        bar->maximum = maximum;
        set_location(bar, std::min<int32_t>(bar->location, maximum));
    }
    return bar->maximum;
}
int32_t set_step(XIIIScrollBar* bar, int32_t step) { return bar->step = step > 0 ? step : 1; }
int32_t set_page_step(XIIIScrollBar* bar, int32_t step) { return bar->page_step = step > 0 ? step : 8; }
void set_horizontal(XIIIScrollBar* bar, bool horizontal) { bar->horizontal = horizontal; }

// ---- parts ---------------------------------------------------------------------------------------------
XIIINode* create_button(XIIINode*) { return create<ScrollButton, scroll_button::construct>(); }
XIIINode* create_home_button(XIIINode*) { return create<HomeButton, home_button::construct>(); }
bool get_home_place(XIIIScrollBar* bar, int32_t* left, int32_t* top) {
    const auto* const scrolled = static_cast<const XIIIComplexControl*>(bar->scrolled.get());
    const XIIIScrollBar* const other = scrolled && !bar->horizontal && !bar->home_button ? scrolled->horizontal_bar.get() : nullptr;
    *left = other ? bar->left : 0;
    *top = other ? other->top : 0;
    return other;
}
HomeButton* set_home_button(XIIIScrollBar* bar, HomeButton* home) {
    const auto set_bar = [bar](XIIIScrollBar* value) { static_cast<HomeButton*>(bar->home_button.get())->scroll_bar.value = guest::to_guest(value); };
    if (bar->home_button) {
        bar->end_reference_to(bar->home_button.get());
        set_bar(nullptr);
    }
    bar->home_button.value = guest::to_guest(home);
    if (home) {
        bar->refer_to(home);
        set_bar(bar);
    }
    return static_cast<HomeButton*>(bar->home_button.get());
}

// ---- input ---------------------------------------------------------------------------------------------
bool can_receive(XIIIScrollBar* bar, XIIISprite* s) { return s == bar->thumb.get(); }
bool do_mouse_down(XIIIScrollBar* bar, Input* input) {
    const bool done = button::do_mouse_down(bar, input);
    if (!bar->enabled || !bar->mouse_inside) return done;
    if (call<bool>(bar, XIIIScrollBar::kScrollToMouse, int32_t(input->x), int32_t(input->y))) start_repeating(bar);
    focus_scrolled(bar);
    return true;
}
bool do_mouse_up(XIIIScrollBar* bar, Input* input) {
    bool done = button::do_mouse_up(bar, input);
    if (bar->thumb && bar->thumb->dragging) {
        sprite::drop(bar->thumb.get());
        done = true;
    }
    if (!bar->moving) return done;
    sprite::stop_motion(bar);
    return true;
}
bool do_mouse_leave(XIIIScrollBar* bar, Input* input) {
    if (bar->thumb) sprite::drop(bar->thumb.get());
    sprite::stop_motion(bar);
    button::do_mouse_leave(bar, input);
    return true;
}
} // namespace scroll_bar

namespace scroll_button {
ScrollButton* construct(ScrollButton* b) {
    button::construct(b);
    use_table(b, tables::kScrollButton);
    b->scroll_bar.value = 0;
    b->action = ScrollButton::kThumb;
    return b;
}
void do_abort_reference_to(ScrollButton* b, XIIIObject* object) {
    button::do_abort_reference_to(b, object);
    forget(b->scroll_bar, object);
}
namespace {
bool do_step(ScrollButton* b) {                   // false for the thumb
    switch (b->action) {
    case ScrollButton::kStepLeft: case ScrollButton::kStepUp: scroll_bar::step_back(b->scroll_bar.get()); return true;
    case ScrollButton::kStepRight: case ScrollButton::kStepDown: scroll_bar::step_forward(b->scroll_bar.get()); return true;
    }
    return false;
}
} // namespace
void do_move(ScrollButton* b) { if (do_step(b) && !b->enabled) sprite::stop_motion(b); }
void set_scroll_bar(ScrollButton* b, XIIIScrollBar* bar) { b->scroll_bar.value = guest::to_guest(bar); }
int32_t set_action(ScrollButton* b, int32_t action) {
    if (action == ScrollButton::kThumb) control::set_draggable(b, true);
    else control::fix(b);
    return b->action = action;
}
void after_drop(ScrollButton* b) {
    if (b->action != ScrollButton::kThumb || !b->scroll_bar) return;
    XIIIScrollBar* const bar = b->scroll_bar.get();
    scroll_bar::set_location(bar, call<int32_t>(bar, XIIIScrollBar::kLocationOfThumb));
    call(b, XIIIButton::kSetPressed, false);
    button::show_state_now(b);
}
void do_dragging(ScrollButton* b, int32_t, int32_t) { if (b->scroll_bar && b->action == ScrollButton::kThumb) scroll_bar::thumb_moved(b->scroll_bar.get()); }
bool do_mouse_down(ScrollButton* b, Input* input) {
    const bool done = button::do_mouse_down(b, input);
    if (!b->enabled || !b->mouse_inside) return done;
    const bool stepped = do_step(b);
    if (stepped && !b->enabled) return true;      // that was the last step
    if (stepped) start_repeating(b);
    focus_scrolled(b->scroll_bar.get());
    return true;
}
bool do_mouse_up(ScrollButton* b, Input* input) {
    const bool done = button::do_mouse_up(b, input);
    if (!b->moving) return done;
    sprite::stop_motion(b);
    return true;
}
bool do_mouse_leave(ScrollButton* b, Input* input) {
    if (b->action != ScrollButton::kThumb) sprite::stop_motion(b);
    return button::do_mouse_leave(b, input);
}
} // namespace scroll_button
} // namespace hgn::ui
