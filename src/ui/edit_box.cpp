#include "ui/edit_box.h"
#include "ui/complex_control.h"
#include "ui/tables.h"
#include <algorithm>
#include <charconv>
#include <cstdio>
#include <cstring>

namespace hgn::ui::edit_box {
namespace {
int32_t length_of(const EditBox* e) { return int32_t(std::strlen(e->text)); }
void move_cursor(EditBox* e, int32_t position) { call<uint32_t>(e, EditBox::kSetPosition, position); }
} // namespace

EditBox* construct(EditBox* e) {
    construct_page(kProgram, e);
    use_table(e, tables::kEditBox);
    std::memset(e->text, 0, sizeof e->text);
    std::memset(e->places, 0, sizeof e->places);
    e->cursor.value = 0;
    e->cursor_x = e->cursor_y = e->position = 0;
    e->blink_period = e->blink_counter = 1;
    e->cursor_color = {};
    e->end_x = e->end_y = 0;
    e->wanted_x = -1;
    e->maximum_length = 0;
    e->cursor_hidden = e->recording = e->spaces = e->lines = e->redraw_text = false;
    e->cursor_was_hidden = e->tabulators = e->uses_keys = e->editable = true;
    sprite::set_uses_input(e, true);
    e->can_focus = true;
    control::set_usual_bevel(e);
    return e;
}
void do_clear(EditBox* e) {
    if (e->cursor && !e->cursor->name) destroy(e->cursor);
    e->redraw_text = false;
    XIIIPage::Own::do_clear(e);
}
void do_abort_reference_to(EditBox* e, XIIIObject* object) {
    XIIIPage::Own::do_abort_reference_to(e, object);
    forget(e->cursor, object);
}
void do_populate(EditBox* e) {
    const auto* const level = e->list ? static_cast<const XIIILevel*>(e->list->list.get()) : nullptr;
    if (!level) return;
    const XIIIFontNode* const font = e->text_font.get();
    call<addr>(e, EditBox::kSetCursor, level->graphics->add_filled(font->gap, font->height, &e->cursor_color, false, 0));
    call(e, EditBox::kSetSpaces, true);
    call(e, EditBox::kSetTabulators, 2 * font->height <= e->paper->height);
    call(e, EditBox::kSetLinesAllowed, bool(e->tabulators));
    call(e, EditBox::kSetUsesKeys, true);
    call(e, EditBox::kSetEditable, true);
    call<uint32_t>(e, EditBox::kSetMaximumLength, 0);
    control::enable(e);
}
void set_up(EditBox* e, int32_t left, int32_t top, int32_t width, int32_t height, int32_t blink_period, const Color* cursor_color, const Color* paper, XIIIFontNode* font, bool proportional) {
    ListPopulation population(e);
    e->begin(&population.step, left, top, font, proportional, 6);
    call(e, EditBox::kSetCursorColor, cursor_color);
    call(e, EditBox::kSetBlinkPeriod, blink_period);
    e->set_new_paper(width, height, paper);
    e->finish(&population.step);
}
uint32_t set_maximum_length(EditBox* e, uint32_t length) {
    e->maximum_length = length <= EditBox::kSize ? int32_t(length) : 0;
    return uint32_t(e->maximum_length);
}

// ---- drawing -------------------------------------------------------------------------------------------
void do_select_frame(EditBox* e) {
    if (!--e->blink_counter) {
        e->cursor_hidden = !e->cursor_hidden;
        e->blink_counter = e->blink_period;
    }
    if (e->changed || e->redraw_text || (e->focused && e->cursor_hidden != e->cursor_was_hidden)) {
        call(e, EditBox::kShowText);
        call(e, EditBox::kCutText);
        update(e);
        call(e, EditBox::kFindCursor);
        if (!e->cursor_hidden && e->cursor && e->focused) e->paper->copy(e->cursor.get(), e->cursor_x + e->offset_x, e->cursor_y + e->offset_y);
        if (e->changed) {
            call(e, XIIIControl::kSetChanged, false);
            call(e, XIIIControl::kOnChange);
            complex_control::scroll_in_view(e);
        }
        e->redraw_text = false;
        if (e->changed) call(e, XIIIControl::kSetChanged, false);
    }
    e->cursor_was_hidden = e->cursor_hidden;
}
void do_enter(EditBox* e, XIIIControl*) { call(e, EditBox::kSetBlinkPeriod, int32_t(e->blink_period)); }
void do_leave(EditBox* e, XIIIControl*) { e->redraw_text = true; }
void show_text(EditBox* e) {
    XIIIPage::Own::clear_paper(e);
    call(e, EditBox::kSetRecording, true);
    call<int32_t>(e, e->lines ? XIIIPage::kPrintWords : XIIIPage::kPrint, e->text);
    call(e, EditBox::kSetRecording, false);
    e->end_x = e->x;
    e->end_y = e->y;
}
void cut_text(EditBox* e) {
    port::Temporary<int32_t> last_line;
    if (call<bool>(e, EditBox::kGetLastLine, &*last_line)) return;
    int32_t i = length_of(e);
    for (; i >= 0 && e->places[i].y > *last_line; --i) e->text[i] = 0;
    if (i >= 0) e->text[i] = 0;                   // and the last one that would fit
    e->position = std::min<int32_t>(e->position, length_of(e));
    call(e, EditBox::kShowText);
}
void update(EditBox* e) {
    call(e, EditBox::kDoUpdate);
    call(e, EditBox::kOnUpdate);
}
void on_position(EditBox* e, uint32_t index, int32_t x, int32_t y) {
    if (e->recording && index < EditBox::kSize) e->places[index] = {x, y};
    if (e->wrap || !e->text_font) return;
    const int32_t end = x + e->text_font->gap;
    if (end > e->text_width) call<int32_t>(e, XIIIPage::kSetTextWidth, end, true);
}
void scroll_horizontal(EditBox* e, int32_t x) {
    XIIIPage::Own::scroll_horizontal(e, x);
    e->redraw_text = true;
}
void scroll_vertical(EditBox* e, int32_t y) {
    XIIIPage::Own::scroll_vertical(e, y);
    e->redraw_text = true;
}
namespace {
// One direction: `end` is behind the letter at the cursor, `size` that of the paper, `offset` how far it is scrolled now, 0 or less.
void scroll_to_cursor(int32_t* to, int32_t cursor, int32_t end, int32_t size, int32_t offset, bool has_bar, const int32_t* cursor_size, bool only_start) {
    if (*to >= 0) {
        const bool visible = cursor >= *to && (only_start ? cursor : end) < *to + size;
        *to = visible ? -1 : (end - 1) / size * size;
    }
    if (has_bar || !cursor_size) return;
    if (cursor >= size + offset - *cursor_size) *to = *cursor_size + cursor - size;
    else if (cursor < size && offset) *to = 0;
    if (*to < 0) *to = 0;
}
} // namespace
bool do_scroll_in_view(EditBox* e, int32_t* x, int32_t* y) {
    const XIIIGraphicNode *const letter = e->text_font->letters[uint8_t(e->text[e->position])].get(), *const paper = e->paper.get(), *const cursor = e->cursor.get();
    const int32_t cursor_width = cursor ? cursor->width : 0, cursor_height = cursor ? cursor->height : 0;
    scroll_to_cursor(x, e->cursor_x, e->cursor_x + (letter ? letter->width : 0), paper->width, e->offset_x, bool(e->horizontal_bar), cursor ? &cursor_width : nullptr, true);
    scroll_to_cursor(y, e->cursor_y, e->cursor_y + e->text_font->height, paper->height, e->offset_y, bool(e->vertical_bar), cursor ? &cursor_height : nullptr, false);
    return *x >= 0 || *y >= 0;
}

// ---- cursor --------------------------------------------------------------------------------------------
XIIIGraphicNode* set_cursor(EditBox* e, XIIIGraphicNode* graphic) { return change_reference(e, e->cursor, graphic); }
void set_cursor_color(EditBox* e, const Color* color) {
    if (e->cursor) e->cursor->fill_with(color);
    e->cursor_color = *color;
}
void set_blink_period(EditBox* e, int32_t period) {
    e->cursor_hidden = false;
    e->cursor_was_hidden = true;
    e->blink_counter = e->blink_period = std::max(period, 1);
}
uint32_t set_position(EditBox* e, uint32_t position) {
    if (int32_t(position) < 0) position = 0;
    else if (position >= EditBox::kSize) position = EditBox::kSize - 1;
    if (position != uint32_t(e->position)) control::change(e);
    e->position = int32_t(position);
    return position;
}
void find_cursor(EditBox* e) {
    call(e, EditBox::kSetCursorX, int32_t(e->places[e->position].x));
    call(e, EditBox::kSetCursorY, int32_t(e->places[e->position].y));
}
void put_cursor_at(EditBox* e, int32_t x, int32_t y) {
    const int32_t line = y / e->text_font->height * e->text_font->height, length = length_of(e);
    for (int32_t i = 0; i <= length; ++i)
        for (; i <= length && e->places[i].y == line; ++i) {
            move_cursor(e, i);
            if (e->places[i].x >= x) return;
        }
}

// ---- text ----------------------------------------------------------------------------------------------
bool get_last_line(EditBox* e, int32_t* y) {
    const int32_t height = e->text_font->height;
    *y = e->text_height / height * height - height;
    return e->end_y <= *y;
}
bool is_full(EditBox* e) {
    if (e->maximum_length > 0) return e->position >= e->maximum_length;
    port::Temporary<int32_t> last_line;
    if (!call<bool>(e, EditBox::kGetLastLine, &*last_line)) return true;
    if (*last_line != e->end_y) return false;
    const XIIIFontNode* const font = e->text_font.get();
    const int32_t widest = std::max<int32_t>(font->cell_width, e->tabulators ? (font->space_width + font->gap) * e->tabulator : 0);
    return e->end_x >= e->text_width - widest;
}
char insert(EditBox* e, char c) {
    if (!call<bool>(e, XIIIPage::kHasLetter, c) || call<bool>(e, EditBox::kIsFull)) return 0;
    const int32_t at = e->position, behind = int32_t(EditBox::kSize) - 1 - at;
    if (at > length_of(e) || behind <= 0) return 0;
    if (behind > 1) std::memmove(e->text + at + 1, e->text + at, size_t(behind));
    e->text[at] = c;
    e->text[EditBox::kSize - 1] = 0;
    control::change(e);
    move_cursor(e, e->position + 1);
    return c;
}
bool delete_character(EditBox* e) {
    const int32_t at = e->position, behind = int32_t(EditBox::kSize) - 1 - at;
    if (!e->text[at] || behind < 1) return false;
    if (behind > 1) std::memmove(e->text + at, e->text + at + 1, size_t(behind));
    e->text[EditBox::kSize - 1] = 0;
    control::change(e);
    return true;
}
bool delete_before(EditBox* e) {
    if (e->position <= 0) return false;
    move_cursor(e, e->position - 1);
    if (call<bool>(e, EditBox::kDelete)) return true;
    move_cursor(e, e->position + 1);
    return false;
}
void clear_text(EditBox* e) {
    e->text[0] = 0;
    move_cursor(e, 0);
    control::change(e);
}
void synchronize(EditBox* e) { call(e, EditBox::kDoSynchronize); }
void do_synchronize(EditBox* e) {
    move_cursor(e, length_of(e));
    control::change(e);
}
const char* set_text(EditBox* e, const char* text) {
    const size_t length = strnlen(text, EditBox::kSize); // a text that is too long has no end, as in the original
    std::memmove(e->text, text, length);
    std::memset(e->text + length, 0, EditBox::kSize - length);
    synchronize(e);
    return text;
}
const char* assign_chars(EditBox* e, const char* text) {
    if (text) return set_text(e, text);
    call(e, XIIIPage::kClearPaper);           // clear_text()
    return nullptr;
}
Text* assign_text(EditBox* e, Text* result, char* data, int32_t capacity, int32_t length) { // the value belongs to this function
    Text value{{guest::to_guest(data)}, capacity, length};
    call<addr>(e, EditBox::kAssignChars, value.data.get());
    result->construct();
    result->assign(value);
    value.clear();
    return result;
}
uint32_t assign_unsigned(EditBox* e, uint32_t value) {
    std::snprintf(e->text, sizeof e->text, "%u", value);
    synchronize(e);
    return value;
}
int32_t assign_integer(EditBox* e, int32_t value) {
    std::snprintf(e->text, sizeof e->text, "%i", value);
    synchronize(e);
    return value;
}
double assign_double(EditBox* e, double value, int32_t digits, int32_t decimals) {
    // The original means a number with so many digits, but writes both numbers behind the value.
    if (digits > 0 && decimals > 0) std::snprintf(e->text, sizeof e->text, "%f%i.%i", value, digits, decimals);
    else std::snprintf(e->text, sizeof e->text, "%f", value);
    synchronize(e);
    return value;
}
char* copy_text(EditBox* e, char* to) { return to ? std::strcpy(to, e->text) : nullptr; }
Text* get_text(EditBox* e, Text* result) {
    Text copy;
    copy.construct();
    copy.assign(e->text);
    result->construct();
    result->assign(copy);
    copy.clear();
    return result;
}
namespace {
const char* skip_spaces(const char* text) { return text + std::strspn(text, " \t\n\v\f\r"); }
} // namespace
int32_t get_integer(EditBox* e) {
    const char* text = skip_spaces(e->text);
    const bool negative = *text == '-';
    if (*text == '-' || *text == '+') ++text;
    uint32_t value = 0;                           // a number that is too large goes round
    for (; *text >= '0' && *text <= '9'; ++text) value = value * 10 + uint32_t(*text - '0');
    return int32_t(negative ? 0 - value : value);
}
double get_double(EditBox* e) {
    const char* text = skip_spaces(e->text);
    const bool negative = *text == '-';
    if (*text == '-' || *text == '+') ++text;
    double value = 0;
    if ((*text >= '0' && *text <= '9') || *text == '.') std::from_chars(text, text + std::strlen(text), value);
    return negative ? -value : value;
}

// ---- input ---------------------------------------------------------------------------------------------
namespace {
void go_up(EditBox* e) {
    if (e->wanted_x < 0) e->wanted_x = e->places[e->position].x;
    const int32_t from = e->places[e->position].y;
    int32_t i = e->position - 1;
    while (i >= 0 && e->places[i].y >= from) --i;
    for (const int32_t line = i >= 0 ? int32_t(e->places[i].y) : 0; i >= 0 && e->places[i].y == line; --i) {
        move_cursor(e, i);
        if (e->places[i].x <= e->wanted_x) return;
    }
}
void go_down(EditBox* e, int32_t length) {
    if (e->wanted_x < 0) e->wanted_x = e->places[e->position].x;
    const int32_t from = e->places[e->position].y;
    int32_t i = e->position + 1;
    while (i <= length && e->places[i].y <= from) ++i;
    for (const int32_t line = i <= length ? int32_t(e->places[i].y) : 0; i <= length && e->places[i].y == line; ++i) {
        move_cursor(e, i);
        if (e->places[i].x >= e->wanted_x) return;
    }
}
void go_along_line(EditBox* e, int32_t length, int32_t step) { // to its start or its end
    const int32_t line = e->places[e->position].y;
    for (int32_t i = e->position + step; (step < 0 ? i >= 0 : i <= length) && e->places[i].y == line; i += step) move_cursor(e, i);
}
} // namespace
bool do_key_down(EditBox* e, Input* input) {
    const uint32_t key = input->key, modifiers = input->flags & key::kModifiers;
    const bool is_tabulator = e->focused && !modifiers && key == key::kTab && e->tabulators;
    const bool done = is_tabulator || control::do_key_down(e, input);
    if (!e->focused || !e->uses_keys || (modifiers && key != key::kEnter)) return done;
    if (key != key::kUp && key != key::kDown) e->wanted_x = -1;
    const int32_t length = length_of(e);
    switch (key) {
    case key::kTab: if (e->tabulators && e->editable) call<bool>(e, EditBox::kInsert, '\t'); return true;
    case key::kEnter:
        if ((modifiers || e->lines) && modifiers != key::kShift) return done;
        control::accept(e);
        control::execute(e);
        return true;
    case key::kEscape: control::reject(e); return true;
    case key::kPageUp: move_cursor(e, 0); return true;
    case key::kPageDown: move_cursor(e, length); return true;
    case key::kEnd: go_along_line(e, length, 1); return true;
    case key::kHome: go_along_line(e, length, -1); return true;
    case key::kLeft: if (e->position > 0) move_cursor(e, e->position - 1); return true;
    case key::kRight: if (e->position < length) move_cursor(e, e->position + 1); return true;
    case key::kUp: go_up(e); return true;
    case key::kDown: go_down(e, length); return true;
    case key::kDelete: call<bool>(e, EditBox::kDelete); return true;
    }
    return done;
}
bool do_key_press(EditBox* e, Input* input) {
    if (!e->focused || !e->editable) return false;
    e->wanted_x = -1;
    switch (input->key) {
    case 0: case '\t': case '\v': break;          // the tabulator is a key
    case '\b': call<bool>(e, EditBox::kDeleteBefore); break;
    case '\r': if (e->lines) call<bool>(e, EditBox::kInsert, '\n'); break;
    case ' ': if (e->spaces) call<bool>(e, EditBox::kInsert, ' '); break;
    default: call<bool>(e, EditBox::kInsert, char(input->key));
    }
    return true;
}
bool do_mouse_click(EditBox* e, Input* input) {
    const bool done = control::do_mouse_click(e, input);
    if (!e->focused || !e->mouse_inside) return done;
    control::accept(e);
    return true;
}
bool do_mouse_double_click(EditBox* e, Input* input) {
    const bool done = control::do_mouse_double_click(e, input);
    if (!e->focused || !e->mouse_inside) return done;
    control::execute(e);
    return true;
}
bool do_mouse_down(EditBox* e, Input* input) {
    const bool done = control::do_mouse_down(e, input);
    if (!e->focused || !e->mouse_inside) return done;
    call(e, EditBox::kPutCursorAt, sprite::x_in_cell(e, input->x) - e->left - e->offset_x, sprite::y_in_cell(e, input->y) - e->top - e->offset_y);
    return true;
}
} // namespace hgn::ui::edit_box
