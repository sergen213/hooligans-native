#pragma once
// XIIIFontNode: a picture for each letter, in files named like the font with the number of the letter behind.
#include "ui/calls.h"

namespace hgn::ui::font {
enum Slot : uint32_t { kSetHeight = XIIINode::kXIIINodeSlots, kSetSpaceWidth, kSetGap, kSetCellWidth, kSetInk, kSetPaper, kSetColors, kSetUnusedColor, kSetLetter };

XIIIFontNode* construct(XIIIFontNode*);
XIIIList* construct_list(XIIIList*);
XIIIFontNode* add(XIIIList* fonts, const char* name, int32_t height, int32_t space_width, int32_t gap, int32_t cell_width);

template <auto Member> int32_t set_measure(XIIIFontNode* f, int32_t value) { return value >= 0 ? f->*Member = value : f->*Member; }
template <auto Member> void set_color(XIIIFontNode* f, const Color* color) { f->*Member = *color; }
void set_colors(XIIIFontNode*, const Color*, const Color*, const Color*, const Color*, const Color*, const Color*, const Color* activated_ink, const Color* activated_paper, const Color* hilited_ink, const Color* hilited_paper,
    const Color* dimmed_ink, const Color* dimmed_paper, const Color*, const Color*);
void set_letter(XIIIFontNode*, uint8_t letter, XIIIGraphicNode*);
// Loads the letters from first to last, or only the first one when last is 0. The place is that of the picture in the letter.
void load(XIIIFontNode*, int32_t left, int32_t top, uint8_t first, uint8_t last);
void load_at(XIIIFontNode*, int32_t top, uint8_t first, uint8_t last);
void load_plain(XIIIFontNode*, uint8_t first, uint8_t last);

int32_t text_width(const XIIIFontNode*, const char* text, bool proportional);
// Draws one line. The letter with the number `marked` is underlined. Returns where the text ends, 0 when nothing was drawn.
int32_t draw_text(XIIIFontNode*, const char* text, XIIIGraphicNode* to, int32_t x, int32_t y, bool proportional, int32_t marked);
} // namespace hgn::ui::font
