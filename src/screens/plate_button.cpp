#include "screens/plate_button.h"
#include "screens/lists.h"
#include "screens/pages.h"
#include "screens/session.h"
#include "screens/tables.h"
#include "ui/buttons.h"
#include "ui/sprite.h"
#include <cstdio>

namespace hgn::screens {
namespace {
// Local variable of the original that is set in the first call: the value of the transparent colour.
uint32_t transparent_pixel(addr guard, addr value) {
    uint8_t& known = guest::ref<uint8_t>(kProgram.at(guard));
    uint32_t& pixel = guest::ref<uint32_t>(kProgram.at(value));
    if (!(known & 1)) {
        known |= 1;
        pixel = platform::get_color(255, 0, 255);
    }
    return pixel;
}
struct Locks {                                    // three pictures with their pixels, given back in this order in any case
    XIIIGraphicNode* pictures[3];
    addr pixels[3] = {};
    Locks(XIIIGraphicNode* a, XIIIGraphicNode* b, XIIIGraphicNode* c) : pictures{a, b, c} {
        for (int i = 0; i < 3; ++i) if (!(pixels[i] = pictures[i]->create_lock())) break;
    }
    ~Locks() { for (XIIIGraphicNode* const p : pictures) p->release_lock(); }
    explicit operator bool() const { return pixels[2]; }
    void next() const { for (const addr p : pixels) platform::next_pixel(p); }
    void next_line(int32_t x) const {
        platform::next_pixel_line(pixels[0], x);
        platform::next_pixel_line(pixels[1], 0);
        platform::next_pixel_line(pixels[2], 0);
    }
};
Point place_on_panel(const XIIIControl* c) {
    const Point menu = menu_place();
    return {c->left - kPanel.x - menu.x, c->top - kPanel.y - menu.y};
}
} // namespace

namespace plate_button {
PlateButton* construct(PlateButton* b) {
    button::construct(b);
    use_table(b, tables::kPlateButton);
    b->down_sequence.value = b->up_sequence.value = b->hilited_sequence.value = b->dimmed_sequence.value = 0;
    b->down_picture.value = b->up_picture.value = b->hilited_picture.value = b->dimmed_picture.value = b->shape.value = 0;
    b->drawn_on = 0;
    b->chosen = false;
    b->press_sound = b->hover_sound = 0;
    b->hovered = false;
    return b;
}
void on_free(PlateButton* b) {
    for (Sequence* const s : {b->up_sequence.get(), b->down_sequence.get(), b->hilited_sequence.get(), b->dimmed_sequence.get()}) if (s) destroy_object(s);
}
void set_up(PlateButton* b, XIIIGraphicNode* panel, const char* shape, const char* mask, bool can_be_dimmed) {
    call(b, XIIISprite::kSetInput, true);
    b->shape_name.value = guest::to_guest(shape);
    b->mask_name.value = guest::to_guest(mask);
    b->panel.value = guest::to_guest(panel);
    b->can_be_dimmed = can_be_dimmed;
}
void on_populate(PlateButton* b) {
    call(b, XIIIButton::kSetUp, 0);
    call(b, XIIIButton::kSetHilited, 0);
    call(b, XIIIButton::kSetDown, 0);
    b->dimmed_sequence.value = guest::to_guest(new_sequence(nullptr));
    port::Temporary<Color> color;
    *color = kTransparent;
    b->dimmed_picture.value = guest::to_guest(the_menu()->graphics->add_filled(1, 1, &*color, false, 0));
    sequence::add_graphic(b->dimmed_sequence.get(), b->down_picture.get(), 0, 0, 1); // that one does not exist yet, as in the original
    call(b, XIIIButton::kSetDimmed, b->dimmed_sequence.get());
}

namespace {
XIIIGraphicNode* empty_like(const XIIIGraphicNode* shape) { return the_menu()->graphics->add_empty(shape->width, shape->height); }
template <class F> void once(Ptr<F>& member, F* (*make)(XIIIGraphicNode*), XIIIGraphicNode* from) {
    if (!member) member.value = guest::to_guest(make(from));
}
XIIIGraphicNode* make_empty(XIIIGraphicNode* shape) { return empty_like(shape); }

void draw_down(PlateButton* b, const Color& color1, const Color& color2) { // the shape in both colours
    once(b->down_picture, &make_empty, b->shape.get());
    b->down_picture->copy(b->shape.get(), 0, 0);
    recolor(b->down_picture.get(), kWhite, color2, kBlack, color1);
    once(b->down_sequence, &new_sequence, b->down_picture.get());
}
void draw_up(PlateButton* b, XIIIGraphicNode* background) { // only what is behind the button
    once(b->up_picture, &make_empty, b->shape.get());
    const Point from = b->panel ? place_on_panel(b) : Point{b->left, b->top};
    b->up_picture->copy_part(b->panel ? b->panel.get() : background, from.x, from.y, 0, 0, b->shape->width, b->shape->height);
    once(b->up_sequence, &new_sequence, b->up_picture.get());
}
void draw_hilited(PlateButton* b, XIIIGraphicNode* background, const Color& color) { // the background with a veil
    constexpr port::Original<void(addr, addr, uint8_t)> blend_pixel{"xiiigame", 0x10010df0, port::Convention::Cdecl};
    once(b->hilited_picture, &make_empty, b->shape.get());
    port::Temporary<Color> veil_color;
    *veil_color = color;
    XIIIGraphicNode* const veil = the_menu()->graphics->add_filled(1, 1, &*veil_color, false, 0);
    {
        const Locks all(background, b->down_picture.get(), b->hilited_picture.get());
        if (const addr veil_pixel = all ? veil->create_lock() : 0) {
            const auto [from, shape, to] = all.pixels;
            const uint32_t transparent = platform::get_color(255, 0, 255);
            platform::select_pixel_at(veil->canvas, 0, 0);
            platform::select_pixel_at(background->canvas, b->left, b->top);
            platform::select_pixel_at(b->down_picture->canvas, 0, 0);
            platform::select_pixel_at(b->hilited_picture->canvas, 0, 0);
            for (int32_t y = 0; y < b->shape->height; ++y) {
                for (int32_t x = 0; x < b->shape->width; ++x) {
                    platform::set_pixel_color(to, platform::get_pixel_color(from));
                    if (platform::get_pixel_color(shape) != transparent) blend_pixel(to, veil_pixel, 150);
                    all.next();
                }
                all.next_line(b->left);
            }
        }
    }
    veil->release_lock();
    destroy_object(veil);
    once(b->hilited_sequence, &new_sequence, b->hilited_picture.get());
}
void draw_dimmed(PlateButton* b, const Color& color2) {
    Sequence* const s = new_sequence(nullptr);
    call(b, XIIIButton::kSetDimmed, s);
    the_engine()->retire(b->dimmed_sequence.get());
    b->dimmed_sequence.value = guest::to_guest(s);
    b->dimmed_picture.value = guest::to_guest(empty_like(b->shape.get()));
    b->dimmed_picture->copy(b->shape.get(), 0, 0);
    recolor(b->dimmed_picture.get(), kBlack, color2, kBlack, kBlack);
    sequence::add_graphic(s, b->dimmed_picture.get(), 0, 0, 1);
}
void fill_transparent_parts(PlateButton* b, XIIIGraphicNode* behind) { // so that nothing has to be drawn behind the button
    const Locks all(behind, b->down_picture.get(), b->hilited_picture.get());
    if (!all) return;
    const auto [from, down, hilited] = all.pixels;
    const uint32_t transparent = platform::get_color(255, 0, 255);
    const Point place = b->panel ? place_on_panel(b) : Point{b->left, b->top};
    platform::select_pixel_at(behind->canvas, place.x, place.y);
    platform::select_pixel_at(b->down_picture->canvas, 0, 0);
    platform::select_pixel_at(b->hilited_picture->canvas, 0, 0);
    for (int32_t y = 0; y < b->shape->height; ++y) {
        for (int32_t x = 0; x < b->shape->width; ++x) {
            if (platform::get_pixel_color(down) == transparent) {
                platform::set_pixel_color(down, platform::get_pixel_color(from));
                platform::set_pixel_color(hilited, platform::get_pixel_color(from));
            }
            all.next();
        }
        all.next_line(place.x);
    }
}
void cut_out_all(PlateButton* b) {
    const addr mask = b->mask_name ? platform::load_alpha(b->mask_name.get()) : 0;
    if (!mask) return;
    if (b->panel) cut_out(b->up_picture.get(), mask);
    cut_out(b->down_picture.get(), mask);
    cut_out(b->hilited_picture.get(), mask);
    if (b->can_be_dimmed) {
        cut_out(b->dimmed_picture.get(), mask);
        b->dimmed_picture->set_alpha_factor(102);
        call(b->dimmed_picture.get(), XIIIGraphicNode::kSetDefaultSourceKey);
    }
    platform::destroy_alpha(mask);
}
} // namespace
void draw(PlateButton* b) {
    HGMenuLevel* const menu = the_menu();
    XIIIGraphicNode* const behind = menu->background->picture.get();
    if (!b->shape_name || b->drawn_on == background::number()) return;
    // The original remembers the address of the background. A new one can get the address of the old one; then the colours stayed wrong.
    b->drawn_on = background::number();
    b->shape.value = guest::to_guest(menu->graphics->add_file(b->shape_name.get()));
    draw_down(b, menu->color1, menu->color2);
    draw_up(b, behind);
    draw_hilited(b, behind, b->panel ? menu->color1 : menu->color2);
    if (b->can_be_dimmed) draw_dimmed(b, menu->color2);
    fill_transparent_parts(b, b->panel ? b->panel.get() : behind);
    cut_out_all(b);
    call(b, XIIIButton::kSetUp, b->up_sequence.get());
    call(b, XIIIButton::kSetHilited, b->hilited_sequence.get());
    call(b, XIIIButton::kSetDown, b->down_sequence.get());
    call(b, XIIIButton::kSetDimmed, b->dimmed_sequence.get());
    call(b, XIIIButton::kSetUp, b->up_sequence.get());
    button::show_state_now(b);
}
void choose(PlateButton* b) {
    call(b, XIIIButton::kSetUp, b->down_sequence.get());
    call(b, XIIIButton::kSetHilited, b->down_sequence.get());
    b->chosen = true;
}
void release(PlateButton* b) {
    call(b, XIIIButton::kSetUp, b->up_sequence.get());
    call(b, XIIIButton::kSetHilited, b->hilited_sequence.get());
    b->chosen = false;
}
bool do_mouse_down(PlateButton* b, Input* input) {
    if (!b->enabled) return false;
    if (!b->chosen) play(b->press_sound);
    return button::do_mouse_down(b, input);
}
bool do_mouse_move(PlateButton* b, Input* input) {
    if (!b->enabled || b->hovered) return false;
    const int32_t y = sprite::y_in_cell(b, input->y) - b->top, x = sprite::x_in_cell(b, input->x) - b->left;
    const uint32_t pixel = b->shape->pixel_at(x, y);
    if (pixel == platform::get_color(255, 0, 255)) return false;
    play(b->hover_sound);
    b->hovered = true;
    return button::do_mouse_move(b, input);
}
bool do_mouse_leave(PlateButton* b, Input* input) {
    if (!b->enabled) return false;
    b->hovered = false;
    return button::do_mouse_leave(b, input);
}
} // namespace plate_button

namespace repeat_button {
RepeatButton* construct(RepeatButton* b) {
    plate_button::construct(b);
    use_table(b, tables::kRepeatButton);
    b->held = false;
    b->waited = 0;
    b->delay = 3;
    return b;
}
ChangeButton* construct_change(ChangeButton* b) {
    construct(b);
    b->what = b->by = 0;
    use_table(b, tables::kScrollButton);
    return b;
}
void set_change(ChangeButton* b, int32_t by, int32_t what) {
    b->by = by;
    b->what = what;
}
void on_select_frame(RepeatButton* b) {
    constexpr port::Original<bool(uint32_t)> key_pressed{"xiiigame", 0x1001c2c0, port::Convention::Cdecl};
    constexpr uint32_t kLeftMouseButton = 1;
    if (!b->mouse_inside || !b->enabled || !b->held || !key_pressed(kLeftMouseButton)) return;
    if (b->waited < b->delay) {
        ++b->waited;
        return;
    }
    call(b, RepeatButton::kOnRepeat);
    b->waited = 0;
    if (b->repeats < 50) ++b->repeats;
}
bool on_mouse_down(RepeatButton* b, Input*) {
    b->repeats = 0;
    b->waited = b->delay;
    return true;
}
bool on_mouse_enter(RepeatButton* b, Input*) {
    b->waited = 0;
    b->held = true;
    return true;
}
bool on_mouse_leave(RepeatButton* b, Input*) {
    b->held = false;
    return true;
}
bool do_mouse_down_on_setting(ChangeButton* b, Input* input) {
    play(b->press_sound);
    the_engine()->timer();                        // one step before the button does anything
    return button::do_mouse_down(b, input);
}
void change_setting(ChangeButton* b) {
    if (b->by) menu::change_setting(b->what, (b->repeats / 10 * 20 + 1) * b->by); // faster and faster
}
void scroll_list(ChangeButton* b) { port::Original<void(addr, int32_t)>{"hooligans", 0x421dc0, port::Convention::Thiscall}(addr(b->by), b->what); }
void change_color(ChangeButton* b) {
    menu::take_player_names();
    menu::next_color(b->what, b->by);
    menu::go_to_page(HGMenuLevel::kPlayers);
}
void change_icon(ChangeButton* b) {
    menu::take_player_names();
    menu::next_icon(b->what, b->by);
}
} // namespace repeat_button

namespace statistics_button {
namespace {
XIIIPage* add_page(StatisticsButton* b, Ptr<XIIIPage>& member, const char* picture) {
    XIIIPage* const page = new_page();
    member.value = guest::to_guest(page);
    b->list->append(page);
    page->create_from_picture(b->left, b->top, picture, nullptr, true);
    call(page->paper.get(), XIIIGraphicNode::kSetDefaultSourceKey);
    page->prevent_animation();
    return page;
}
// Whether the mouse is over a part of the button that is not transparent.
bool is_hit(StatisticsButton* b, const Input* input, addr guard, addr value) {
    const int32_t x = input->x - b->left, y = input->y - b->top;
    const uint32_t transparent = transparent_pixel(guard, value);
    XIIIGraphicNode* const picture = b->hilited_page->paper.get();
    const addr pixels = picture->create_lock();
    const bool hit = platform::get_pixel_color_at(pixels, x, y) != transparent;
    b->hilited_page->paper->release_lock();
    return hit;
}
bool is_inside(const StatisticsButton* b, const Input* input) {
    const int32_t x = input->x - b->left, y = input->y - b->top;
    return x >= 0 && x < 89 && y >= 0 && y < 40;
}
} // namespace
void on_populate(StatisticsButton* b) {
    call(static_cast<Sequence*>(b->up.get())->first_frame()->graphic(), XIIIGraphicNode::kSetDefaultSourceKey);
    add_page(b, b->hilited_page, b->up_name.get());
    add_page(b, b->down_page, b->down_name.get());
}
bool on_mouse_move(StatisticsButton* b, Input* input) {
    if (is_hit(b, input, 0x545c58, 0x545c60)) b->hilited_page->force_animation();
    else b->hilited_page->prevent_animation();
    return false;
}
bool on_mouse_up(StatisticsButton* b, Input* input) {
    const bool hit = is_inside(b, input) && is_hit(b, input, 0x545c64, 0x545c5c);
    if (hit) b->hilited_page->force_animation();
    else b->hilited_page->prevent_animation();
    b->down_page->prevent_animation();
    return false;
}
bool on_mouse_down(StatisticsButton* b, Input* input) {
    const bool hit = is_inside(b, input) && is_hit(b, input, 0x545c50, 0x545c54);
    b->hilited_page->prevent_animation();
    if (hit) {
        b->down_page->force_animation();
        menu::scroll_statistics(b->direction);
    } else b->down_page->prevent_animation();
    return false;
}
void on_prevent(StatisticsButton* b) {
    b->hilited_page->prevent_animation();
    b->down_page->prevent_animation();
}
bool on_mouse_leave(StatisticsButton* b, Input*) {
    on_prevent(b);
    return false;
}
} // namespace statistics_button

bool read_address(const EditBox* box) {
    int n[4];
    if (std::sscanf(box->text, "%d.%d.%d.%d", &n[0], &n[1], &n[2], &n[3]) != 4) return false;
    for (const int v : n) if (v < 0 || v > 255) return false;
    return true;
}
namespace clicks {
namespace {
void back_to_list() {
    the_menu()->searching = false;
    menu::go_to_page(HGMenuLevel::kBrowse);
}
} // namespace
bool on_mouse_down_home(XIIIButton*, Input*) {
    if (the_menu()->page == HGMenuLevel::kMain) menu::show_credits();
    return true;
}
void leave_mission(XIIIButton*) {
    menu::leave_mission();
    session::open_page(0, 1, 49, HGMenuLevel::kMain);
}
void confirm_player(XIIIButton*) {
    menu::take_player_names();
    profile_list::save(the_menu()->profiles.get());
    menu::use_player();
    menu::go_to_page(HGMenuLevel::kMain);
}
void create_player(XIIIButton*) { profile_list::add_new(the_menu()->profiles.get()); }
void start_season(SeasonButton* b) { menu::start_level(b->level); }
void browse(PlateButton* b) { if (!b->chosen) back_to_list(); }
void host(PlateButton* b) { if (!b->chosen) menu::go_to_page(HGMenuLevel::kCreate); }
void scan(PlateButton* b) { if (!b->chosen) menu::scan(); }
void start_match(XIIIButton*) { if (menu::can_host()) menu::go_to_page(HGMenuLevel::kHosting); }
void join_match(XIIIButton*) { if (menu::can_join()) menu::go_to_page(HGMenuLevel::kJoined); }
void start_network_level(XIIIButton*) { menu::start_level(4); }
void cancel(XIIIButton*) {
    switch (the_menu()->page) {
    case HGMenuLevel::kHosting:
        session::close();
        menu::go_to_page(HGMenuLevel::kCreate);
        break;
    case HGMenuLevel::kJoined:
        session::leave();
        back_to_list();
        break;
    case HGMenuLevel::kAddAddress: back_to_list(); break;
    }
}
void accept_address(XIIIButton*) { back_to_list(); }
void look_for_address(XIIIButton*) {
    if (read_address(the_menu()->address.get())) {
        the_menu()->searching = true;
        menu::join_address();
    }
    menu::go_to_page(HGMenuLevel::kBrowseReady);
}
void check_setting(ChangeButton* b) { if (b->enabled) menu::change_setting(b->what, 0); }
} // namespace clicks
} // namespace hgn::screens
