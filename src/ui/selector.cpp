#include "ui/selector.h"
#include "base/cell.h"
#include "ui/control.h"
#include "ui/tables.h"
#include <algorithm>

namespace hgn::ui::selector {
XIIISelector* construct(XIIISelector* s) {
    sprite::construct(s);
    use_table(s, tables::kSelector);
    s->frame_cell.value = s->top_line.value = s->bottom_line.value = s->left_line.value = s->right_line.value = s->horizontal.value = s->vertical.value = 0;
    s->start_x = s->start_y = s->x = s->y = s->width = s->height = 0;
    s->selecting = s->can_select = false;
    sprite::set_uses_input(s, true);
    return s;
}
void do_clear(XIIISelector* s) {
    destroy(s->frame_cell);
    destroy(s->vertical);
    destroy(s->horizontal);
    s->selecting = false;
    if (outside && outside->active == s) outside->active = nullptr;
    sprite::do_clear(s);
}
void do_abort_reference_to(XIIISelector* s, XIIIObject* object) {
    sprite::do_abort_reference_to(s, object);
    forget(s->frame_cell, object) || forget(s->top_line, object) || forget(s->bottom_line, object) || forget(s->left_line, object) || forget(s->right_line, object) || forget(s->horizontal, object)
        || forget(s->vertical, object);
}
void allow(XIIISelector* s) { s->can_select = true; }

// ---- the frame -----------------------------------------------------------------------------------------
XIIICell* create_cell_behind(XIIISelector* s, int32_t left, int32_t top, int32_t width, int32_t height) {
    XIIIList* const level = s->list ? s->list->list.get() : nullptr;
    XIIICell* const cell = level ? create_cell(kProgram) : nullptr;
    if (!cell) return nullptr;
    if (!level->append(cell)) {
        destroy_object(cell);
        return nullptr;
    }
    call(cell, XIIICell::kSetBounds, left, top, width, height);
    cell->prevent_animation();
    call(cell, XIIINode::kMoveAfter, s->list.get());
    s->refer_to(cell);
    return cell;
}
XIIISprite* create_line(XIIISelector* s, XIIIGraphicNode* graphic) {
    XIIISprite* const line = s->frame_cell ? create<XIIISprite, sprite::construct>() : nullptr;
    if (!line) return nullptr;
    if (!s->frame_cell->append(line)) {
        destroy_object(line);
        return nullptr;
    }
    sequence::add_graphic(sprite::add_sequence(line, 12, -1), graphic, 0, 0, 1);
    s->refer_to(line);
    return line;
}
void create_frame(XIIISelector* s, int32_t left, int32_t top, int32_t width, int32_t height, const Color* color) {
    s->width = width;
    s->height = height;
    if (!s->list) {
        s->frame_cell.value = s->top_line.value = s->bottom_line.value = s->left_line.value = s->right_line.value = s->horizontal.value = s->vertical.value = 0;
        return;
    }
    s->frame_cell.value = guest::to_guest(create_cell_behind(s, sprite::x_on_screen(s, left), sprite::y_on_screen(s, top), width, height));
    const auto add_graphic = [&](int32_t w, int32_t h) -> addr {
        const auto* const level = static_cast<const XIIILevel*>(s->list->list.get());
        XIIIGraphicNode* const graphic = level ? level->graphics->add_filled(w, h, color, false, 0) : nullptr;
        if (graphic) s->refer_to(graphic);
        return guest::to_guest(graphic);
    };
    s->horizontal.value = add_graphic(s->cell()->virtual_width, 1);
    s->vertical.value = add_graphic(1, s->cell()->virtual_height);
    s->top_line.value = guest::to_guest(create_line(s, s->horizontal.get()));
    s->bottom_line.value = guest::to_guest(create_line(s, s->horizontal.get()));
    s->left_line.value = guest::to_guest(create_line(s, s->vertical.get()));
    s->right_line.value = guest::to_guest(create_line(s, s->vertical.get()));
    if (s->list->first) call(s, XIIINode::kMoveBefore, s->list->first.get());
}
void set_up(XIIISelector* s, int32_t left, int32_t top, int32_t width, int32_t height, const Color* color) {
    ListPopulation population(s);
    population.begin();
    s->set_location(left, top);
    sequence::add_empty(sprite::add_sequence(s, 12, -1), width, height, 1);
    call(s, XIIISelector::kCreateFrame, left, top, width, height, color);
    population.finish();
}

// ---- while the mouse is moved --------------------------------------------------------------------------
namespace {
void hide(XIIICell* cell) { if (cell && cell->animating) cell->prevent_animation(); }
// One direction of the rectangle on the screen, limited to the selector and to the screen. A line is only drawn at a real end.
struct Span {
    int32_t start, end;
    bool start_visible, end_visible;

    Span(int32_t from, int32_t to, int32_t own_start, int32_t own_size, int32_t screen) : start(from), end(to), start_visible(true), end_visible(true) {
        for (const int32_t limit : {own_start, 0}) if (start < limit) { start = limit; start_visible = false; }
        for (const int32_t limit : {own_start + own_size, screen}) if (end > limit) { end = limit; end_visible = false; }
    }
    int32_t size() const { return end - start; }
    bool on_screen(int32_t screen) const { return start < screen && end > 0 && size() > 0; }
};
void show_line(XIIISprite* line, bool visible, int32_t x, int32_t y) {
    if (!line) return;
    if (visible) {
        line->set_location(x, y);
        if (!line->animating) line->force_animation();
    } else if (line->animating) line->prevent_animation();
}
// The pixel under the mouse belongs to the rectangle.
int32_t with_pixel(int32_t place, int32_t start) { return place + (place > start); }
} // namespace
void do_select_frame(XIIISelector* s) {
    XIIICell* const cell = s->frame_cell.get();
    if (!s->selecting || !cell || outside) return;
    const Point mouse = cursor_position();
    s->x = with_pixel(sprite::x_in_cell(s, mouse.x), s->start_x);
    s->y = with_pixel(sprite::y_in_cell(s, mouse.y), s->start_y);
    const auto [left, right] = std::minmax<int32_t>({s->x, s->start_x});
    const auto [top, bottom] = std::minmax<int32_t>({s->y, s->start_y});
    if (left == right || top == bottom) return hide(cell);
    const int32_t screen_width = platform::screen_width(), screen_height = platform::screen_height();
    const Span h(sprite::x_on_screen(s, left), sprite::x_on_screen(s, right), sprite::x_on_screen(s, s->left), s->width, screen_width);
    const Span v(sprite::y_on_screen(s, top), sprite::y_on_screen(s, bottom), sprite::y_on_screen(s, s->top), s->height, screen_height);
    if (!h.on_screen(screen_width) || !v.on_screen(screen_height)) return hide(cell);
    call(cell, XIIICell::kSetBounds, h.start, v.start, h.size(), v.size());
    if (!cell->animating) cell->force_animation();
    show_line(s->left_line.get(), h.start_visible, 0, 0);
    show_line(s->right_line.get(), h.end_visible, h.size() - 1, 0);
    show_line(s->top_line.get(), v.start_visible, 0, 0);
    show_line(s->bottom_line.get(), v.end_visible, 0, v.size() - 1);
}
namespace {
bool give_up(XIIISelector* s) {
    if (!s->selecting) return false;
    s->selecting = false;
    if (outside) outside->active = nullptr;
    hide(s->frame_cell.get());
    return true;
}
} // namespace
bool do_key_down(XIIISelector* s, Input* input) { return input->key == key::kEscape && give_up(s); }
bool do_mouse_down(XIIISelector* s, Input* input) {
    if (!s->mouse_inside || !(input->flags & key::kLeftButton)) return false;
    for (XIIINode* node = s->list ? s->list->first.get() : nullptr; node; node = node->next.get()) if (auto* const control = object_cast<XIIIControl>(node)) control::leave(control, nullptr);
    if (!s->selecting && s->can_select) {
        s->selecting = true;
        s->start_x = s->x = sprite::x_in_cell(s, input->x);
        s->start_y = s->y = sprite::y_in_cell(s, input->y);
        if (outside) *outside = {s, outside->number + 1};
    } else give_up(s);
    return true;
}
bool do_mouse_up(XIIISelector* s, Input* input) {
    if (!give_up(s)) return false;
    if (!s->frame_cell) return true;
    s->x = with_pixel(sprite::x_in_cell(s, input->x), s->start_x);
    s->y = with_pixel(sprite::y_in_cell(s, input->y), s->start_y);
    const auto [left, right] = std::minmax<int32_t>({s->x, s->start_x});
    const auto [top, bottom] = std::minmax<int32_t>({s->y, s->start_y});
    if (left == right || top == bottom) return true;
    call(s, XIIISelector::kDoSelect, left, top, right - left, bottom - top);
    call(s, XIIISelector::kOnSelect, left, top, right - left, bottom - top);
    return true;
}
bool do_mouse_leave(XIIISelector* s, Input*) { return give_up(s); }
} // namespace hgn::ui::selector
