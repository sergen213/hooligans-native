#include "ui/fonts.h"
#include "base/debug.h"
#include "ui/tables.h"
#include <algorithm>
#include <cstdio>
#include <cstring>

namespace hgn::ui::font {
XIIIFontNode* construct(XIIIFontNode* f) {
    construct_xiii_node(kProgram, f);
    use_table(f, tables::kFont);
    std::ranges::fill(f->letters, port::Ptr<XIIIGraphicNode>{});
    f->height = f->space_width = f->gap = f->cell_width = 0;
    f->ink = f->unused = {};
    f->paper = the_engine()->transparent_color;
    constexpr Color kDefaults[XIIIFontNode::kColors] = {{255, 255, 255}, {127, 0, 0}, {0, 255, 255}, {255, 0, 0}, {127, 127, 127}, {63, 0, 0}, // nothing reads these
        {127, 0, 0}, {175, 175, 175}, {255, 0, 0}, {207, 207, 207}, {175, 175, 175}, {143, 143, 143}, {223, 223, 223}, {255, 255, 255}};
    std::copy(std::begin(kDefaults), std::end(kDefaults), f->colors);
    return f;
}
XIIIList* construct_list(XIIIList* list) {
    construct_xiii_list(kProgram, list);
    use_table(list, tables::kFontList);
    XIIIList::Own::set_unique(list, true);
    return list;
}
XIIIFontNode* add(XIIIList* fonts, const char* name, int32_t height, int32_t space_width, int32_t gap, int32_t cell_width) {
    auto* const f = static_cast<XIIIFontNode*>(fonts->add_named(name));
    if (!f) return nullptr;
    call(f, kSetHeight, height);
    call(f, kSetSpaceWidth, space_width);
    call(f, kSetGap, gap);
    call(f, kSetCellWidth, cell_width);
    port::Temporary<Color> black;
    call(f, kSetInk, &*black);
    return f;
}
void set_colors(XIIIFontNode* f, const Color* c0, const Color* c1, const Color* c2, const Color* c3, const Color* c4, const Color* c5, const Color* activated_ink, const Color* activated_paper, const Color* hilited_ink,
    const Color* hilited_paper, const Color* dimmed_ink, const Color* dimmed_paper, const Color* c12, const Color* c13) {
    Color* to = f->colors;
    for (const Color* const color : {c0, c1, c2, c3, c4, c5, activated_ink, activated_paper, hilited_ink, hilited_paper, dimmed_ink, dimmed_paper, c12, c13}) *to++ = *color;
}
void set_letter(XIIIFontNode* f, uint8_t letter, XIIIGraphicNode* graphic) { f->letters[letter].value = guest::to_guest(graphic); }
void load(XIIIFontNode* f, int32_t left, int32_t top, uint8_t first, uint8_t last) {
    XIIIGraphicList* const graphics = the_engine()->graphics.get();
    if (!f->name || !graphics)
        return debug("XIIIFontNode::LoadFont() Cannot load characters (Name={}, Left={}, Top={}, First={:02X}, Last={:02X})\n", f->name ? f->name.get() : "(null)", left, top, uint32_t(int8_t(first)), uint32_t(int8_t(last)));
    if (!last) last = first;
    struct FileName { char text[260]; };
    port::Temporary<FileName> file;
    const uint8_t end = std::max(first, last);
    for (uint8_t letter = std::min(first, last); letter && letter <= end; ++letter) { // there is no letter 0, and none behind 255
        std::snprintf(file->text, sizeof file->text, "%s%02X", f->name.get(), letter);
        XIIIGraphicNode* const graphic = graphics->add_file_at(file->text, left, top, false);
        set_letter(f, letter, graphic);
        if (graphic) call(graphic, XIIIGraphicNode::kSetDefaultSourceKey);
    }
}
void load_at(XIIIFontNode* f, int32_t top, uint8_t first, uint8_t last) { load(f, 0, top, first, last); }
void load_plain(XIIIFontNode* f, uint8_t first, uint8_t last) { load(f, 0, 0, first, last); }

int32_t text_width(const XIIIFontNode* f, const char* text, bool proportional) {
    int32_t width = 0;
    for (; text && *text; ++text) {
        const XIIIGraphicNode* const letter = f->letters[uint8_t(*text)].get();
        // A mistake of the original: every space is as wide as in proportional text.
        if (*text == ' ') width += f->space_width + f->gap;
        else if (letter) width += (proportional ? letter->width : f->cell_width) + f->gap;
    }
    return width;
}
int32_t draw_text(XIIIFontNode* f, const char* text, XIIIGraphicNode* to, int32_t left, int32_t y, bool proportional, int32_t marked) {
    if (!to || !text) return 0;
    int32_t x = left;
    for (int32_t i = 0; text[i]; ++i) {
        XIIIGraphicNode* const letter = f->letters[uint8_t(text[i])].get();
        if (text[i] == ' ') x += f->width_of_space(proportional) + f->gap;
        else if (letter) {
            to->copy(letter, x, y);
            if (const int32_t line = y - 1 + f->height; i == marked && line < to->height) {
                to->create_lock();
                platform::select_pixel_at(to->canvas, x, line);
                to->pen_color = platform::convert_rgb(&f->ink);
                platform::next_line(to->canvas, letter->width, 0, to->pen_color);
                to->release_lock();
            }
            x += (proportional ? letter->width : f->cell_width) + f->gap;
        }
    }
    return x == left ? 0 : x;
}
} // namespace hgn::ui::font
