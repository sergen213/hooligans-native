#include "screens/level.h"
#include "screens/tables.h"
#include "ui/buttons.h"
#include "ui/fonts.h"
#include "ui/sprite.h"
#include <algorithm>
#include <format>
#include <functional>

namespace hgn::screens {
PanelPage* construct_panel_page(PanelPage* p) {
    construct_page(kProgram, p);
    use_table(p, tables::kPanelPage);
    p->press_sound = 0;
    return p;
}
namespace level {
namespace {
constexpr int32_t kPanelWidth = 355, kPanelHeight = 380;
constexpr int32_t kPress = 13, kPressLarge = 12, kPressArrow = 14; // sounds
constexpr Color kColors1[] = {{10, 20, 214}, {243, 77, 244}, {214, 0, 241}, {214, 0, 0}, {214, 207, 0}, {0, 214, 0}, {0, 214, 212}, {0, 131, 214}, {0, 0, 0}};
constexpr Color kColors2[] = {{20, 10, 214}, {243, 77, 244}, {214, 0, 241}, {214, 0, 0}, {214, 207, 0}, {0, 214, 0}, {0, 214, 212}, {0, 131, 214}, {255, 255, 255}};

// The first colour of the paper has the number 9 of a table with nine colours. Behind the table lie a zero and the first two bytes of the
// address of this level, so that the heap decides. These are the bytes for the address 0x1124a5e0. Seen only until there is a player.
constexpr Color kFirstColor2{0, 0xe0, 0xa5};

constexpr StoredText kArrowUp{0x52e714, "mnmbtscrupC"}, kArrowUpMask{0x52e720, "mnmbtscrup"}, kArrowDown{0x52e6fc, "mnmbtscrdoC"}, kArrowDownMask{0x52e708, "mnmbtscrdo"};
constexpr StoredText kOk{0x52ff6c, "mnmbtokC"}, kOkMask{0x52ff78, "mnmbtok"}, kRemoveSave{0x5301ac, "mnsbtremC"}, kRemoveSaveMask{0x5301b8, "mnsbtrem"};

// One of the classes that differ only in what their virtual functions do: the constructor of the base, and another table.
template <class T, auto Construct, addr Table> T* as(T* p) {
    Construct(p);
    use_table(p, Table);
    return p;
}
XIIIPage* plain_page(XIIIPage* p) { return construct_page(kProgram, p); }
XIIICell* plain_cell(XIIICell* c) { return construct_cell(kProgram, c); }
List* plain_list(List* l) { return construct_data_list(kProgram, l); }
template <class T, T* (*Construct)(T*), class U> T* add_new(XIIIList* to, Ptr<U>& member) {
    T* const part = create<T, Construct>();
    member.value = guest::to_guest(part);
    to->append(part);
    return part;
}
Point on_screen(int32_t x, int32_t y) { return {menu_place().x + x, menu_place().y + y}; }

struct Look { StoredText shape, mask; bool can_be_dimmed = false; };
void set_up_button(PlateButton* b, XIIIGraphicNode* panel, const Look& look, int32_t x, int32_t y) {
    const Point at = on_screen(x, y);
    plate_button::set_up(b, panel, look.shape, look.mask, look.can_be_dimmed);
    button::set_up(b, at.x, at.y, true, look.shape, nullptr, nullptr, nullptr, nullptr, nullptr);
    b->prevent_animation();
}
template <addr Table> void add_button(HGMenuLevel* m, Ptr<PlateButton>& member, XIIIGraphicNode* panel, const Look& look, int32_t x, int32_t y, int32_t press_sound) {
    PlateButton* const b = add_new<PlateButton, as<PlateButton, plate_button::construct, Table>>(m->cell.get(), member);
    b->press_sound = press_sound;
    b->hover_sound = 0;
    set_up_button(b, panel, look, x, y);
}
ChangeButton* construct_change(ChangeButton* b) {
    repeat_button::construct(b);
    b->what = b->by = 0;
    return b;
}
template <addr Table, class T = ChangeButton> T* add_change(HGMenuLevel* m, Ptr<T>& member, int32_t what, int32_t by, XIIIGraphicNode* panel, StoredText shape, const char* mask, int32_t x, int32_t y, int32_t press_sound) {
    T* const b = static_cast<T*>(create<ChangeButton, as<ChangeButton, construct_change, Table>, T>());
    member.value = guest::to_guest(b);
    m->cell->append(b);
    b->what = what;
    b->by = by;
    b->press_sound = press_sound;
    b->hover_sound = 0;
    const Point at = on_screen(x, y);
    plate_button::set_up(b, panel, shape, mask, false);
    button::set_up(b, at.x, at.y, true, shape, nullptr, nullptr, nullptr, nullptr, nullptr);
    b->prevent_animation();
    return b;
}
template <class T> T* add_panel_page(HGMenuLevel* m, Ptr<T>& member, XIIIGraphicNode* panel, const char* mask, int32_t x, int32_t y, int32_t width, int32_t height, bool hidden = true) {
    PanelPage* const p = add_new<PanelPage, construct_panel_page>(m->cell.get(), member);
    const Point at = on_screen(x, y);
    panel_page::set_panel(p, panel, mask);
    p->create_black(at.x, at.y, width, height);
    if (hidden) p->prevent_animation();
    return p;
}
void create_transparent(XIIIPage* p, int32_t x, int32_t y, int32_t width, int32_t height, XIIIFontNode* font = nullptr) {
    port::Temporary<Color> color;
    *color = kTransparent;
    const Point at = on_screen(x, y);
    p->create(at.x, at.y, width, height, &*color, font, true);
}
void set_up_edit(EditBox* e, int32_t x, int32_t y, int32_t width, int32_t height, XIIIFontNode* font) {
    port::Temporary<std::array<Color, 2>> colors;
    *colors = {kTransparent, kBlack};
    const Point at = on_screen(x, y);
    edit_box::set_up(e, at.x, at.y, width, height, 0, &(*colors)[1], &(*colors)[0], font, true);
}
void set_edit_limits(EditBox* e, uint32_t length, bool spaces) {
    call(e, EditBox::kSetMaximumLength, length);
    call(e, EditBox::kSetSpaces, spaces);
    e->prevent_animation();
}
ScrollBar* add_scroll_bar(HGMenuLevel* m, Ptr<ScrollBar>& member, XIIIGraphicNode* panel, ScrollCell* cell) {
    auto* const bar = static_cast<ScrollBar*>(create<XIIIPage, as<XIIIPage, plain_page, tables::kScrollBar>, ScrollBar>());
    member.value = guest::to_guest(bar);
    m->cell->append(bar);
    bar->panel.value = guest::to_guest(panel);
    bar->scrolled.value = guest::to_guest(cell);
    scroll_cell::set_bar(cell, bar);
    return bar;
}
void place_cell(XIIICell* c, int32_t x, int32_t y, int32_t width, int32_t height) {
    const Point at = on_screen(x, y);
    call(c, XIIICell::kSetBounds, at.x, at.y, width, height);
    c->populate();
}
XIIISprite* add_panel(HGMenuLevel* m, Ptr<XIIISprite>& member) {
    XIIISprite* const s = create<XIIISprite, sprite::construct>();
    s->populate();
    const Point at = on_screen(kPanel.x, kPanel.y);
    s->set_location(at.x, at.y);
    sprite::add_sequence(s, 24, -1);
    Sequence* const sequence = s->sequence.get();
    sequence::add_graphic(sequence, m->graphics->add_empty(kPanelWidth, kPanelHeight), 0, 0, 1);
    member.value = guest::to_guest(s);
    m->cell->append(s);
    return s;
}
FilmSprite* add_film_sprite(HGMenuLevel* m, Ptr<FilmSprite>& member) { return add_new<FilmSprite, film_sprite::construct>(m->film_cell.get(), member); }
SplashPage* add_splash(HGMenuLevel* m, Ptr<SplashPage>& member, int32_t which, StoredText picture) {
    SplashPage* const p = add_new<SplashPage, splash::construct>(m->cell.get(), member);
    p->create_from_picture(menu_place().x, menu_place().y, picture, nullptr, true);
    call(p->first.get(), Sequence::kSetFramesPerPulse, 24u);
    splash::set_up(p, which, picture, 16, 48);
    p->prevent_animation();
    return p;
}
} // namespace

void fill_colors1() { std::ranges::copy(kColors1, guest::ptr<Color>(kProgram.at(0x545fc8))); }
void fill_colors2() { std::ranges::copy(kColors2, guest::ptr<Color>(kProgram.at(0x545f98))); }

HGMenuLevel* construct(HGMenuLevel* m) {
    construct_level(kProgram, m);
    m->player_name.construct();
    use_table(m, tables::kMenuLevel);
    const auto clear = []<class T, size_t N>(Ptr<T> (&parts)[N]) { for (Ptr<T>& p : parts) p.value = 0; };
    m->can_resume = true;
    m->background.value = m->wall.value = m->unknown_a0.value = m->tint.value = 0;
    m->color1 = kBlack;
    m->color2 = kWhite;
    m->color1_number = 0;
    m->color2_number = 9;                         // there are only nine, from 0 on: see kFirstColor2
    m->marked_player = m->shirt = m->team_icon = 0;
    m->named_team = -2;
    m->level_number = m->last_level = 0;
    m->searching = m->match_left = false;
    m->hosts.value = 0;
    m->page = HGMenuLevel::kNoPage;
    m->font.value = m->small_font.value = m->statistics_font.value = 0;
    m->main_panel.value = m->players_panel.value = m->season_panel.value = m->riot_panel.value = m->save_panel.value = m->load_panel.value = m->options_panel.value = 0;
    m->wall_graphic = 0;
    clear(m->mission_bar);
    clear(m->menu_bar);
    std::ranges::fill(m->unknown_149, uint8_t(0));
    m->home.value = 0;
    m->create_player.value = m->remove_player.value = m->confirm_player.value = 0;
    m->profiles.value = 0;
    m->profiles_bar.value = 0;
    m->name_edit.value = m->team_edit.value = 0;
    m->shirt_picture.value = m->team_picture.value = 0;
    clear(m->color_buttons);
    clear(m->icon_buttons);
    m->start_season.value = 0;
    clear(m->level_marks);
    clear(m->level_labels);
    m->level_cursor.value = m->level_name.value = m->level_text.value = 0;
    m->join_button.value = m->host_button.value = m->scan_button.value = m->add_button.value = m->remove_button.value = m->connect_button.value = m->start_button.value = 0;
    m->kind_of_game = 0;
    m->kind_name.value = 0;
    m->end_of_match = 0;
    m->objectives_title.value = 0;
    for (int32_t& state : m->objective_states) state = -1;
    clear(m->objectives);
    clear(m->objective_checks);
    m->statistics_name.value = 0;
    return m;
}
void destruct(HGMenuLevel* m) {
    m->player_name.clear();
    port::Original<void(XIIILevel*)>{"hooligans", 0x456db0, port::Convention::Thiscall}(m);
}
void on_free(HGMenuLevel* m) { if (m->hosts) m->hosts->delete_this(); }

void on_populate(HGMenuLevel* m) {
    XIIIEngine* const engine = the_engine();
    m->hosts.value = guest::to_guest(create<List, plain_list>());
    call(engine, XIIIEngine::kSetPulseDuration, 1000u);
    guest::ref<Point>(kProgram.at(0x545fb8)) = {(engine->screen_width - 640) / 2, (engine->screen_height - 480) / 2}; // the pages are made for 640x480
    m->in_mission = false;
    call(m, XIIILevel::kSetLeaveMode, int32_t(XIIILevel::kPause));
    const auto add_font = [&](const char* name, int32_t height, int32_t space, int32_t gap, int32_t cell_width, uint8_t first, uint8_t last) {
        XIIIFontNode* const f = font::add(engine->fonts.get(), GuestText(name), height, space, gap, cell_width);
        font::load_plain(f, first, last);
        return guest::to_guest(f);
    };
    m->small_font.value = add_font("MFF7Z", 7, 3, 1, -1, 0x25, 0x60);
    m->font.value = add_font("IFF7Z", 9, 4, 2, -1, 0x21, 0x5a);
    m->statistics_font.value = add_font("STFW", 12, 5, 1, 14, 0x21, 0x60);
    m->number_font.value = add_font("IGFF7WZ", 12, 5, 1, 14, 0x30, 0x39);

    XIIICell* const cell = add_new<XIIICell, plain_cell>(m, m->cell);
    call(cell, XIIICell::kSetBounds, 0, 0, int32_t(engine->screen_width), int32_t(engine->screen_height));
    cell->populate();
    add_new<HGMenuBackground, background::construct>(cell, m->background)->populate();

    const Point place = menu_place();
    XIIIGraphicNode* const tint = m->graphics->add_empty(engine->screen_width, engine->screen_height);
    m->tint.value = guest::to_guest(tint);
    XIIIGraphicNode* const strip = m->graphics->add_file(GuestText("baseC"));
    tint->create_lock();
    tint->pen_color = platform::get_color(255, 255, 255);
    platform::select_pixel_at(tint->canvas, 0, place.y);
    tint->draw_box(engine->screen_width, 52);
    tint->release_lock();
    tint->copy(strip, place.x, place.y);
    destroy_object(strip);

    for (Ptr<XIIISprite>* const panel : {&m->main_panel, &m->players_panel, &m->season_panel, &m->riot_panel, &m->save_panel, &m->load_panel, &m->options_panel}) add_panel(m, *panel);
    m->wall.value = guest::to_guest(m->graphics->add_file(GuestText(place.x == 0 ? "mnback640" : place.x == 80 ? "mnback800" : "mnback1024")));
    paint_colors(m, kColors1[m->color1_number], kFirstColor2);
    m->wall_graphic = m->wall->data;
    background::paint(m->background.get(), m->wall_graphic, m->tint.get());
    cut_panel(m, m->main_panel.get(), GuestText("mnphead"));
    const addr pictures = allocate(0x94);
    session::team_pictures() = pictures ? session::construct_team_pictures(pictures) : 0;

    XIIICell* const files = add_new<XIIICell, as<XIIICell, plain_cell, tables::kLevelCell>>(m, m->files);
    place_cell(files, 285, 161, 280, 104);
    place_cell(add_new<Story, story::construct>(m, m->story), kPanel.x, kPanel.y, kPanelWidth, kPanelHeight);
    create_bars(m);
    create_players_page(m);
    create_season_page(m);
    create_riot_page(m);
    create_save_page(m);
    create_load_page(m);
    create_options_page(m);

    XIIIPage* const curtain = add_new<XIIIPage, plain_page>(cell, m->curtain);
    {
        const port::Temporary<Color> black;
        curtain->create(0, 0, engine->screen_width, engine->screen_height, &*black, nullptr, true);
    }
    curtain->prevent_animation();
    place_cell(add_new<XIIICell, plain_cell>(m, m->film_cell), 0, 0, 640, 480);
    add_film_sprite(m, m->film_sprite);
    add_film_sprite(m, m->subtitles);
    m->film_cell->prevent_animation();
    add_splash(m, m->publisher, SplashPage::kPublisher, {0x52f818, "mnpubsplash"});
    add_splash(m, m->developer, SplashPage::kDeveloper, {0x52f80c, "mndevsplash"});
    m->tune.value = m->tune_loop.value = 0;
    m->sent_away = false;
    m->frames_to_tune = 0;
    HGMenuSound* const sounds = add_new<HGMenuSound, sounds::construct>(cell, m->sounds);
    sounds->populate();
    sounds->prevent_animation();

    constexpr bool kUsual[HGMenuLevel::kBoxes] = {false, false, true, true, false, true, false, false, false};
    for (int32_t i = 0; i < HGMenuLevel::kBoxes; ++i) option_box::set(m->option_boxes[i].get(), kUsual[i]);
    if (const ProfileData* const profile = profile_list::current(m->profiles.get())) {
        m->last_level = m->level_number = profile->last_level;
        const int32_t values[HGMenuLevel::kSliders] = {profile->master_volume, profile->music_volume, profile->effects_volume, profile->game_speed, profile->scroll_speed};
        for (int32_t i = 0; i < HGMenuLevel::kSliders; ++i) slider::set(m->sliders[i].get(), values[i]);
        option_box::set(m->option_boxes[0].get(), profile->shadows);
        option_box::set(m->option_boxes[2].get(), profile->gore);
        if (profile->connection >= 0 && profile->connection <= 2) option_box::set(m->option_boxes[6 + profile->connection].get(), true);
    } else {
        m->last_level = 0;
        option_box::set(m->option_boxes[6].get(), true);
    }
    engine->add_mouse(GuestText("Mouse"));
    engine->show_cursor(true);
    go_to_page(m, HGMenuLevel::kPublisher);
    struct Rgb { int32_t red, green, blue; };
    for (int32_t i = 0; i < 8; ++i) {
        const Rgb& c = guest::ptr<const Rgb>(kProgram.at(0x52ef58))[i];
        m->crowd_colors[i] = platform::get_color(uint32_t(c.red), uint32_t(c.green), uint32_t(c.blue));
    }
    guest::ref<addr>(kProgram.at(0x546338)) = guest::to_guest(&m->crowd_colors);
}

namespace {
template <addr Table> void add_bar_button(HGMenuLevel* m, Ptr<PlateButton>& member) { add_new<PlateButton, as<PlateButton, plate_button::construct, Table>>(m->cell.get(), member); }
XIIIPage* construct_home(XIIIPage* p) {
    as<XIIIPage, plain_page, tables::kHomePage>(p);
    sprite::set_uses_input(p, true);
    return p;
}
} // namespace
void create_bars(HGMenuLevel* m) {
    XIIIPage* const home = add_new<XIIIPage, construct_home>(m->cell.get(), m->home);
    create_transparent(home, 17, 9, 215, 35);
    leave_out_transparent(home);
    home->prevent_animation();
    add_bar_button<0x4d9bb4>(m, m->mission_bar[0]);
    add_bar_button<0x4d966c>(m, m->mission_bar[1]);
    add_bar_button<0x4d9124>(m, m->mission_bar[2]);
    add_bar_button<0x4d8bdc>(m, m->mission_bar[3]);
    add_bar_button<0x4d8694>(m, m->mission_bar[4]);
    add_bar_button<0x4d814c>(m, m->mission_bar[5]);
    add_bar_button<0x4d7c04>(m, m->menu_bar[0]);
    add_bar_button<0x4d76bc>(m, m->menu_bar[1]);
    add_bar_button<0x4d7174>(m, m->menu_bar[2]);
    add_bar_button<0x4d6c2c>(m, m->menu_bar[3]);
    add_bar_button<0x4d66e4>(m, m->menu_bar[4]);
    add_bar_button<0x4d619c>(m, m->menu_bar[5]);
    struct Place { int32_t x, y; Ptr<const char> shape, mask; int32_t hover_sound; };
    const Place* place = guest::ptr<const Place>(kProgram.at(0x4d5758));
    const Point menu = menu_place();
    for (const auto& bar : {std::ref(m->mission_bar), std::ref(m->menu_bar)})
        for (const Ptr<PlateButton>& member : bar.get()) {
            PlateButton* const b = member.get();
            plate_button::set_up(b, nullptr, place->shape.get(), place->mask.get(), false);
            b->press_sound = kPressLarge;
            b->hover_sound = place->hover_sound;
            button::set_up(b, place->x + menu.x, place->y + menu.y, true, place->shape.get(), nullptr, nullptr, nullptr, nullptr, nullptr);
            ++place;
        }
    show_bar(m, HGMenuLevel::kMenuBar);
    call(the_engine(), XIIIEngine::kSetFramesPerPulse, 24u);
}
XIIIPage* construct_icon_page(XIIIPage* p) { return as<XIIIPage, plain_page, tables::kIconPage>(p); }

void create_players_page(HGMenuLevel* m) {
    XIIIGraphicNode* const panel = picture_of(m->players_panel.get());
    add_button<0x4dcefc>(m, m->create_player, panel, {{0x52fc40, "mnidcreC"}, {0x52fc4c, "mnidcre"}}, 274, 62, kPress);
    add_button<0x4dc9b4>(m, m->remove_player, panel, {{0x52fc2c, "mnidremC"}, {0x52fc38, "mnidrem"}}, 504, 62, kPress);
    create_transparent(add_new<XIIIPage, construct_icon_page>(m->cell.get(), m->shirt_picture), 330, 232, 98, 98);
    m->shirt_picture->prevent_animation();
    if (!m->team_picture) create_transparent(add_new<XIIIPage, construct_icon_page>(m->cell.get(), m->team_picture), 432, 232, 98, 98);
    m->team_picture->prevent_animation();
    files::get_folder_name(files::kGame, m->logo_folder);
    files::append_to_path(m->logo_folder, GuestText("Logos"), m->logo_folder);
    add_button<0x4dbe5c>(m, m->confirm_player, panel, {{0x52fc0c, "mnidbtconfC"}, {0x52fc18, "mnidbtconf"}}, 328, 365, kPressLarge);
    if (!m->profiles) place_cell(add_new<ProfileList, profile_list::construct>(m, m->profiles), 276, 86, 295, 104);
    m->profiles->prevent_animation();
    create_transparent(add_scroll_bar(m, m->profiles_bar, panel, m->profiles.get()), 573, 85, 10, 86);
    m->profiles_bar->prevent_animation();
    const auto add_edit = [&](Ptr<PlayerEdit>& member, int32_t x, bool spaces) {
        auto* const e = static_cast<PlayerEdit*>(create<MenuEdit, as<MenuEdit, menu_edit::construct, tables::kPlayerEdit>, PlayerEdit>());
        member.value = guest::to_guest(e);
        m->cell->append(e);
        menu_edit::set_unknown(e, int32_t(guest::to_guest(panel)), 0);
        e->press_sound = kPress;
        set_up_edit(e, x, 218, 98, 10, m->small_font.get());
        set_edit_limits(e, 14, spaces);
    };
    add_edit(m->name_edit, 330, false);
    add_edit(m->team_edit, 432, true);
    for (int32_t i = 0; i < 2; ++i) {             // for each colour, for each picture
        const int32_t x = i ? 556 : 295;
        add_change<tables::kColorButton>(m, m->color_buttons[2 * i], 2 * i, -1, panel, kArrowUp, kArrowUpMask, x, 243, kPressArrow);
        add_change<tables::kColorButton>(m, m->color_buttons[2 * i + 1], 2 * i + 1, 1, panel, kArrowDown, kArrowDownMask, x, 250, kPressArrow);
        add_change<tables::kIconButton>(m, m->icon_buttons[2 * i], 2 * i, -1, panel, {0x52fbf8, "mnbscrlC"}, StoredText{0x52fc04, "mnbscrl"}, i ? 446 : 342, 335, kPressArrow);
        add_change<tables::kIconButton>(m, m->icon_buttons[2 * i + 1], 2 * i + 1, 1, panel, {0x52fbe4, "mnbscrrC"}, StoredText{0x52fbf0, "mnbscrr"}, i ? 510 : 414, 335, kPressArrow);
    }
    files::get_folder_name(files::kGame, m->logo_folder);
    files::append_to_path(m->logo_folder, GuestText("logos"), m->logo_folder);
}

namespace {
XIIIPage* construct_season_page(XIIIPage* p) { return panel_page::construct_clickable<tables::kSeasonPage>(p); }
ClickPage* add_season_page(HGMenuLevel* m, Ptr<ClickPage>& member, int32_t level) {
    auto* const p = static_cast<ClickPage*>(create<XIIIPage, construct_season_page, ClickPage>());
    member.value = guest::to_guest(p);
    m->cell->append(p);
    p->target = uint32_t(level);
    return p;
}
} // namespace
void create_season_page(HGMenuLevel* m) {
    XIIIGraphicNode* const panel = picture_of(m->season_panel.get());
    auto* const start = static_cast<SeasonButton*>(create<PlateButton, as<PlateButton, plate_button::construct, 0x4dda54>, SeasonButton>());
    m->start_season.value = guest::to_guest(start);
    m->cell->append(start);
    start->press_sound = kPressLarge;
    start->hover_sound = 0;
    set_up_button(start, panel, {{0x52fc98, "mnsbrumbleC"}, {0x52fca4, "mnsbrumble"}}, 328, 364);
    start->level = 0;
    for (int32_t i = 0; i < HGMenuLevel::kLevels; ++i) {
        const LevelInfo& info = level_info(i);
        const Point at = on_screen(info.x + kPanel.x, info.y + kPanel.y);
        ClickPage* const mark = add_season_page(m, m->level_marks[i], i);
        mark->create_from_picture(at.x, at.y, GuestText("mnsspot"), nullptr, true);
        leave_out_transparent(mark);
        mark->prevent_animation();
        ClickPage* const label = add_season_page(m, m->level_labels[i], i);
        create_transparent(label, info.x + kPanel.x - (i <= 9 ? 15 : 12), info.y + kPanel.y, 14, 8, m->number_font.get());
        leave_out_transparent(label);
        print(label, GuestText(std::format("{:2}", i + 1)));
        label->prevent_animation();
    }
    XIIIPage* const cursor = add_new<XIIIPage, plain_page>(m->cell.get(), m->level_cursor);
    const LevelInfo& info = level_info(m->level_number);
    const Point at = on_screen(info.x + kPanel.x, info.y + 32);
    cursor->create_from_picture(at.x, at.y, GuestText("mnsspotselec"), nullptr, true);
    {
        port::Temporary<std::array<Color, 4>> c;
        *c = {kWhite, m->color1, kBlack, kBlack};
        cursor->paper->replace_ink_and_paper(0, 0, cursor->text_width, cursor->text_height, &(*c)[0], &(*c)[1], &(*c)[2], &(*c)[3]);
    }
    leave_out_transparent(cursor);
    cursor->prevent_animation();
    add_panel_page(m, m->level_name, panel, info.title.get(), 328, 270, 207, 7);
    add_panel_page(m, m->level_text, panel, info.text.get(), 313, 289, 235, 65);
}

void create_riot_page(HGMenuLevel* m) {
    XIIIGraphicNode* const panel = picture_of(m->riot_panel.get());
    add_button<0x4def74>(m, m->join_button, panel, {{0x52fd94, "mnmbtclieC"}, {0x52fda0, "mnmbtclie"}}, 271, 80, kPress);
    add_button<0x4dea2c>(m, m->host_button, panel, {{0x52fd7c, "mnmbtservC"}, {0x52fd88, "mnmbtserv"}}, 271, 57, kPress);
    // No page shows the third one. It is made with the picture of the first one.
    PlateButton* const skirmish = add_new<PlateButton, as<PlateButton, plate_button::construct, 0x4de4e4>>(m->cell.get(), m->skirmish_button);
    plate_button::set_up(skirmish, panel, StoredText{0x52fd64, "mnmbtskirC"}, StoredText{0x52fd70, "mnmbtskir"}, false);
    skirmish->press_sound = kPress;
    skirmish->hover_sound = 0;
    const Point at = on_screen(271, 103);
    button::set_up(skirmish, at.x, at.y, true, GuestText("mnmbtclieC"), nullptr, nullptr, nullptr, nullptr, nullptr);
    skirmish->prevent_animation();
    create_kinds(m, panel);
    create_browser(m, panel);
    create_lobby(m, panel);
    create_settings(m, panel);
    add_button<0x4ddf9c>(m, m->cancel_button, panel, {{0x52fd4c, "mnmbtcanC"}, {0x52fd58, "mnmbtcan"}, true}, 345, 231, kPress);
    for (int32_t i = 0; i < HGMenuLevel::kNames; ++i) {
        NamePage* const p = add_new<NamePage, panel_page::construct_player_name>(m->cell.get(), m->names[i]);
        panel_page::set_panel(p, panel, nullptr);
        p->press_sound = kPress;
        const port::Temporary<Color> black;
        const Point place = on_screen(343, 290 + 17 * i);
        p->create(place.x, place.y, 176, 12, &*black, m->font.get(), true);
        p->prevent_animation();
    }
}
void create_kinds(HGMenuLevel* m, XIIIGraphicNode* panel) {
    add_button<0x4dfa04>(m, m->previous_kind, panel, {{0x52fe18, "mnmbtarrowlC"}, {0x52fe28, "mnmbtarrowl"}}, 382, 77, kPress);
    add_button<0x4df4bc>(m, m->next_kind, panel, {{0x52fdfc, "mnmbtarrowrC"}, {0x52fe0c, "mnmbtarrowr"}}, 429, 77, kPress);
    for (int32_t i = 0; i < HGMenuLevel::kKinds; ++i) {
        PanelPage* const p = add_new<PanelPage, construct_panel_page>(m->cell.get(), m->kind_icons[i]);
        panel_page::set_panel(p, panel, game_kind(i).icon.get());
        const port::Temporary<Color> black;
        const Point at = on_screen(394, 70);
        p->create(at.x, at.y, 33, 33, &*black, m->font.get(), true);
        p->prevent_animation();
    }
}
void create_settings(HGMenuLevel* m, XIIIGraphicNode* panel) {
    for (int32_t i = 0; i < HGMenuLevel::kSettings; ++i) {
        const int32_t y = 15 * i;
        SettingPage* const name = add_new<SettingPage, panel_page::construct_setting>(m->cell.get(), m->setting_names[i]);
        panel_page::set_panel(name, panel, nullptr);
        name->press_sound = kPress;
        name->setting = i;
        const Point at = on_screen(467, 65 + y);
        name->create_black(at.x, at.y, 54, 6);
        name->prevent_animation();
        MenuEdit* const edit = add_new<MenuEdit, menu_edit::construct>(m->cell.get(), m->setting_edits[i]);
        menu_edit::set_unknown(edit, int32_t(guest::to_guest(panel)), 0);
        edit->press_sound = kPress;
        edit->setting = i;
        set_up_edit(edit, 526, 64 + y, 45, 12, m->font.get());
        set_edit_limits(edit, 5, false);
        add_change<tables::kSettingBox>(m, m->setting_boxes[i], i, 0, panel, {0x52fe58, "mnmbtradioC"}, nullptr, 516, 66 + y, kPress);
        add_change<tables::kSettingButton>(m, m->setting_ups[i], i, 1, panel, kArrowUp, kArrowUpMask, 574, 61 + y, kPressArrow);
        add_change<tables::kSettingButton>(m, m->setting_downs[i], i, -1, panel, kArrowDown, kArrowDownMask, 574, 68 + y, kPressArrow);
    }
}
void create_browser(HGMenuLevel* m, XIIIGraphicNode* panel) {
    add_button<0x4e2cec>(m, m->scan_button, panel, {{0x530020, "mnmbtScanC"}, {0x53002c, "mnmbtScan"}}, 271, 103, kPress);
    add_button<0x4e27a4>(m, m->add_button, panel, {{0x530008, "mnmbtaddC"}, {0x530014, "mnmbtadd"}, true}, 276, 273, kPress);
    add_button<0x4e225c>(m, m->remove_button, panel, {{0x52fff0, "mnmbtdelC"}, {0x52fffc, "mnmbtdel"}, true}, 533, 273, kPress);
    add_button<0x4e1d14>(m, m->connect_button, panel, {{0x52ffd8, "mnmbtconnC"}, {0x52ffe4, "mnmbtconn"}, true}, 328, 365, kPressLarge);
    add_panel_page(m, m->connected, panel, StoredText{0x52ffc8, "mnmconnected"}, 287, 169, 286, 10);
    auto* const servers = static_cast<ServerList*>(create<XIIICell, as<XIIICell, plain_cell, tables::kServerList>, ServerList>());
    m->servers.value = guest::to_guest(servers);
    m->append(servers);
    place_cell(servers, 276, 156, 295, 100);
    create_transparent(add_scroll_bar(m, m->servers_bar, panel, servers), 573, 155, 10, 103);
    struct Title { StoredText mask; int32_t x, width; };
    constexpr Title kTitles[] = {{{0x52ffc0, "mnmname"}, 290, 33}, {{0x52ffb4, "mnmlevel"}, 387, 37}, {{0x52ffac, "mnmtype"}, 447, 28}, {{0x52ffa4, "mnmping"}, 521, 24}, {{0x52ff98, "mnmplayers"}, 529, 53}};
    for (int32_t i = 0; i < 5; ++i) add_panel_page(m, m->server_titles[i], panel, kTitles[i].mask, kTitles[i].x, 148, kTitles[i].width, 5, false);
    add_panel_page(m, m->disconnected, panel, StoredText{0x52ff8c, "mnmserdis"}, 299, 169, 262, 10);
    add_panel_page(m, m->kicked, panel, StoredText{0x52ff80, "mnmserkick"}, 299, 169, 262, 10);
    add_button<0x4e15d4>(m, m->disconnected_ok, panel, {kOk, kOkMask, true}, 388, 206, kPress);
    add_panel_page(m, m->address_title, panel, StoredText{0x52ff64, "mnmip"}, 385, 169, 90, 8);
    add_panel_page(m, m->address_box, panel, StoredText{0x52ff5c, "mnmtxt"}, 345, 192, 177, 15);
    auto* const address = static_cast<CenteredEdit*>(create<MenuEdit, as<MenuEdit, menu_edit::construct, tables::kAddressEdit>, CenteredEdit>());
    m->address.value = guest::to_guest(address);
    m->cell->append(address);
    menu_edit::set_unknown(address, int32_t(guest::to_guest(panel)), 0);
    set_up_edit(address, 346, 195, 175, 13, m->font.get());
    set_edit_limits(address, 15, false);
    add_button<0x4e09ec>(m, m->address_ok, panel, {kOk, kOkMask, true}, 437, 231, kPress);
    add_panel_page(m, m->servers_title, panel, StoredText{0x52ff50, "mnservers"}, 390, 128, 80, 10);
}
void create_lobby(HGMenuLevel* m, XIIIGraphicNode* panel) {
    add_button<0x4e420c>(m, m->bot_button, panel, {{0x530114, "mnmbtbotC"}, {0x530120, "mnmbtbot"}, true}, 276, 273, kPress);
    add_button<0x4e3cc4>(m, m->kick_button, panel, {{0x5300fc, "mnmbtkickC"}, {0x530108, "mnmbtkick"}, true}, 533, 273, kPress);
    add_button<0x4e377c>(m, m->start_button, panel, {{0x5300e4, "mnmbtstartC"}, {0x5300f0, "mnmbtstart"}, true}, 328, 365, kPressLarge);
    add_panel_page(m, m->waiting, panel, StoredText{0x5300dc, "mnmwait"}, 325, 169, 210, 22);
    add_button<0x4e3234>(m, m->go_button, panel, {{0x5300c8, "mnmbtgoC"}, {0x5300d4, "mnmbtgo"}, true}, 437, 231, kPress);
    add_panel_page(m, m->levels_title, panel, StoredText{0x5300bc, "mnmlevels"}, 390, 128, 80, 10);
}

void create_options_page(HGMenuLevel* m) {
    constexpr int32_t kSliderY[] = {52, 72, 92, 158, 189};
    constexpr Point kBoxPlaces[] = {{117, 256}, {117, 274}, {117, 293}, {285, 256}, {285, 274}, {285, 293}, {151, 337}, {200, 337}, {238, 337}};
    for (int32_t i = 0; i < HGMenuLevel::kSliders; ++i) {
        const addr block = allocate(sizeof(Slider));
        Slider* const s = block ? slider::construct(guest::ptr<Slider>(block), m->cell.get(), i) : nullptr;
        m->sliders[i].value = guest::to_guest(s);
        m->cell->append(s);
        create_transparent(s, 386, kSliderY[i] + 39, 190, 9);
        leave_out_transparent(s);
        s->prevent_animation();
    }
    for (int32_t i = 0; i < HGMenuLevel::kBoxes; ++i) {
        const addr block = allocate(sizeof(OptionBox));
        OptionBox* const b = block ? option_box::construct(guest::ptr<OptionBox>(block), m->cell.get(), i, false) : nullptr;
        m->option_boxes[i].value = guest::to_guest(b);
        m->cell->append(b);
        create_transparent(b, kBoxPlaces[i].x + 252, kBoxPlaces[i].y + 40, 6, 6);
        leave_out_transparent(b);
        b->prevent_animation();
    }
}

namespace {
CenteredEdit* add_name(HGMenuLevel* m, Ptr<CenteredEdit>& member, XIIIGraphicNode* panel) {
    auto* const e = static_cast<CenteredEdit*>(create<MenuEdit, as<MenuEdit, menu_edit::construct, tables::kSaveEdit>, CenteredEdit>());
    member.value = guest::to_guest(e);
    m->cell->append(e);
    menu_edit::set_unknown(e, int32_t(guest::to_guest(panel)), 0);
    set_up_edit(e, 325, 297, 210, 13, the_menu()->font.get());
    leave_out_transparent(e);
    return e;
}
template <addr Table> void add_silent_button(HGMenuLevel* m, Ptr<PlateButton>& member, XIIIGraphicNode* panel, const Look& look, int32_t x, int32_t y) {
    set_up_button(add_new<PlateButton, as<PlateButton, plate_button::construct, Table>>(m->cell.get(), member), panel, look, x, y);
}
} // namespace
void create_save_page(HGMenuLevel* m) {
    XIIIGraphicNode* const panel = picture_of(m->save_panel.get());
    place_cell(add_new<SaveList, save_list::construct>(m, m->saves), 324, 81, 212, 166);
    create_transparent(add_scroll_bar(m, m->saves_bar, panel, m->saves.get()), 541, 81, 10, 168);
    add_silent_button<0x4e533c>(m, m->remove_save, panel, {kRemoveSave, kRemoveSaveMask}, 504, 62);
    call(add_name(m, m->save_name, panel), EditBox::kSetMaximumLength, 24u);
    add_silent_button<0x4e4754>(m, m->save_button, panel, {{0x530194, "mnsbtsaveC"}, {0x5301a0, "mnsbtsave"}}, 327, 365);
}
void create_load_page(HGMenuLevel* m) {
    XIIIGraphicNode* const panel = picture_of(m->load_panel.get());
    place_cell(add_new<SaveList, save_list::construct>(m, m->loads), 324, 81, 212, 166);
    ScrollBar* const bar = add_scroll_bar(m, m->loads_bar, panel, m->loads.get());
    bar->delay = 3;
    create_transparent(bar, 541, 81, 10, 168);
    add_silent_button<0x4e5dcc>(m, m->remove_load, panel, {kRemoveSave, kRemoveSaveMask}, 504, 62);
    control::disable(add_name(m, m->load_name, panel));
    add_silent_button<0x4e5884>(m, m->load_button, panel, {{0x53020c, "mnlbtloadC"}, {0x530218, "mnlbtload"}}, 327, 365);
}
} // namespace level
} // namespace hgn::screens
