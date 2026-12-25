#include "screens/scroll.h"
#include "screens/pages.h"
#include "screens/tables.h"
#include "ui/buttons.h"
#include "ui/control.h"
#include "ui/sprite.h"
#include <algorithm>

namespace hgn::screens {
namespace {
constexpr StoredText kUpShape{0x52e714, "mnmbtscrupC"}, kUpMask{0x52e720, "mnmbtscrup"}, kDownShape{0x52e6fc, "mnmbtscrdoC"}, kDownMask{0x52e708, "mnmbtscrdo"};
} // namespace

namespace slider {
namespace {
constexpr int32_t kFirst = 9, kEnds = 17, kKnobWidth = 8, kStep = 20;
int32_t last(const Slider* s) { return s->text_width - kEnds; }
void move_to(Slider* s, int32_t position) {
    s->position = std::min(std::max(position, kFirst), last(s));
    s->knob->set_location(s->left + s->position, s->top);
}
void move_and_tell(Slider* s, int32_t position) {
    move_to(s, position);
    menu::set_slider(s->setting, whole(double(s->position) / last(s) * 100.0));
}
} // namespace
Slider* construct(Slider* s, XIIICell* cell, int32_t setting) {
    construct_page(kProgram, s);
    use_table(s, tables::kSlider);
    sprite::set_uses_input(s, true);
    s->setting = setting;
    s->cell.value = guest::to_guest(cell);
    s->dragged = false;
    return s;
}
void on_populate(Slider* s) {
    XIIIPage* const knob = new_page();
    s->knob.value = guest::to_guest(knob);
    s->cell->append(knob);
    knob->create_from_picture(s->left + kFirst, s->top, GuestText("mnslide"), nullptr, true);
    leave_out_transparent(knob);
    knob->prevent_animation();
}
void on_prevent(Slider* s) { s->knob->prevent_animation(); }
void on_force(Slider* s) { s->knob->force_animation(); }
bool on_mouse_down(Slider* s, Input* input) {
    const int32_t x = input->x - s->left;
    if (x < s->position) move_and_tell(s, s->position - kStep);
    else if (x > s->position + kKnobWidth) move_and_tell(s, s->position + kStep);
    else {
        s->dragged = true;
        s->grip = x - s->position;
    }
    return true;
}
bool on_mouse_move(Slider* s, Input* input) {
    if (!s->dragged) return true;
    if (input->flags & key::kLeftButton) move_and_tell(s, input->x - s->grip - s->left);
    else s->dragged = false;
    return true;
}
bool on_mouse_up(Slider* s, Input*) {
    s->dragged = false;
    return true;
}
void set(Slider* s, int32_t percent) { move_to(s, whole(last(s) * 0.01 * percent)); }
} // namespace slider

namespace menu_scroll_bar {
namespace {
constexpr int32_t kButtonHeight = 9, kThumbHeight = 10, kUsed = 28; // kUsed: by both buttons and the thumb
ChangeButton* add_button(ScrollBar* b, const char* shape, const char* mask, int32_t by, int32_t x, int32_t y, Ptr<ChangeButton>* member) {
    ChangeButton* const button = create<ChangeButton, repeat_button::construct_change>();
    member->value = guest::to_guest(button);
    b->list->append(button);
    plate_button::set_up(button, b->panel.get(), shape, mask, false);
    repeat_button::set_change(button, by, int32_t(guest::to_guest(b)));
    button->delay = b->delay;
    button::set_up(button, x, y, true, shape, nullptr, nullptr, nullptr, nullptr, nullptr);
    button->prevent_animation();
    return button;
}
XIIIPage* construct_track(XIIIPage* p) { return panel_page::construct_clickable<tables::kClickPage>(p); }
} // namespace
void on_populate(ScrollBar* b) {
    struct Place { int32_t left, top, width; };
    port::Temporary<Place> place;
    b->length = 0;
    call(b, XIIISprite::kGetMaximumBounds, &place->left, &place->top, &place->width, reinterpret_cast<int32_t*>(&b->length), true, true);
    call(static_cast<Sequence*>(b->first.get())->first_frame()->graphic(), XIIIGraphicNode::kSetDefaultSourceKey);
    const int32_t left = place->left, top = place->top;
    add_button(b, kUpShape, kUpMask, -1, left, top, &b->up_button);
    add_button(b, kDownShape, kDownMask, 1, left, top + b->length - 7, &b->down_button);

    ClickPage* const track = static_cast<ClickPage*>(create<XIIIPage, construct_track, ClickPage>());
    b->track.value = guest::to_guest(track);
    b->list->append(track);
    track->target = guest::to_guest(b);
    port::Temporary<Color> color;
    *color = {250, 0, 255};
    track->create(left + 1, top + kButtonHeight, 9, b->length - 2 * kButtonHeight, &*color, nullptr, true);
    leave_out_transparent(track);
    track->prevent_animation();

    XIIIPage* const thumb = new_page();
    b->thumb.value = guest::to_guest(thumb);
    b->list->append(thumb);
    *color = kBlack;
    thumb->create(left + 1, top + kButtonHeight, 9, kThumbHeight, &*color, nullptr, true);
    thumb->prevent_animation();
    b->set_location(left, top + kButtonHeight);
}
void on_force(ScrollBar* b) { for (XIIIAnimator* const part : std::initializer_list<XIIIAnimator*>{b->up_button.get(), b->down_button.get(), b->track.get(), b->thumb.get()}) part->force_animation(); }
void on_prevent(ScrollBar* b) { for (XIIIAnimator* const part : std::initializer_list<XIIIAnimator*>{b->up_button.get(), b->down_button.get(), b->track.get(), b->thumb.get()}) part->prevent_animation(); }
void show_location(ScrollBar* b, float part) { b->thumb->set_location(b->left + 1, whole(double(b->length - kUsed) * part) + b->top); }
void scroll_lines(ScrollBar* b, int32_t lines) { call(b->scrolled.get(), ScrollCell::kScrollLines, lines); }
void click(ScrollBar* b, int32_t y) {
    const int32_t thumb = sprite::y_in_cell(b, b->thumb->top);
    if (y < thumb) call(b->scrolled.get(), ScrollCell::kScrollPages, -1);
    if (y > thumb) call(b->scrolled.get(), ScrollCell::kScrollPages, 1);
}
} // namespace menu_scroll_bar

namespace scroll_cell {
namespace {
void show_location(ScrollCell* c) {               // like the function of the bar, but the part is not rounded
    ScrollBar* const bar = c->bar.get();
    bar->thumb->set_location(bar->left + 1, whole(double(c->offset_y) / (c->virtual_height - c->height) * (bar->length - 28)) + bar->top);
}
void scroll_by(ScrollCell* c, int32_t pixels) {
    call(c, XIIICell::kScrollTo, int32_t(c->offset_x), c->offset_y + pixels);
    show_location(c);
}
} // namespace
void set_bar(ScrollCell* c, ScrollBar* bar) {
    c->line_height = 12;
    c->bar.value = guest::to_guest(bar);
}
void set_size(ScrollCell* c, int32_t width, int32_t lines, int32_t line_height, int32_t less) {
    c->line_height = line_height;
    const int32_t whole_height = line_height * lines;
    XIIICell::Own::set_virtual_size(c, width, whole_height - less);
    ScrollBar* const bar = c->bar.get();
    if (whole_height > c->height) {
        control::enable(bar);
        bar->force_animation();
        show_location(c);
    } else {
        control::disable(bar);
        bar->prevent_animation();
    }
}
void scroll_lines(ScrollCell* c, int32_t lines) { scroll_by(c, lines * 3); }
void scroll_pages(ScrollCell* c, int32_t pages) { scroll_by(c, pages * c->height / 2); }
void on_prevent(ScrollCell* c) { c->bar->prevent_animation(); }
void on_force(ScrollCell* c) { c->bar->force_animation(); }
} // namespace scroll_cell

namespace story {
namespace {
constexpr int32_t kEnd = -1000;
constexpr const char* kLines[] = {"HOOLIGANS - STORM OVER EUROPE\n", "\n", "\n", "CREDITZ:\n", " - SOL DUC\n", " - CRAPPER\n", " - PAUPER\n", " - TI TA TOFFEE\n", " - SLOPPY\n", " - MEUK\n", " - EN VELE ANDEREN\n",
    "\n", "\n", "\n", "\n", "\n", "THE PATH OF THE HOOLIGAN\n", "IS BESET(?) ON ALL SIDES BY THE TIRANY OF M.E.\n", "BLESSED IS HE, (BLABLABLA) FOR HE IS TRULY HIS\n", "BROTHERS KEEPER, AND THE FINDER OF LOST SOULS\n", "\n",
    "AND I WILL STRIKE DOWN UPON THEE, WITH GREAT\n", "AND THOU SHALT KNOW MY NAME IS THE LORD, AS I LAY MY\n", "VENGEANCE UPON THEE (OFZOIETS)\n"};
XIIIPage* construct_lines(XIIIPage* p) {
    construct_page(kProgram, p);
    use_table(p, tables::kStoryPage);
    return p;
}
} // namespace
Story* construct(Story* s) {
    construct_cell(kProgram, s);
    use_table(s, tables::kStory);
    s->bar.value = 0;
    return s;
}
void on_populate(Story* s) {
    call(s, XIIICell::kSetVirtualSize, 0x163, 2000);
    XIIIPage* const lines = create<XIIIPage, construct_lines>();
    s->lines.value = guest::to_guest(lines);
    s->append(lines);
    port::Temporary<Color> color;
    *color = kTransparent;
    lines->create(20, 0, 0x14f, 1000, &*color, the_menu()->font.get(), true);
    leave_out_transparent(lines);
    lines->prevent_animation();
    const GuestText empty("\n");
    for (int i = 0; i < 20; ++i) print(lines, empty);
    for (const char* const line : kLines) print(lines, GuestText(line));
    XIIIPage* const picture = new_page();
    s->picture.value = guest::to_guest(picture);
    s->append(picture);
    picture->create_from_picture(0, 0, GuestText("mntmp"), nullptr, true);
    leave_out_transparent(picture);
    picture->prevent_animation();
}
void on_prevent(Story* s) {
    s->lines->prevent_animation();
    s->picture->prevent_animation();
}
void on_force(Story* s) {
    s->lines->force_animation();
    s->picture->force_animation();
}
void on_select_frame(XIIIPage* p) { p->top == kEnd ? p->set_location(0, 0) : p->set_location(p->left, p->top - 5); }
} // namespace story
} // namespace hgn::screens
