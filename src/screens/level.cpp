#include "screens/level.h"
#include "screens/statistics.h"
#include "ui/buttons.h"
#include "ui/sprite.h"
#include <cstdio>
#include <format>

namespace hgn::screens {
namespace menu {
void go_to_page(int32_t page) { level::go_to_page(the_menu(), page); }
void start_level(int32_t stage) { level::start_level(the_menu(), stage); }
void next_game_type(int32_t by) { level::next_kind(the_menu(), by); }
void choose_level(int32_t level) { level::choose_level(the_menu(), level); }
void scroll_statistics(int32_t by) { statistics::scroll(the_menu(), by); }
void quit() { level::quit(the_menu()); }
void resume() { level::resume(the_menu()); }
void restart() { level::restart(the_menu()); }
void leave_mission() { level::leave_mission(the_menu()); }
void show_credits() { level::show_credits(the_menu()); }
void stop_credits() { level::stop_credits(the_menu()); }
void take_player_names() { level::take_player_names(the_menu()); }
void use_player() { level::use_player(the_menu()); }
void remove_player() { level::remove_player(the_menu()); }
void scan() { level::scan(the_menu()); }
void remove_address() { level::remove_address(the_menu()); }
void add_computer_player() { level::add_computer_player(the_menu()); }
void kick() { level::kick(the_menu()); }
void join_address() { level::join_address(the_menu()); }
void remove_save() { level::remove_save(the_menu()); }
void save_game() { level::save_game(the_menu()); }
void load_game() { level::load_game(the_menu()); }
void player_clicked() { level::player_clicked(the_menu()); }
void accept_save_name() { level::accept_save_name(the_menu()); }
void leave_save_name() { level::leave_save_name(the_menu()); }
void change_setting(int32_t setting, int32_t by) { level::change_setting(the_menu(), setting, by); }
void enter_setting(int32_t setting, int32_t value) { level::enter_setting(the_menu(), setting, value); }
void next_color(int32_t what, int32_t by) { level::next_color(the_menu(), what, by); }
void next_icon(int32_t what, int32_t by) { level::next_icon(the_menu(), what, by); }
void set_option(int32_t option, bool on) { level::set_option(the_menu(), option, on); }
void leave_statistics(bool again) { statistics::leave(the_menu(), again); }
void take_save_name(const char* name) { level::take_save_name(the_menu(), name); }
void show_names(const ProfileData* player) { level::show_names(the_menu(), player); }
void set_slider(int32_t slider, int32_t percent) { level::set_slider(the_menu(), slider, percent); }
void set_colors(int32_t color1, int32_t color2) { level::set_colors(the_menu(), color1, color2); }
void set_icons(int32_t shirt, int32_t team) { level::set_icons(the_menu(), shirt, team); }
void set_addresses(int32_t count, const Address* addresses) { level::set_addresses(the_menu(), count, addresses); }
void show_chosen_save(bool on) { level::show_chosen_save(the_menu(), on); }
void play_credits() { level::play_credits(the_menu()); }
void end_credits() { level::end_credits(the_menu()); }
bool can_host() { return level::can_host(the_menu()); }
bool can_join() { return level::can_join(the_menu()); }
int32_t copy_addresses(Ptr<Address>* to) { return level::copy_addresses(the_menu(), to); }
} // namespace menu

namespace session {
void end_mission() {
    end();
    forget_players();
    if (level()) {
        XIIILevel* const running = level().get();
        call(running, XIIILevel::kOnDestroy);
        MediaList::stop(running->sounds.get());
        MediaList::stop(running->movies.get());
        destroy_object(running);
        level().value = 0;
    }
    if (rules()) destroy_object(rules().get());
    rules().value = 0;
    clear_team_pictures(team_pictures());
}
} // namespace session

namespace level {
namespace {
constexpr int32_t kPanelWidth = 355, kPanelHeight = 380;
void show_disabled(XIIIControl* c) {
    control::disable(c);
    c->force_animation();
}
void show_with(XIIIControl* c, bool on) {
    set_enabled(c, on);
    c->force_animation();
}
void end_every_game() {
    using namespace session;
    if (game()->guest) leave();
    if (game()->hosting) close();
    if (game()->alone) end_alone();
}
void hide_kinds(HGMenuLevel* m) {
    prevent(m->previous_kind.get(), m->next_kind.get());
    if (m->kind_name) {
        m->kind_name->prevent_animation();
        destroy(m->kind_name);
    }
    prevent_all(m->kind_icons);
}
void show_riot(HGMenuLevel* m) {
    cut_panel(m, m->riot_panel.get(), GuestText("mnpriot"));
    m->riot_panel->force_animation();
    plate_button::choose(m->menu_bar[2].get());
    force(m->menu_bar[2].get(), m->join_button.get(), m->host_button.get());
}
void show_pressed(PlateButton* b) {
    plate_button::choose(b);
    b->force_animation();
}
void show_lobby_buttons(HGMenuLevel* m, bool can_start) {
    show_with(m->start_button.get(), can_start);
    show_disabled(m->bot_button.get());
    show_disabled(m->kick_button.get());
}
void show_server_titles(HGMenuLevel* m) {
    m->servers->force_animation();
    for (int32_t i = 0; i < 4; ++i) m->server_titles[i]->force_animation();
}
void show_cancel(HGMenuLevel* m, int32_t x) {
    m->cancel_button->set_location(menu_place().x + x, menu_place().y + 231);
    m->cancel_button->force_animation();
}
void stop_sounds(HGMenuLevel* m) {
    m->sounds->prevent_animation();
    sounds::stop_ambient();
}

void open_browser(HGMenuLevel* m) {
    enable_bar(m, HGMenuLevel::kMenuBar, true);
    show_bar(m, HGMenuLevel::kMenuBar);
    show_riot(m);
    m->servers_title->force_animation();
    m->searching ? plate_button::choose(m->scan_button.get()) : plate_button::release(m->scan_button.get());
    m->scan_button->force_animation();
    show_pressed(m->join_button.get());
    show_disabled(m->connect_button.get());
    show_with(m->add_button.get(), true);
    show_disabled(m->remove_button.get());
    hide_kinds(m);
    hide_settings(m);
    show_server_titles(m);
    session::browse(m->player_name.data.get());
    if (!m->searching) scan(m);
}
void open_browser_ready(HGMenuLevel* m) {
    show_bar(m, HGMenuLevel::kMenuBar);
    show_riot(m);
    force(m->servers_title.get(), m->scan_button.get());
    show_pressed(m->join_button.get());
    const match::FoundHost* const host = server_list::chosen(m->servers.get());
    show_with(m->connect_button.get(), host && (host->answered || !host->typed));
    show_with(m->add_button.get(), true);
    show_with(m->remove_button.get(), host && host->typed);
    show_server_titles(m);
    hide_kinds(m);
    hide_settings(m);
}
void open_lobby(HGMenuLevel* m) {
    show_bar(m, HGMenuLevel::kMenuBar);
    enable_bar(m, HGMenuLevel::kMenuBar, false);
    show_riot(m);
    control::disable(m->join_button.get());
    show_pressed(m->host_button.get());
    show_lobby_buttons(m, false);
    show_kind(m, false);
    show_settings(m, false);
    for (Ptr<NamePage>& name : m->names) {
        name->force_animation();
        control::enable(name.get());
    }
    write_name(m->names[0].get(), m->player_name.data.get());
    force(m->waiting.get(), m->go_button.get());
    show_cancel(m, 345);
    const char* const text = file_list::chosen_text(m->files.get());
    const GuestText line(std::format("{}~{}~{}~1", char('0' + file_list::chosen_index(m->files.get())), text ? text : "(null)", int32_t(m->kind_of_game)));
    session::host(line, m->player_name.data.get());
}
void open_joined(HGMenuLevel* m) {
    show_bar(m, HGMenuLevel::kMenuBar);
    enable_bar(m, HGMenuLevel::kMenuBar, false);
    show_riot(m);
    m->servers_title->force_animation();
    show_pressed(m->join_button.get());
    control::disable(m->host_button.get());
    show_disabled(m->connect_button.get());
    show_with(m->add_button.get(), true);
    show_disabled(m->remove_button.get());
    show_kind(m, false);
    show_settings(m, false);
    for (int32_t i = 1; i < HGMenuLevel::kNames; ++i) write_name(m->names[i].get(), nullptr);
    for (Ptr<NamePage>& name : m->names) {
        name->force_animation();
        control::disable(name.get());
    }
    write_name(m->names[0].get(), m->player_name.data.get());
    session::join(server_list::chosen(m->servers.get()));
    m->connected->force_animation();
    show_cancel(m, 388);
}
void show_message_page(HGMenuLevel* m, int32_t bar) { // without the lists and the settings of a match
    show_bar(m, bar);
    enable_bar(m, bar, false);
    show_riot(m);
    show_pressed(m->join_button.get());
    control::disable(m->host_button.get());
    show_disabled(m->connect_button.get());
}
void open_files_page(HGMenuLevel* m, XIIISprite* panel, const char* mask, int32_t bar) {
    show_bar(m, bar);
    cut_panel(m, panel, GuestText(mask));
    panel->force_animation();
    plate_button::choose(m->menu_bar[3].get());
}
void reset_kinds() {
    for (int32_t kind = 0; kind < HGMenuLevel::kKinds; ++kind)
        for (GameSetting& s : game_kind(kind).settings) {
            s.value = s.usual_value;
            s.chosen = s.usually_chosen;
        }
}
} // namespace

void do_timer(HGMenuLevel* m) { XIIILevel::Own::do_timer(m); }
void on_select_frame(HGMenuLevel* m) {
    if (m->end_of_match == 1) {
        m->searching = false;
        m->end_of_match = 0;
    } else if (m->end_of_match == 2) {            // the host is gone
        the_menu()->in_mission = false;
        session::end_mission();
        session::leave();
        go_to_page(the_menu(), HGMenuLevel::kDisconnected);
        m->end_of_match = 0;
    }
    if (m->frames_to_tune) ++m->frames_to_tune;
    if (m->frames_to_tune == 3) {
        m->frames_to_tune = 0;
        call(m->tune.get(), XIIIMediaNode::kSetRepeats, 1);
        m->tune_loop->set_volume(-3);
        call(m->tune_loop.get(), XIIIMediaNode::kSetRepeats, -1);
        m->tune->play(nullptr);
        m->tune_loop->play(nullptr);
    }
}
void on_pause(HGMenuLevel* m) {
    XIIILevel::Own::on_pause(m);
    background::clear(m->background.get());
    destroy(m->unknown_a0);
    the_engine()->hide_cursor();
}
void on_resume(HGMenuLevel* m) {
    XIIILevel::Own::on_resume(m);
    XIIIEngine* const engine = the_engine();
    call(engine, XIIIEngine::kSetPulseDuration, 1000u);
    engine->show_cursor(true);
    call(engine, XIIIEngine::kSetFramesPerPulse, 0u);
    call(engine, XIIIEngine::kSetFramesPerPulse, 24u);
    if (m->page == HGMenuLevel::kMain) session::forget_players();
    if (m->page == HGMenuLevel::kRiot) {
        session::forget_players();
        for (PlateButton* const b : {m->host_button.get(), m->join_button.get()}) {
            plate_button::release(b);
            b->force_animation();
        }
    }
    if (m->page != HGMenuLevel::kWon && m->page != HGMenuLevel::kLost) m->sounds->force_animation();
    m->background->force_animation();
    m->curtain->prevent_animation();
    m->cell->force_animation();
    for (Ptr<PlateButton>& b : m->mission_bar) button::show_state_now(b.get());
    for (Ptr<PlateButton>& b : m->menu_bar) button::show_state_now(b.get());
    show_bar(m, m->in_mission ? HGMenuLevel::kMissionBar : HGMenuLevel::kMenuBar);
    m->main_panel->force_animation();
    if (!m->match_left) return;
    m->match_left = false;
    m->in_mission = false;
    session::end_mission();
}

void show_bar(HGMenuLevel* m, int32_t bar) {
    if (bar == HGMenuLevel::kNoBar) {
        for (auto* const buttons : {&m->mission_bar, &m->menu_bar})
            for (Ptr<PlateButton>& b : *buttons) {
                b->prevent_animation();
                plate_button::release(b.get());
            }
    } else if (bar == HGMenuLevel::kMenuBar) {
        for (int32_t i = 0; i < 6; ++i) {
            m->mission_bar[i]->prevent_animation();
            m->menu_bar[i]->force_animation();
            m->home->force_animation();
        }
    } else if (bar == HGMenuLevel::kMissionBar) {
        for (int32_t i = 0; i < 6; ++i) {
            m->mission_bar[i]->force_animation();
            m->menu_bar[i]->prevent_animation();
        }
    }
}
void enable_bar(HGMenuLevel* m, int32_t bar, bool on) {
    if (bar == HGMenuLevel::kNoBar) {
        prevent_all(m->mission_bar);
        prevent_all(m->menu_bar);
    } else if (bar == HGMenuLevel::kMenuBar) for (Ptr<PlateButton>& b : m->menu_bar) set_enabled(b.get(), on);
    else if (bar == HGMenuLevel::kMissionBar) for (Ptr<PlateButton>& b : m->mission_bar) set_enabled(b.get(), on);
}
void set_background(HGMenuLevel* m, addr behind, bool in_mission) {
    background::paint(m->background.get(), behind, m->tint.get());
    cut_panel(m, m->main_panel.get(), GuestText(in_mission ? "mnihead" : "mnphead"));
}
void cut_panel(HGMenuLevel* m, XIIISprite* panel, const char* mask) {
    Frame* const frame = static_cast<Sequence*>(panel->first.get())->first_frame();
    XIIIGraphicNode* picture = frame ? frame->graphic() : nullptr;
    if (!picture) {
        picture = m->graphics->add_empty(kPanelWidth, kPanelHeight);
        if (frame) call(frame, XIIINode::kSetData, picture);
        else sequence::add_graphic(panel->sequence.get(), picture, 0, 0, 1);
    }
    picture->copy_part(m->background->picture.get(), menu_place().x + kPanel.x, menu_place().y + kPanel.y, 0, 0, kPanelWidth, kPanelHeight);
    if (const addr alpha = platform::load_alpha(mask)) {
        constexpr port::Original<void(addr, addr, uint32_t, int32_t, int32_t)> blend_mask{"xiiigame", 0x10012920, port::Convention::Cdecl};
        if (const addr pixels = picture->create_lock()) {
            blend_mask(pixels, alpha, 0, kPanelWidth, kPanelHeight);
            picture->release_lock();
        }
        platform::destroy_alpha(alpha);
    }
    call(picture, XIIIGraphicNode::kSetDefaultSourceKey);
    panel->prevent_animation();
}

void show_players(HGMenuLevel* m) {
    cut_panel(m, m->players_panel.get(), GuestText("mnid"));
    m->players_panel->force_animation();
    plate_button::choose(m->menu_bar[0].get());
    force(m->create_player.get(), m->remove_player.get(), m->profiles.get(), m->name_edit.get(), m->team_edit.get());
    for (int32_t i = 0; i < 4; ++i) force(m->color_buttons[i].get(), m->icon_buttons[i].get());
    m->confirm_player->force_animation();
}
void show_season(HGMenuLevel* m) {
    cut_panel(m, m->season_panel.get(), GuestText("mnseason"));
    m->season_panel->force_animation();
    plate_button::choose(m->menu_bar[1].get());
    for (int32_t i = 0; i <= m->last_level; ++i) force(m->level_marks[i].get(), m->level_labels[i].get());
    force(m->level_cursor.get(), m->level_name.get(), m->level_text.get(), m->start_season.get());
}
void show_options(HGMenuLevel* m) {
    cut_panel(m, m->options_panel.get(), GuestText("mnoptions"));
    m->options_panel->force_animation();
    plate_button::choose(m->menu_bar[4].get());
    force_all(m->sliders);
    force_all(m->option_boxes);
    const auto profile = [&] { return profile_list::current(m->profiles.get()); };
    const int32_t master = files::get_master_volume(); // -100 to 0
    profile()->master_volume = master;
    slider::set(m->sliders[0].get(), master + 100);
    const int32_t music = files::get_music_volume();
    profile()->music_volume = music;
    slider::set(m->sliders[1].get(), music + 100);
    slider::set(m->sliders[2].get(), profile()->effects_volume);
    slider::set(m->sliders[3].get(), profile()->game_speed);
    slider::set(m->sliders[4].get(), profile()->scroll_speed);
}

void hide_all(HGMenuLevel* m) {
    prevent(m->curtain.get(), m->home.get(), m->main_panel.get());
    show_bar(m, HGMenuLevel::kNoBar);
    enable_bar(m, HGMenuLevel::kMenuBar, true);
    enable_bar(m, HGMenuLevel::kMissionBar, true);
    prevent(m->files.get(), m->players_panel.get(), m->create_player.get(), m->remove_player.get(), m->profiles.get(), m->name_edit.get(), m->team_edit.get());
    for (int32_t i = 0; i < 4; ++i) prevent(m->color_buttons[i].get(), m->icon_buttons[i].get());
    prevent(m->shirt_picture.get(), m->team_picture.get(), m->confirm_player.get(), m->season_panel.get());
    const auto hide = [](PlateButton* b, bool enabled) {
        set_enabled(b, enabled);
        b->prevent_animation();
    };
    hide(m->start_season.get(), true);
    for (int32_t i = 0; i < HGMenuLevel::kLevels; ++i) prevent(m->level_marks[i].get(), m->level_labels[i].get());
    prevent(m->level_cursor.get(), m->level_name.get(), m->level_text.get(), m->riot_panel.get(), m->join_button.get(), m->host_button.get());
    for (PlateButton* const b : {m->join_button.get(), m->host_button.get()}) {
        plate_button::release(b);
        control::enable(b);
    }
    m->scan_button->prevent_animation();
    hide(m->add_button.get(), true);
    hide(m->remove_button.get(), true);
    hide(m->bot_button.get(), false);
    hide(m->kick_button.get(), false);
    hide(m->start_button.get(), true);
    hide(m->connect_button.get(), true);
    control::disable(m->connect_button.get());
    prevent(m->waiting.get(), m->connected.get(), m->go_button.get(), m->cancel_button.get(), m->servers.get(), m->address_title.get(), m->address_box.get(), m->address.get(), m->address_ok.get(), m->levels_title.get(),
        m->servers_title.get(), m->disconnected.get(), m->disconnected_ok.get(), m->go_button.get());
    hide_kinds(m);
    hide_settings(m);
    prevent_all(m->names);
    m->servers->prevent_animation();
    prevent_all(m->server_titles);
    prevent(m->save_panel.get(), m->saves.get(), m->saves_bar.get(), m->save_button.get(), m->save_name.get(), m->remove_save.get());
    prevent(m->load_panel.get(), m->loads.get(), m->loads_bar.get(), m->load_button.get(), m->load_name.get(), m->remove_load.get());
    m->options_panel->prevent_animation();
    prevent_all(m->sliders);
    prevent_all(m->option_boxes);
    objectives::hide(m);
}

void go_to_page(HGMenuLevel* m, int32_t page) {
    if (page == m->page && page != HGMenuLevel::kPlayers && page != HGMenuLevel::kBrowseReady) {
        if (page == HGMenuLevel::kObjectives) objectives::show(m);
        return;
    }
    if (page == HGMenuLevel::kMain) end_every_game();
    hide_all(m);
    XIIIEngine* const engine = the_engine();
    const Point menu = menu_place();
    const int32_t bar = m->in_mission ? HGMenuLevel::kMissionBar : HGMenuLevel::kMenuBar;
    switch (page) {
    case HGMenuLevel::kPublisher:
        engine->hide_cursor();
        m->background->prevent_animation();
        force(m->curtain.get(), m->publisher.get());
        break;
    case HGMenuLevel::kDeveloper:
        engine->retire(m->publisher.get());
        force(m->curtain.get(), m->developer.get());
        break;
    case HGMenuLevel::kIntroduction: {
        engine->retire(m->developer.get());
        call(m->film_cell.get(), XIIICell::kSetBounds, menu.x, menu.y + 60, 640, 360);
        m->curtain->force_animation();
        m->film_sprite->purpose = FilmSprite::kIntroduction;
        const port::Temporary<Color> black;
        sprite::play_movie(m->film_sprite.get(), GuestText("intro"), &*black, true, false);
        m->film_cell->force_animation();
        break;
    }
    case HGMenuLevel::kAfterIntroduction:
        m->film_sprite->prevent_animation();
        call(m->film_cell.get(), XIIICell::kSetBounds, menu.x, menu.y, 640, 480);
        m->curtain->prevent_animation();
        m->background->force_animation();
        engine->show_cursor(true);
        m->cell->append(m->film_sprite.get());    // does nothing: it stays in its own cell
        m->sounds->force_animation();
        go_to_page(m, HGMenuLevel::kMain);
        return;
    case HGMenuLevel::kMain:
        m->in_mission = m->can_resume = false;
        show_bar(m, HGMenuLevel::kMenuBar);
        force(m->main_panel.get(), m->home.get());
        if (profile_list::index(m->profiles.get()) < 0) {
            go_to_page(m, HGMenuLevel::kPlayers);
            return;
        }
        break;
    case HGMenuLevel::kPlaying: m->in_mission = m->can_resume = true; break;
    case HGMenuLevel::kMissionMenu:
        m->in_mission = true;
        show_bar(m, HGMenuLevel::kMissionBar);
        force(m->main_panel.get(), m->home.get());
        break;
    case HGMenuLevel::kObjectives:
        show_bar(m, HGMenuLevel::kMissionBar);
        if (session::game()->hosting) force(m->main_panel.get(), m->home.get());
        else {
            enable_bar(m, HGMenuLevel::kMissionBar, true);
            m->main_panel->force_animation();
        }
        objectives::show(m);
        break;
    case HGMenuLevel::kLoad:
        if (!m->in_mission) end_every_game();
        open_files_page(m, m->load_panel.get(), "mnload", bar);
        force(m->loads.get(), m->loads_bar.get());
        call(m->load_name.get(), XIIIPage::kClearPaper);
        m->load_name->force_animation();
        show_disabled(m->remove_load.get());
        break;
    case HGMenuLevel::kSave:
        if (!m->in_mission) end_every_game();
        open_files_page(m, m->save_panel.get(), "mnsave", HGMenuLevel::kMissionBar);
        force(m->saves.get(), m->saves_bar.get());
        call(m->save_name.get(), XIIIPage::kClearPaper);
        m->save_name->force_animation();
        control::focus(m->save_name.get());
        show_disabled(m->remove_save.get());
        break;
    case HGMenuLevel::kPlayers: {
        if (!m->in_mission) end_every_game();
        show_bar(m, HGMenuLevel::kMenuBar);
        show_players(m);
        enable_bar(m, HGMenuLevel::kMenuBar, false);
        PlateButton* const own = m->menu_bar[0].get();
        control::enable(own);
        show_pressed(own);
        m->home->force_animation();
        break;
    }
    case HGMenuLevel::kSeason:
        show_bar(m, HGMenuLevel::kMenuBar);
        show_season(m);
        m->home->force_animation();
        choose_level(m, m->level_number);
        session::play_alone();
        break;
    case HGMenuLevel::kWon:
    case HGMenuLevel::kLost:
        m->can_resume = false;
        stop_sounds(m);
        enable_bar(m, HGMenuLevel::kMenuBar, false);
        enable_bar(m, HGMenuLevel::kMissionBar, false);
        statistics::create(m);
        break;
    case HGMenuLevel::kRiot:
        if (!m->in_mission) end_every_game();
        show_bar(m, HGMenuLevel::kMenuBar);
        show_riot(m);
        hide_kinds(m);
        reset_kinds();
        hide_settings(m);
        m->home->force_animation();
        break;
    case HGMenuLevel::kCreate:
    case HGMenuLevel::kCreateReady: {
        const bool ready = page == HGMenuLevel::kCreateReady;
        if (session::game()->guest) session::leave();
        if (session::game()->alone) session::end_alone();
        show_bar(m, HGMenuLevel::kMenuBar);
        show_riot(m);
        m->levels_title->force_animation();
        show_pressed(m->host_button.get());
        show_lobby_buttons(m, ready);
        if (ready) m->files->force_animation();
        else {
            const GuestText name("mplevel");
            list_levels(m, name, name);
        }
        show_kind(m, true);
        show_settings(m, true);
        break;
    }
    case HGMenuLevel::kHosting: open_lobby(m); break;
    case HGMenuLevel::kBrowse:
        if (session::game()->hosting) session::close();
        if (session::game()->guest) session::leave();
        if (session::game()->alone) session::end_alone();
        open_browser(m);
        break;
    case HGMenuLevel::kBrowseReady:
        if (session::game()->hosting) session::close();
        if (session::game()->alone) session::end_alone();
        open_browser_ready(m);
        break;
    case HGMenuLevel::kJoined: open_joined(m); break;
    case HGMenuLevel::kDisconnected:
        show_message_page(m, HGMenuLevel::kMenuBar);
        hide_kinds(m);
        hide_settings(m);
        (m->sent_away ? m->kicked : m->disconnected)->force_animation();
        m->sent_away = false;
        m->disconnected_ok->force_animation();
        break;
    case HGMenuLevel::kAddAddress: {
        auto& box = reinterpret_cast<Ptr<XIIIObject>&>(session::game()->waiting_box);
        if (box) destroy_object(box.get());
        box.value = 0;
        show_message_page(m, HGMenuLevel::kMenuBar);
        force(m->address_title.get(), m->address.get());
        call(m->address.get(), XIIIPage::kClearPaper);
        control::focus(m->address.get());
        force(m->address_box.get(), m->address_ok.get());
        show_cancel(m, 345);
        break;
    }
    case HGMenuLevel::kDisconnectedInGame:
        show_message_page(m, HGMenuLevel::kMissionBar);
        hide_kinds(m);
        hide_settings(m);
        m->disconnected->force_animation();
        show_disabled(m->disconnected_ok.get());
        break;
    case HGMenuLevel::kOptions:
        if (!m->in_mission) end_every_game();
        show_bar(m, m->in_mission ? HGMenuLevel::kMissionBar : HGMenuLevel::kMenuBar);
        show_options(m);
        break;
    default: break;
    }
    m->page = page;
}

void list_levels(HGMenuLevel* m, const char* folder, const char* file) {
    constexpr int32_t kMost = 15, kLineHeight = 14, kHeight = 98;
    for (XIIINode *n = m->files->first.get(), *next; n; n = next) {
        next = n->next.get();
        the_engine()->retire(n);
    }
    struct Buffers {
        files::Path root, name, path, title, text;
        int32_t number, at;
        uint32_t bytes;
    };
    port::Temporary<Buffers> b;
    files::get_folder_name(files::kGame, b->root.data());
    int32_t y = 0;
    for (int32_t i = 0; i < kMost && y < kHeight; ++i) {
        std::snprintf(b->name.data(), b->name.size(), "%s%d", file, i);
        files::append_to_path(b->root.data(), folder, b->path.data());
        files::append_to_path(b->path.data(), b->name.data(), b->path.data());
        if (!files::validate_file_name(1, true, b->path.data(), b->path.data())) continue;
        if (const addr archive = files::open_compound(b->path.data(), false)) {
            XIIIFileStream* const stream = create<XIIIFileStream, construct_file_stream>();
            if (files::lookup_compound(archive, GuestText("save"), &b->at, &b->bytes)) {
                stream->open_compound(archive);
                stream->read_line(b->title.data());
                stream->read_integer(&b->number);
                stream->read_line(b->text.data());
            } else if (files::lookup_compound(archive, GuestText("level"), &b->at, &b->bytes)) {
                stream->open_compound(archive);
                stream->read_line(b->text.data());
                stream->read_line(b->title.data());
                if (!b->title[0]) std::strcpy(b->title.data(), "<NO NAME>");
            } else {
                std::strcpy(b->text.data(), "LEVEL");
                std::strcpy(b->title.data(), b->name.data());
                make_upper(b->title.data());
            }
            destroy_object(stream);
            files::get_compound_name(archive, b->path.data());
            files::close_compound(archive);
        }
        make_upper(b->text.data());
        make_upper(b->title.data());
        make_upper(b->name.data());
        const addr block = allocate(sizeof(FileListPage));
        FileListPage* const p = block ? file_list::construct(guest::ptr<FileListPage>(block), b->path.data(), b->name.data(), uint32_t(i), b->title.data()) : nullptr;
        m->files->append(p);
        port::Temporary<Color> color;
        *color = kTransparent;
        p->create(0, y, 290, 11, &*color, m->font.get(), true);
        p->press_sound = 13;
        print(p, GuestText(std::format("{} - {}", b->name.data(), b->title.data())));
        leave_out_transparent(p);
        call(p, XIIISprite::kSetTransparencyCheck, false);
        y += kLineHeight;
    }
    m->files->force_animation();
}
} // namespace level
} // namespace hgn::screens
