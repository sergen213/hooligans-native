#pragma once
// XIIIPage: a sheet of paper on which text is written letter by letter, with scroll bars when the paper is larger than its place.
#include "base/control.h"
#include "base/graphic.h"

namespace hgn::base {
#pragma pack(push, 1)
struct XIIIFontNode : XIIINode {                  // the data of a letter is its picture; src/ui has the functions
    static constexpr std::string_view kType = ".?AVXIIIFontNode@@";
    port::Ptr<XIIIGraphicNode> letters[256];
    int32_t height, space_width;
    int32_t gap;                                  // between two letters
    int32_t cell_width;                           // of all letters in text that is not proportional
    platform::Color ink, paper;                   // of the letters as they are in the files
    enum Colors { kUnusedColors = 6, kActivated = 6, kHilited = 8, kDimmed = 10, kColors = 14 }; // ink and paper of a label for each state
    platform::Color colors[kColors];
    platform::Color unused;

    int32_t width_of_space(bool proportional) const { return proportional ? space_width : cell_width; }
};
static_assert(sizeof(XIIIFontNode) == 0x46b);

struct XIIIComplexControl : XIIIControl {
    static constexpr std::string_view kType = ".?AVXIIIComplexControl@@";
    enum Slot : uint32_t {
        kSetCascadeSender = kXIIIControlSlots, kDoCascade, kSlot331, kDoRefresh, kSetUpHorizontalBar, kSetHorizontalBar, kNewHorizontalBar, kScrollHorizontal,
        kSetUpVerticalBar, kSetVerticalBar, kNewVerticalBar, kScrollVertical, kDoScrollInView, kSetUpRefreshButton, kSetRefreshButton, kNewRefreshButton, kSetCascadeReceiver, kSlot346,
        kCreateHorizontalBar, kCreateVerticalBar, kPlaceRefreshButton, kCreateRefreshButton, kOnCascade, kSlot352, kOnScrollHorizontal, kOnScrollVertical, kOnScrollInView, kOnRefresh,
        kXIIIComplexControlSlots
    };

    port::Ptr<XIIIComplexControl> cascade_receiver; // is told when this one changes
    port::Ptr<XIIIButton> refresh_button;
    port::Ptr<XIIIScrollBar> horizontal_bar, vertical_bar;

    struct Own {
        static void do_clear(XIIIComplexControl*);
        static void do_abort_reference_to(XIIIComplexControl*, XIIIObject*);
    };
};
static_assert(sizeof(XIIIComplexControl) == 0x128);

struct XIIIPage : XIIIComplexControl {
    static constexpr std::string_view kType = ".?AVXIIIPage@@";
    using Color = platform::Color;
    enum Slot : uint32_t {
        kSetPaper = kXIIIComplexControlSlots, kSetBackground, kIsPartOfWord, kHasLetter, kNextX, kGoesOver, kOnPosition, kCreatePaper, kSetFont, kSetX, kSetY, kSetTextWidth, kSetTextHeight,
        kSetMargin, kSetLines, kSetTabulator, kSetProportional, kSetWrap, kPrintLetter, kPrintSpace, kPrintTabulator, kLineFeed, kNewLine, kPutCharacter, kPrintEscaped, kPrint, kPrintWords,
        kPrintCentered, kClearPaper, kXIIIPageSlots
    };

    port::Ptr<XIIIGraphicNode> paper, background;
    port::Ptr<XIIIFontNode> text_font;
    int32_t x, y;                                 // of the next letter
    int32_t offset_x, offset_y;                   // 0 or less: how far the paper is scrolled
    int32_t text_width, text_height;              // at least as large as the paper
    int32_t margin, tabulator;                    // tabulator: in spaces
    bool proportional, wrap;                      // wrap: a line that is too long goes on below

    // The step is for the message about an exception.
    void begin(int32_t* step, int32_t left, int32_t top, XIIIFontNode* font, bool proportional, uint32_t frames_per_pulse);
    void finish(int32_t* step);
    void create(int32_t left, int32_t top, int32_t w, int32_t h, const Color* color, XIIIFontNode* font, bool proportional);
    void create_black(int32_t left, int32_t top, int32_t w, int32_t h);
    void create_from_picture(int32_t left, int32_t top, const char* picture, XIIIFontNode* font, bool proportional);
    void set_new_paper(int32_t w, int32_t h, const Color* color);
    void set_background_file(const char* name);
    int32_t print(const char* text) { return port::virtual_call<int32_t>(this, kPrint, text); }

    struct Own {
        static void do_clear(XIIIPage*);
        static void do_abort_reference_to(XIIIPage*, XIIIObject*);
        static void set_up_horizontal_bar(XIIIPage*);
        static void set_up_vertical_bar(XIIIPage*);
        static void scroll_horizontal(XIIIPage*, int32_t);
        static void scroll_vertical(XIIIPage*, int32_t);
        static XIIIGraphicNode* set_paper(XIIIPage*, XIIIGraphicNode*);
        static bool is_part_of_word(XIIIPage*, char c); // not a space
        static bool has_letter(XIIIPage*, char c);
        static int32_t next_x(XIIIPage*, const XIIIGraphicNode* letter, int32_t x);
        static bool goes_over(XIIIPage*, char c, int32_t* x); // over the end of the line
        static addr create_paper(XIIIPage*, int32_t w, int32_t h, const Color*);
        static void set_font(XIIIPage*, XIIIFontNode*); // null: that of the engine
        static void set_x(XIIIPage* p, int32_t x) { p->x = x; }
        static void set_y(XIIIPage* p, int32_t y) { p->y = y; }
        static int32_t set_text_width(XIIIPage*, int32_t w, bool with_bar);
        static int32_t set_text_height(XIIIPage*, int32_t h, bool with_bar);
        static int32_t set_margin(XIIIPage* p, int32_t v) { return v > 0 ? p->margin = v : p->margin; }
        static int32_t set_lines(XIIIPage*, int32_t lines, bool with_bar);
        static int32_t set_tabulator(XIIIPage* p, int32_t v) { return v > 0 ? p->tabulator = v : p->tabulator; }
        static void set_proportional(XIIIPage* p, bool on) { p->proportional = on; }
        static void set_wrap(XIIIPage* p, bool on) { p->wrap = on; }
        static void print_letter(XIIIPage*, char c);
        static void print_space(XIIIPage*);
        static void print_tabulator(XIIIPage*);
        static void line_feed(XIIIPage*);
        static void new_line(XIIIPage*);
        static void put_character(XIIIPage*, char c);
        static int32_t print_escaped(XIIIPage*, const char* text, char escape); // leaves out one `escape` in front of another character
        static int32_t print(XIIIPage*, const char* text);
        static int32_t print_words(XIIIPage*, const char* text); // words that do not fit begin in the next line
        static int32_t print_centered(XIIIPage*, const char* text);
        static void clear_paper(XIIIPage*);
    };

private:
    int32_t unit() const { return text_font->gap + text_font->width_of_space(proportional); }
    void set_x(int32_t value) { port::virtual_call<void>(this, kSetX, value); }
    void set_y(int32_t value) { port::virtual_call<void>(this, kSetY, value); }
    bool is_part_of_word(char c) { return port::virtual_call<bool>(this, kIsPartOfWord, c); }
    void at_position(int32_t index) { port::virtual_call<void>(this, kOnPosition, index, int32_t(x), int32_t(y)); }
    void set_size_of_paper();
    void wrap_line();
    void populate_all(int32_t* step);
};
static_assert(sizeof(XIIIPage) == 0x156);
#pragma pack(pop)

XIIIComplexControl* construct_complex_control(const Library&, XIIIComplexControl*);
XIIIPage* construct_page(const Library&, XIIIPage*);
} // namespace hgn::base
