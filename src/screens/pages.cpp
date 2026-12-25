#include "screens/pages.h"
#include "screens/lists.h"
#include "screens/plate_button.h"
#include "screens/scroll.h"
#include "screens/tables.h"
#include "ui/control.h"
#include "ui/fonts.h"
#include "ui/sequence.h"
#include "ui/sprite.h"
#include <cstring>
#include <numbers>

namespace hgn::screens {
namespace file_list {
FileListPage* construct(FileListPage* p, const char* title, const char* file, uint32_t index, const char* text) {
    construct_page(kProgram, p);
    use_table(p, tables::kFileListPage);
    sprite::set_uses_input(p, true);
    // The original makes a page and destroys it at once. Its body stays behind on the heap and still names the page as its owner, therefore
    // the page lies at the same place of the stack.
    struct Locals { uint8_t others[8]; XIIIPage page; };
    port::Temporary<Locals> locals;
    construct_page(kProgram, &locals->page);
    port::Original<void(XIIIPage*)>{"hooligans", 0x45c3c0, port::Convention::Thiscall}(&locals->page);
    std::strcpy(p->file, file);
    std::strcpy(p->title, title);
    p->index = index;
    std::strcpy(p->text, text);
    p->chosen = p->hovered = false;
    p->press_sound = 0;
    return p;
}
FileListPage* chosen(XIIICell* list) {
    for (XIIINode* n = list->first.get(); n; n = n->next.get()) if (auto* const p = object_cast<FileListPage>(n); p && p->chosen) return p;
    return nullptr;
}
char* chosen_file(XIIICell* list) { FileListPage* const p = chosen(list); return p ? p->file : nullptr; }
char* chosen_title(XIIICell* list) { FileListPage* const p = chosen(list); return p ? p->title : nullptr; }
char* chosen_text(XIIICell* list) { FileListPage* const p = chosen(list); return p ? p->text : nullptr; }
uint32_t chosen_index(XIIICell* list) { const FileListPage* const p = chosen(list); return p ? p->index : 0; }
void release(FileListPage* p) {
    p->chosen = false;
    highlight(p, p->paper.get(), false);
}
bool on_mouse_leave(FileListPage* p, Input*) {
    if (!p->chosen && p->hovered) {
        p->hovered = false;
        highlight(p, p->paper.get(), false);
    }
    return true;
}
bool on_mouse_click(FileListPage* p, Input*) {
    if (!p->mouse_inside) return false;
    for (XIIINode* n = p->list->first.get(); n; n = n->next.get()) if (auto* const other = object_cast<FileListPage>(n)) release(other);
    highlight(p, p->paper.get(), true);
    p->chosen = true;
    if (the_menu()->page == HGMenuLevel::kCreate) menu::go_to_page(HGMenuLevel::kCreateReady);
    return false;
}
bool on_mouse_double_click(FileListPage* p, Input* input) { return call<bool>(p, XIIISprite::kOnMouseClick, input); }
bool do_mouse_down(FileListPage* p, Input* input) {
    if (!p->focused) {
        play(p->press_sound);
        the_engine()->timer();
    }
    return control::do_mouse_down(p, input);
}
} // namespace file_list

namespace option_box {
OptionBox* construct(OptionBox* b, XIIICell* cell, int32_t option, bool on) {
    construct_page(kProgram, b);
    use_table(b, tables::kOptionBox);
    sprite::set_uses_input(b, true);
    b->option = option;
    b->cell.value = guest::to_guest(cell);
    b->on = on;
    return b;
}
void on_populate(OptionBox* b) {
    XIIIPage* const mark = new_page();
    b->mark.value = guest::to_guest(mark);
    b->cell->append(mark);
    mark->create_from_picture(b->left + 1, b->top + 1, GuestText("mnx"), nullptr, true);
    call(mark->paper.get(), XIIIGraphicNode::kSetDefaultSourceKey);
    mark->prevent_animation();
}
void on_force(OptionBox* b) { b->on ? b->mark->force_animation() : b->mark->prevent_animation(); }
void on_prevent(OptionBox* b) { b->mark->prevent_animation(); }
void set(OptionBox* b, bool on) {
    b->on = on;
    on_force(b);
}
bool on_mouse_down(OptionBox* b, Input*) {
    set(b, !b->on);
    menu::set_option(b->option, b->on);
    return true;
}
} // namespace option_box

namespace panel_page {
void set_panel(PanelPage* p, XIIIGraphicNode* panel, const char* mask) {
    p->panel.value = guest::to_guest(panel);
    p->mask_name.value = guest::to_guest(mask);
}
void draw(PanelPage* p) {
    XIIIGraphicNode* const paper = p->paper.get();
    const Point menu = menu_place();
    if (p->panel) paper->copy_part(p->panel.get(), p->left - kPanel.x - menu.x, p->top - kPanel.y - menu.y, 0, 0, paper->width, paper->height);
    else paper->copy_part(the_menu()->background->picture.get(), p->left, p->top, 0, 0, paper->width, paper->height);
    const addr mask = p->mask_name ? platform::load_alpha(p->mask_name.get()) : 0;
    if (!mask) return;
    cut_out(paper, mask);
    platform::destroy_alpha(mask);
}
bool do_mouse_down(PanelPage* p, Input* input) {
    if (!p->focused && p->enabled) {
        play(p->press_sound);
        the_engine()->timer();
    }
    return control::do_mouse_down(p, input);
}
SettingPage* construct_setting(SettingPage* p) {
    construct_page(kProgram, p);
    p->press_sound = 0;
    use_table(p, tables::kSettingPage);
    sprite::set_uses_input(p, true);
    return p;
}
NamePage* construct_player_name(NamePage* p) {
    construct_page(kProgram, p);
    p->press_sound = 0;
    use_table(p, tables::kPlayerName);
    sprite::set_uses_input(p, true);
    p->name.value = 0;
    p->clicked = p->marked = false;
    return p;
}
void on_populate(SettingPage* p) { call(p, XIIISprite::kSetTransparencyCheck, false); }
bool on_mouse_down_on_setting(SettingPage* p, Input*) {
    if (!p->enabled) return false;
    menu::change_setting(p->setting, 0);
    return true;
}
bool on_mouse_down_on_player(NamePage* p, Input*) {
    if (!p->enabled) return false;
    p->clicked = true;
    menu::player_clicked();
    return true;
}
void show_chosen(PanelPage* p, bool on) {
    highlight(p, p->paper.get(), on);
}
bool on_mouse_down_in_bar(ClickPage* p, Input* input) {
    menu_scroll_bar::click(guest::ptr<ScrollBar>(p->target), input->y);
    return true;
}
bool on_mouse_down_on_level(ClickPage* p, Input*) {
    menu::choose_level(int32_t(p->target));
    return true;
}
} // namespace panel_page

namespace credits {
namespace {
constexpr int32_t kPersons = 16, kLineHeight = 10;
const Point* places() { return guest::ptr<const Point>(kProgram.at(0x52cf80)); } // of the pictures of the persons
CreditsPage::Row* rows() { return guest::ptr<CreditsPage::Row>(kProgram.at(0x52d000)); }
XIIIFontNode* load_font(const char* name) {
    XIIIFontNode* const f = font::add(the_engine()->fonts.get(), GuestText(name), 9, 2, 0, 0);
    font::load_plain(f, 0x21, 0x60);
    return f;
}
// A line of the window: a title, or one of the texts about the person.
struct Line { const char* title; int32_t text; };
constexpr Line kLines[] = {{"NAME", 0}, {nullptr, 0}, {"AKA", 0}, {nullptr, 1}, {"WANNABE", 0}, {nullptr, 2}, {"SPECIALITY", 0}, {nullptr, 3}, {nullptr, 4}, {nullptr, 5}, {"QUOTES", 0}, {nullptr, 6}, {nullptr, 7},
    {nullptr, 8}, {nullptr, 9}, {nullptr, 10}, {"FAVORITE GAME", 0}, {nullptr, 11}, {"FAVORITE FOOD", 0}, {nullptr, 12}, {nullptr, 13}, {"PICK UP LINE", 0}, {nullptr, 14}, {nullptr, 15}, {nullptr, 16}};
} // namespace
void on_force(CreditsPage* p) {
    call(p->first.get(), Sequence::kSetFramesPerPulse, 24u);
    p->line_font.value = guest::to_guest(load_font("IGFF7ZO"));
    p->title_font.value = guest::to_guest(load_font("IGFF7ZW"));
    XIIIPage* const window = new_page();
    p->window.value = guest::to_guest(window);
    the_menu()->cell->append(window);
    window->create_from_picture(0, 0, GuestText("mnCrWind"), p->title_font.get(), true);
    window->paper->set_alpha_factor(200);
    call(window->paper.get(), XIIIGraphicNode::kSetDefaultSourceKey);
    p->row.value = 0;
    p->line = p->unknown_172 = 0;
    p->finished = true;
    p->person = -1;
}
void on_prevent(CreditsPage* p) {
    p->window->prevent_animation();
    the_engine()->retire(p->window.get());
    the_engine()->retire(p->line_font.get());
    the_engine()->retire(p->title_font.get());
}
bool on_key_down(CreditsPage*, Input*) {
    menu::stop_credits();
    return true;
}
bool on_mouse_down(CreditsPage* p, Input* input) {
    const Point menu = menu_place();
    int32_t i = 0;
    for (; i < kPersons; ++i) {
        const int32_t x = places()[i].x + menu.x, y = places()[i].y + menu.y;
        if (input->x > x + 50 && input->x < x + 100 && input->y > y + 20 && input->y < y + 80) break;
    }
    if (i == kPersons) {
        p->window->prevent_animation();
        p->person = -1;
        return true;
    }
    if (i == p->person) return true;
    p->window->set_location(places()[i].x + menu.x, places()[i].y + menu.y + 1);
    p->person = i;
    p->window->force_animation();
    call(p->window.get(), XIIIPage::kClearPaper);
    p->line = p->unknown_172 = 0;
    p->finished = false;
    p->skipped = 0;
    p->row.value = guest::to_guest(rows() + i);
    return true;
}
void on_select_frame(CreditsPage* p) {            // one line in every frame
    if (p->finished) return;
    const Line& line = kLines[p->line];
    XIIIPage* const window = p->window.get();
    XIIIFontNode* const font = line.title ? p->title_font.get() : p->line_font.get();
    call(window, XIIIPage::kSetFont, font);
    const char* const text = line.title ? line.title : (*p->row)[size_t(line.text)].get();
    if (p->line == int32_t(std::size(kLines)) - 1) p->finished = true;
    const int32_t y = p->line * kLineHeight + 95 - p->skipped - (window->text_font.get() == p->line_font.get() ? 2 : 0);
    if (text) {
        call(window, XIIIPage::kSetY, y);
        call(window, XIIIPage::kSetX, 74 - font::text_width(window->text_font.get(), text, true) / 2);
        const GuestText copy(text);
        window->print(copy);
    }
    ++p->line;
    if (text) return;
    p->skipped += kLineHeight;                    // the next line takes the place
    call(p, XIIISprite::kOnSelectFrame);
}
} // namespace credits

namespace menu_edit {
namespace {
constexpr uint32_t kEnter = 13, kEscape = 27;
bool fits(MenuEdit* e, char c) {
    if (int32_t(std::strlen(e->text)) >= e->maximum_length) return false;
    const char text[] = {c, 0};
    const XIIIFontNode* const font = e->text_font.get();
    return font::text_width(font, e->text, true) + font::text_width(font, text, true) < e->widest;
}
} // namespace
MenuEdit* construct(MenuEdit* e) {
    edit_box::construct(e);
    e->drawn_color = kBlack;
    e->prepared_paper.value = 0;
    e->press_sound = 0;
    use_table(e, tables::kMenuEdit);
    e->lift = 2;
    return e;
}
void on_populate(MenuEdit* e) {
    XIIIPage* const light = new_page();
    e->light.value = guest::to_guest(light);
    e->list->append(light);
    port::Temporary<Color> color;
    *color = the_menu()->color1;
    light->create(e->left, e->top - e->lift, e->paper->width, e->paper->height, &*color, nullptr, true);
    static_cast<Sequence*>(light->first.get())->first_frame()->graphic()->set_alpha_factor(150);
    light->prevent_animation();
    call(light, XIIINode::kMoveBefore, e);
    e->right = e->left - 2 + e->paper->width;
    e->top_of_text = e->top;
    e->drawn_color = the_menu()->color1;
    e->widest = e->paper->width;
}
void set_unknown(MenuEdit* e, int32_t a, int32_t b) {
    e->unknown_918a = a;
    e->unknown_918e = b;
}
void on_force(MenuEdit* e) {
    if (!e->prepared_paper) {
        e->prepared_paper.value = e->paper.value;
        call(e->paper.get(), XIIIGraphicNode::kSetDefaultSourceKey);
        call(e, XIIISprite::kSetTransparencyCheck, false);
    }
    port::Temporary<std::array<Color, 4>> c;
    *c = {e->drawn_color, the_menu()->color1, kBlack, kBlack};
    XIIIPage* const light = e->light.get();
    light->paper->replace_ink_and_paper(0, 0, light->text_width, light->text_height, &(*c)[0], &(*c)[1], &(*c)[2], &(*c)[3]);
    e->drawn_color = the_menu()->color1;
}
char insert_digit(MenuEdit* e, char c) {
    edit_box::synchronize(e);
    return c >= '0' && c <= '9' && fits(e, c) ? edit_box::insert(e, c) : 0;
}
char insert_address(MenuEdit* e, char c) {
    edit_box::synchronize(e);
    return ((c >= '0' && c <= '9') || c == '.') && fits(e, c) ? edit_box::insert(e, c) : 0;
}
char insert_capital(MenuEdit* e, char c) {
    if (c >= 'a' && c <= 'z') c = char(c - 32);
    edit_box::synchronize(e);
    return fits(e, c) ? edit_box::insert(e, c) : 0;
}
void on_update(MenuEdit* e) { e->set_location(std::max(e->right - font::text_width(e->text_font.get(), e->text, true), 0), e->top_of_text); }
void on_enter(MenuEdit* e, XIIIControl*) { e->light->force_animation(); }
void on_leave(MenuEdit* e, XIIIControl*) { e->light->prevent_animation(); }
bool on_mouse_enter(MenuEdit* e, Input*) {
    e->light->force_animation();
    return true;
}
bool on_mouse_leave(MenuEdit* e, Input*) {
    if (!e->focused) e->light->prevent_animation();
    return true;
}
bool on_key_down(MenuEdit* e, Input* input) {
    if (input->key == kEscape) menu::enter_setting(e->setting, -1);
    else if (input->key == kEnter) menu::enter_setting(e->setting, call<int32_t>(e, EditBox::kGetInteger));
    else return false;
    control::leave(e, nullptr);
    return true;
}
bool do_mouse_down(MenuEdit* e, Input* input) {
    if (!e->focused && e->enabled) {
        play(e->press_sound);
        the_engine()->timer();
    }
    return edit_box::do_mouse_down(e, input);
}

void on_populate_centered(CenteredEdit* e) {
    on_populate(e);
    e->middle = e->left + e->paper->width / 2;
    e->line = e->top;
    e->widest = e->paper->width;
}
void on_populate_player(PlayerEdit* e) {
    e->lift = 0;
    on_populate_centered(e);
}
void on_update_centered(CenteredEdit* e) { e->set_location(e->middle - font::text_width(e->text_font.get(), e->text, true) / 2 - 1, e->line + 1); }
bool on_key_down_in_address(MenuEdit* e, Input* input) {
    if (input->key == kEscape) {
        the_menu()->searching = false;
        menu::go_to_page(HGMenuLevel::kBrowse);
    } else if (input->key == kEnter) clicks::look_for_address(nullptr); // the same as the button; the box is the one of the menu
    else return false;
    control::leave(e, nullptr);
    return true;
}

bool on_key_down_in_player(PlayerEdit* e, Input* input) {
    if (input->key != kEnter && input->key != kEscape) return false;
    if (input->key == kEnter) menu::take_player_names();
    control::leave(e, nullptr);
    return true;
}
namespace {
int32_t chosen_player() { return profile_list::index(the_menu()->profiles.get()); }
} // namespace
void on_enter_player(PlayerEdit* e, XIIIControl*) {
    e->light->force_animation();
    e->player = chosen_player();
}
void on_leave_player(PlayerEdit* e, XIIIControl*) {
    e->light->prevent_animation();
    chosen_player();
}

bool on_key_down_in_save(CenteredEdit* e, Input* input) {
    if (!e->enabled) return false;
    if (input->key == kEscape) {
        menu::leave_save_name();
        return true;
    }
    if (input->key != kEnter) return false;
    if (*e->text) {
        menu::accept_save_name();
        control::leave(e, nullptr);
    }
    return true;
}
void on_update_save(CenteredEdit* e) {
    menu::take_save_name(e->text);
    on_update_centered(e);
}
} // namespace menu_edit

namespace flag {
namespace {
constexpr int32_t kSteps = 24, kSize = 98;
int32_t lighter(uint32_t part, int32_t by) { return std::clamp(int32_t(part) + by, 0, 255); }
} // namespace
void on_populate(Flag* f) {
    Sequence* const s = sprite::add_sequence(f, kSteps, -1);
    if (!f->picture) return;
    for (int32_t step = 0; step < kSteps; ++step) {
        port::Temporary<Color> color;
        *color = kTransparent;
        Frame* const frame = sequence::add_filled(s, 65, 170, &*color, 1);
        draw(f, step, frame->graphic(), f->picture.get());
        call(frame->graphic(), XIIIGraphicNode::kSetDefaultSourceKey);
    }
}
void draw(Flag*, int32_t step, XIIIGraphicNode* to, XIIIGraphicNode* from) {
    const addr source = from->create_lock(), target = to->create_lock();
    float phase = float(2 * std::numbers::pi * -step * (1 / 24.f)), place = 97;
    for (int32_t i = 0; i < kSize; ++i) {         // columns, from the right one to the left one
        const int32_t x = kSize - 1 - i;
        const double angle = double(phase) - -0.1f;
        phase = float(angle);
        const int32_t wave = int32_t(times(sine(angle), i) * (1 / 9.0)); // higher at the free end
        const double narrower = double(place) - 0.6f;
        place = float(narrower);
        const int32_t to_x = int32_t(narrower), offset = wave - to_x;
        const float slope = float(x * double(0.0013333333190530539f) - 1);
        float y_in_target = 0;
        for (int32_t y = 0; y < kSize; ++y) {
            uint32_t color = platform::get_pixel_color_at(source, x, y);
            if (color == platform::get_color(255, 0, 255)) color = platform::get_color(48, 41, 33);
            const int32_t red = lighter(platform::get_red(color), wave * 5), green = lighter(platform::get_green(color), wave * 5), blue = lighter(platform::get_blue(color), wave * 5);
            color = platform::get_color(uint32_t(red), uint32_t(green), uint32_t(blue));
            platform::set_pixel_color_at(target, to_x - 37, int32_t(y_in_target) + offset + 97, color);
            y_in_target = float(double(y_in_target) - slope);
        }
    }
    from->release_lock();
    to->release_lock();
}
} // namespace flag
} // namespace hgn::screens
