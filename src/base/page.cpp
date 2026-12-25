#include "base/page.h"
#include "base/engine.h"
#include <algorithm>
#include <cstring>

namespace hgn::base {
namespace {
constexpr auto kThiscall = port::Convention::Thiscall;
constexpr port::Original<void(XIIIControl*)> kClearControl{"hooligans", 0x45e7f0, kThiscall}, kClearSprite{"hooligans", 0x461170, kThiscall};
constexpr port::Original<void(XIIIControl*, XIIIObject*)> kAbortControl{"hooligans", 0x45e880, kThiscall};
constexpr port::Original<XIIINode*(addr sequence, int32_t w, int32_t h, const platform::Color*, int32_t)> kAddFilledFrame{"hooligans", 0x466750, kThiscall};
void set_steps(XIIIScrollBar* bar, const XIIIFontNode* font) {
    port::virtual_call<void>(bar, XIIIScrollBar::kSetStep, int32_t(font->height));
    port::virtual_call<void>(bar, XIIIScrollBar::kSetPageStep, 2 * font->height);
}
} // namespace

void XIIIComplexControl::Own::do_clear(XIIIComplexControl* control) {
    control->end_reference_to(control->cascade_receiver.get());
    control->cascade_receiver.value = 0;
    kClearControl(control);
}
void XIIIComplexControl::Own::do_abort_reference_to(XIIIComplexControl* control, XIIIObject* object) {
    kAbortControl(control, object);
    if (object == control->cascade_receiver.get()) control->cascade_receiver.value = 0;
    else if (object == control->horizontal_bar.get()) control->horizontal_bar.value = 0;
    else if (object == control->vertical_bar.get()) control->vertical_bar.value = 0;
}

// ---- paper ---------------------------------------------------------------------------------------------
void XIIIPage::Own::do_clear(XIIIPage* page) {
    destroy_object(page->paper.get());
    page->paper.value = 0;
    port::virtual_call<void>(page, kSetBackground, 0);
    page->set_x(0);
    page->set_y(0);
    port::virtual_call<void>(page, kSetWrap, false);
    kClearSprite(page);
}
void XIIIPage::Own::do_abort_reference_to(XIIIPage* page, XIIIObject* object) {
    XIIIComplexControl::Own::do_abort_reference_to(page, object);
    if (object == page->paper.get()) page->paper.value = 0;
    if (object == page->background.get()) page->background.value = 0;
}
XIIIGraphicNode* XIIIPage::Own::set_paper(XIIIPage* page, XIIIGraphicNode* paper) {
    page->end_reference_to(page->paper.get());
    page->paper.value = guest::to_guest(paper);
    page->refer_to(paper);
    return page->paper.get();
}
addr XIIIPage::Own::create_paper(XIIIPage* page, int32_t w, int32_t h, const Color* color) { return kAddFilledFrame(page->add_sequence(0, -1), w, h, color, 1)->data; }
void XIIIPage::set_size_of_paper() {
    port::virtual_call<void>(this, kSetTextWidth, int32_t(paper->width), true);
    port::virtual_call<void>(this, kSetTextHeight, int32_t(paper->height), true);
}
void XIIIPage::set_new_paper(int32_t w, int32_t h, const Color* color) {
    port::virtual_call<void>(this, kSetPaper, port::virtual_call<addr>(this, kCreatePaper, w, h, color));
    set_size_of_paper();
}
void XIIIPage::set_background_file(const char* name) {
    const auto* const level = list ? static_cast<XIIILevel*>(list->list.get()) : nullptr;
    int32_t w = 128, h = 64;
    if (level) {
        port::virtual_call<void>(this, kSetBackground, level->graphics->add_file_at(name, 0, 0, false));
        if (background) { w = background->width; h = background->height; }
    }
    port::Temporary<Color> black;
    set_new_paper(w, h, &*black);
    set_x(background ? margin : 0);
    set_y(0);
    if (background) paper->copy(background.get(), 0, 0);
}
void XIIIPage::Own::clear_paper(XIIIPage* page) {
    page->set_x(page->margin);
    page->set_y(0);
    if (page->background) page->paper->copy(page->background.get(), 0, 0);
    else page->paper->fill();
}

// ---- size and scroll bars ------------------------------------------------------------------------------
void XIIIPage::Own::set_up_horizontal_bar(XIIIPage* page) { if (page->text_font) set_steps(page->horizontal_bar.get(), page->text_font.get()); }
void XIIIPage::Own::set_up_vertical_bar(XIIIPage* page) { if (page->text_font) set_steps(page->vertical_bar.get(), page->text_font.get()); }
void XIIIPage::Own::scroll_horizontal(XIIIPage* page, int32_t x) { page->offset_x = x < 0 ? 0 : -std::min<int32_t>(x, page->text_width); }
void XIIIPage::Own::scroll_vertical(XIIIPage* page, int32_t y) { page->offset_y = y < 0 ? 0 : -std::min<int32_t>(y, page->text_height); }
namespace {
int32_t set_text_size(XIIIPage* page, int32_t* size, int32_t wanted, int32_t visible, const port::Ptr<XIIIScrollBar>& bar, uint32_t create_bar, bool with_bar) {
    *size = std::max(wanted, visible);
    // Both directions look at the height of the paper. A bar needs more than one line.
    if (wanted > visible && !bar && with_bar && page->paper->height > page->text_font->height) port::virtual_call<void>(page, create_bar);
    if (bar) port::virtual_call<void>(bar.get(), XIIIScrollBar::kSetMaximum, *size - visible);
    return *size;
}
} // namespace
int32_t XIIIPage::Own::set_text_width(XIIIPage* p, int32_t w, bool with_bar) { return set_text_size(p, &p->text_width, w, p->paper->width, p->horizontal_bar, kCreateHorizontalBar, with_bar); }
int32_t XIIIPage::Own::set_text_height(XIIIPage* p, int32_t h, bool with_bar) { return set_text_size(p, &p->text_height, h, p->paper->height, p->vertical_bar, kCreateVerticalBar, with_bar); }
int32_t XIIIPage::Own::set_lines(XIIIPage* page, int32_t lines, bool with_bar) {
    port::virtual_call<void>(page, kSetTextHeight, page->text_font->height * lines, with_bar);
    return page->text_height / page->text_font->height;
}
void XIIIPage::Own::set_font(XIIIPage* page, XIIIFontNode* font) { page->text_font.value = font ? guest::to_guest(font) : the_engine()->font.value; }

// ---- making a page -------------------------------------------------------------------------------------
void XIIIPage::begin(int32_t* step, int32_t left, int32_t top, XIIIFontNode* font, bool with_proportional, uint32_t frames_per_pulse) {
    *step = 1;
    clear();
    *step = 2;
    port::virtual_call<void>(this, kSetLocation, left, top);
    port::virtual_call<void>(this, kSetFont, font);
    set_x(0);
    set_y(0);
    port::virtual_call<void>(this, kSetProportional, with_proportional);
    if (frames_per_pulse && default_frames_per_pulse == 1) port::virtual_call<void>(this, kSetFramesPerPulse, frames_per_pulse);
}
void XIIIPage::populate_all(int32_t* step) {
    *step = 3;
    port::virtual_call<void>(this, kDoPopulate);
    *step = 4;
    port::virtual_call<void>(this, kOnPopulate);
    *step = 6;
    port::virtual_call<void>(this, kOnActivate);
    *step = 7;
    port::virtual_call<void>(this, kDoActivate);
}
void XIIIPage::finish(int32_t* step) { populate_all(step); }
void XIIIPage::create(int32_t left, int32_t top, int32_t w, int32_t h, const Color* color, XIIIFontNode* font, bool with_proportional) {
    int32_t step;
    begin(&step, left, top, font, with_proportional, 0);
    set_new_paper(w, h, color);
    populate_all(&step);
}
void XIIIPage::create_black(int32_t left, int32_t top, int32_t w, int32_t h) {
    port::Temporary<Color> black;
    create(left, top, w, h, &*black, nullptr, true);
}
void XIIIPage::create_from_picture(int32_t left, int32_t top, const char* picture, XIIIFontNode* font, bool with_proportional) {
    int32_t step;
    begin(&step, left, top, font, with_proportional, 0);
    set_background_file(picture);
    populate_all(&step);
}

// ---- text ----------------------------------------------------------------------------------------------
bool XIIIPage::Own::is_part_of_word(XIIIPage*, char c) { return !(c == 0 || c == ' ' || (c >= '\t' && c <= '\v')); }
bool XIIIPage::Own::has_letter(XIIIPage* page, char c) { return c && (!page->is_part_of_word(c) || page->text_font->letters[uint8_t(c)]); }
int32_t XIIIPage::Own::next_x(XIIIPage* page, const XIIIGraphicNode* letter, int32_t x) {
    return letter ? (page->proportional ? letter->width : page->text_font->cell_width) + page->text_font->gap + x : x;
}
bool XIIIPage::Own::goes_over(XIIIPage* page, char c, int32_t* x) {
    XIIIGraphicNode* const letter = page->text_font->letters[uint8_t(c)].get();
    if (!letter) return false;
    *x = port::virtual_call<int32_t>(page, kNextX, letter, int32_t(*x));
    return *x >= page->text_width;
}
void XIIIPage::wrap_line() { if (wrap && x >= text_width) port::virtual_call<void>(this, kNewLine); }
void XIIIPage::Own::print_letter(XIIIPage* page, char c) {
    XIIIGraphicNode* const letter = page->text_font->letters[uint8_t(c)].get();
    if (!letter) return;
    int32_t next = port::virtual_call<int32_t>(page, kNextX, letter, int32_t(page->x));
    if (page->wrap && next >= page->text_width) {
        port::virtual_call<void>(page, kNewLine);
        next = port::virtual_call<int32_t>(page, kNextX, letter, int32_t(page->x));
    }
    page->paper->copy(letter, page->offset_x + page->text_font->gap + page->x, page->offset_y + page->y);
    const int32_t y = page->y;
    page->set_x(next);
    page->set_y(y);
}
void XIIIPage::Own::print_space(XIIIPage* page) {
    page->set_x(page->x + page->unit());
    page->wrap_line();
}
void XIIIPage::Own::print_tabulator(XIIIPage* page) {
    const int32_t step = page->unit() * page->tabulator;
    if (!step) return; // the original divides by zero
    page->set_x((page->x + step) / step * step);
    page->wrap_line();
}
void XIIIPage::Own::line_feed(XIIIPage* page) { page->set_y(page->y + page->text_font->height); }
void XIIIPage::Own::new_line(XIIIPage* page) {
    page->set_x(page->margin);
    page->set_y(page->y + page->text_font->height);
}
void XIIIPage::Own::put_character(XIIIPage* page, char c) {
    switch (c) {
    case 0: break;
    case ' ': port::virtual_call<void>(page, kPrintSpace); break;
    case '\t': port::virtual_call<void>(page, kPrintTabulator); break;
    case '\n': port::virtual_call<void>(page, kNewLine); break;
    case '\v': port::virtual_call<void>(page, kLineFeed); break;
    default: port::virtual_call<void>(page, kPrintLetter, c);
    }
}
int32_t XIIIPage::Own::print(XIIIPage* page, const char* text) {
    int32_t i = 0;
    for (; text[i]; ++i) {
        page->at_position(i);
        port::virtual_call<void>(page, kPutCharacter, text[i]);
    }
    page->at_position(i);
    return i;
}
int32_t XIIIPage::Own::print_escaped(XIIIPage* page, const char* text, char escape) {
    int32_t i = 0;
    for (bool left_out = false; text[i]; ++i) {
        left_out = !left_out && text[i] == escape;
        if (left_out) continue;
        page->at_position(i);
        port::virtual_call<void>(page, kPutCharacter, text[i]);
    }
    page->at_position(i);
    return i;
}
int32_t XIIIPage::Own::print_words(XIIIPage* page, const char* text) {
    const bool wrapped_before = page->wrap;
    port::virtual_call<void>(page, kSetWrap, true);
    int32_t i = 0;
    while (text[i]) {
        if (!page->is_part_of_word(text[i])) {
            page->at_position(i);
            port::virtual_call<void>(page, kPutCharacter, text[i++]);
            continue;
        }
        port::Temporary<int32_t> end;             // of the word
        *end = page->x;
        for (const char* c = text + i; page->is_part_of_word(*c); ++c) {
            if (!port::virtual_call<bool>(page, kGoesOver, *c, &*end)) continue;
            if (page->x) port::virtual_call<void>(page, kNewLine);
            break;
        }
        for (; page->is_part_of_word(text[i]); ++i) {
            page->at_position(i);
            port::virtual_call<void>(page, kPrintLetter, text[i]);
        }
    }
    page->at_position(i);
    port::virtual_call<void>(page, kSetWrap, wrapped_before);
    return i;
}
int32_t XIIIPage::Own::print_centered(XIIIPage* page, const char* text) {
    const int32_t length = int32_t(std::strlen(text));
    if (!length) return 0;
    page->set_x(0);
    page->set_y(0);
    const XIIIFontNode* const font = page->text_font.get();
    int32_t width = 0;
    for (const char* c = text; *c; ++c) {
        const XIIIGraphicNode* const letter = font->letters[uint8_t(*c)].get();
        if (!letter && *c != ' ') return page->print(text); // more than one line, for example
        width += letter && page->proportional ? letter->width : font->width_of_space(page->proportional);
    }
    if (width) {
        width += (length - 1) * font->gap;
        const int32_t y = page->text_height / 2 - font->height / 2;
        page->set_x(page->text_width / 2 - width / 2);
        page->set_y(y);
    }
    return page->print(text);
}

XIIIComplexControl* construct_complex_control(const Library& library, XIIIComplexControl* control) {
    port::Original<void(XIIIComplexControl*)>{library.module, 0x45e6d0, kThiscall}(control);
    control->table = library.at(library.complex_control);
    control->cascade_receiver.value = control->horizontal_bar.value = control->vertical_bar.value = 0;
    control->refresh_button.value = 0;
    return control;
}
XIIIPage* construct_page(const Library& library, XIIIPage* page) {
    construct_complex_control(library, page);
    page->table = library.at(library.page);
    page->paper.value = page->background.value = page->text_font.value = 0;
    page->x = page->y = page->offset_x = page->offset_y = page->text_width = page->text_height = page->margin = 0;
    page->tabulator = 4;
    page->proportional = true;
    page->wrap = false;
    return page;
}
} // namespace hgn::base
