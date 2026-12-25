// Missions, the films around them, and saved games.
#include "screens/level.h"
#include "screens/statistics.h"
#include "screens/tables.h"
#include "ui/media.h"
#include "ui/sprite.h"
#include <cstdio>
#include <format>

namespace hgn::screens::level {
namespace {
constexpr StoredText kBriefingTitle{0x530284, "mnslvlnbrf"};
constexpr int32_t kPicturesOfBriefing = 4;
struct BriefingPicture { Ptr<const char> name; uint32_t frame; };
const BriefingPicture* briefing_pictures(int32_t level) { return guest::ptr<const BriefingPicture>(kProgram.at(0x52ec48)) + level * kPicturesOfBriefing; }

XIIICommandNode* construct_subtitle(XIIICommandNode* n) {
    construct_command_node(kProgram, n);
    use_table(n, tables::kSubtitleCommand);
    return n;
}
void stop_sounds(HGMenuLevel* m) {
    m->sounds->prevent_animation();
    sounds::stop_ambient();
}
void darken(HGMenuLevel* m) {                     // the black page over everything, on the screen at once
    m->curtain->force_animation();
    call(m->curtain.get(), XIIINode::kMoveToLast);
    the_engine()->timer();
    the_engine()->timer();
}
void go_on(HGMenuLevel* m) {                      // with the mission that lies under the menu
    call(the_menu(), XIIILevel::kSetLeaveMode, int32_t(XIIILevel::kPause));
    call(the_engine(), XIIIEngine::kSelectLevel, session::level().get());
    stop_sounds(m);
}
void stop_film(FilmSprite* s) {
    s->purpose = FilmSprite::kNone;
    if (XIIIMediaNode* const film = s->film()) film->stop();
    s->prevent_animation();
}
XIIIMediaNode* play_film(FilmSprite* s, FilmSprite::Purpose purpose, int32_t y, const char* file) {
    s->purpose = purpose;
    s->set_location(0, y);
    const port::Temporary<Color> black;
    sprite::play_movie(s, file, &*black, false, false);
    s->film()->set_position(0);
    return s->film();
}
void play_films(HGMenuLevel* m, FilmSprite::Purpose purpose, const char* film, const char* subtitles) {
    force(m->curtain.get(), m->film_cell.get());
    XIIIMediaNode* const picture = play_film(m->film_sprite.get(), purpose, 40, film);
    XIIIMediaNode* const text = play_film(m->subtitles.get(), purpose, 440, subtitles);
    call(text, MovieNode::kSetClock, picture);
}
} // namespace

void choose_level(HGMenuLevel* m, int32_t level) {
    XIIIGraphicNode* const panel = picture_of(m->season_panel.get());
    const LevelInfo& info = level_info(level);
    m->level_number = level;
    m->level_cursor->set_location(info.x + kPanel.x + menu_place().x, info.y + 32 + menu_place().y);
    panel_page::set_panel(m->level_name.get(), panel, info.title.get());
    m->level_name->force_animation();
    panel_page::set_panel(m->level_text.get(), panel, info.text.get());
    m->level_text->force_animation();
}

void start_level(HGMenuLevel* m, int32_t stage) {
    Multiplayer* const game = session::game();
    switch (stage) {
    case 0: {                                     // the briefing
        enable_bar(m, HGMenuLevel::kMenuBar, false);
        const LevelInfo& info = level_info(m->level_number);
        port::Temporary<files::Path> path;
        files::get_folder_name(files::kGame, path->data());
        files::append_to_path(path->data(), GuestText("level"), path->data());
        files::append_to_path(path->data(), info.file.get(), path->data());
        session::keep(game->level_name, info.file.get());
        session::keep(game->level_path, path->data());
        session::keep(game->unknown_text, empty_text());
        stop_sounds(m);
        sounds::set_volume(1, -30);
        start_briefing(m, info.briefing.get());
        m->start_season->level = 2;               // what the next click does
        break;
    }
    case 1:                                       // the film after it
        m->cell->commands->clear();
        m->start_season->level = 0;
        control::disable(m->start_season.get());
        the_engine()->hide_cursor();
        darken(m);
        start_film(m, level_info(m->level_number).film.get(), level_info(m->level_number).subtitles.get());
        break;
    case 2: m->film_sprite->film()->stop(); break; // skips the briefing
    case 3:                                       // the mission
        stop_film(m->film_sprite.get());
        stop_film(m->subtitles.get());
        call(the_engine(), XIIIEngine::kSetFramesPerPulse, 24u);
        m->film_cell->prevent_animation();
        session::choose_team_pictures(m->level_number);
        start_level(m, 8);
        break;
    case 4: {                                     // the host starts the match
        const char* const text = file_list::chosen_text(m->files.get());
        session::rename(GuestText(std::format(" ~{}~{}~0", text ? text : "(null)", int32_t(m->kind_of_game))));
        stop_sounds(m);
        darken(m);
        HGMenuLevel* const menu = the_menu();
        const auto new_match = [menu] { return menu->page == HGMenuLevel::kCreateReady || menu->page == HGMenuLevel::kHosting; };
        session::keep(game->level_name, new_match() ? file_list::chosen_file(menu->files.get()) : save_list::chosen_file(menu->saves.get()));
        session::keep(game->level_path, new_match() ? file_list::chosen_title(menu->files.get()) : save_list::chosen_path(menu->saves.get()));
        session::keep(game->unknown_text, empty_text());
        session::run_match();
        break;
    }
    case 5: case 7: start_level(m, 8); break;
    case 6:
        stop_sounds(m);
        darken(m);
        break;
    case 8:
        stop_sounds(m);
        go_to_page(m, HGMenuLevel::kPlaying);
        darken(m);
        session::begin();
        objectives::reset(m);
        break;
    }
}

void start_briefing(HGMenuLevel* m, const char* file) {
    m->film_cell->force_animation();
    FilmSprite* const s = m->film_sprite.get();
    s->purpose = FilmSprite::kBriefing;
    {
        const port::Temporary<Color> black;
        sprite::play_movie(s, file, &*black, false, false);
    }
    s->film()->set_position(0);
    s->set_location(274, 63);
    HGMenuLevel* const menu = the_menu();
    panel_page::set_panel(menu->level_name.get(), picture_of(menu->season_panel.get()), kBriefingTitle);
    menu->level_name->force_animation();
    menu->level_text->prevent_animation();
    m->film.value = guest::to_guest(file);
    call(m->cell->commands.get(), XIIICommandList::kSetOnce, true);
    for (int32_t i = 0; i < kPicturesOfBriefing; ++i) {
        const BriefingPicture& picture = briefing_pictures(m->level_number)[i];
        if (!picture.name) continue;
        auto* const command = static_cast<SubtitleCommand*>(create<XIIICommandNode, construct_subtitle, SubtitleCommand>());
        command->picture.value = picture.name.value;
        command->film.value = guest::to_guest(file);
        m->cell->commands->add_user(picture.frame + m->cell->frame_counter, command);
    }
}
void show_subtitle(SubtitleCommand* n) {
    HGMenuLevel* const m = the_menu();
    if (std::strcmp(m->film.get(), n->film.get()) != 0) return; // of a briefing before
    XIIIGraphicNode* const panel = picture_of(m->season_panel.get());
    const char* const picture = n->picture.get();
    panel_page::set_panel(m->level_name.get(), panel, kBriefingTitle);
    m->level_name->force_animation();
    if (!picture) {
        m->level_text->prevent_animation();
        return;
    }
    panel_page::set_panel(m->level_text.get(), panel, picture);
    m->level_text->force_animation();
}
void start_film(HGMenuLevel* m, const char* film, const char* subtitles) { play_films(m, FilmSprite::kMission, film, subtitles); }
void play_end(HGMenuLevel* m) { play_films(m, FilmSprite::kEnd, GuestText("outtro"), GuestText("outtrotit")); }
void play_credits(HGMenuLevel* m) {
    stop_film(m->film_sprite.get());
    stop_film(m->subtitles.get());
    play_films(m, FilmSprite::kCredits, GuestText("Credits"), GuestText("subtitcredits"));
}
void end_credits(HGMenuLevel* m) {
    stop_film(m->film_sprite.get());
    stop_film(m->subtitles.get());
    m->curtain->prevent_animation();
    m->sounds->force_animation();
    m->in_mission = false;
    set_background(m, m->wall_graphic, false);
    go_to_page(m, HGMenuLevel::kMain);
}
void show_credits(HGMenuLevel* m) {
    m->curtain->force_animation();
    auto* const p = static_cast<CreditsPage*>(create<XIIIPage, panel_page::construct_clickable<tables::kCreditsPage>, CreditsPage>());
    m->credits.value = guest::to_guest(p);
    m->cell->append(p);
    p->create_from_picture(menu_place().x, menu_place().y, GuestText("mnCredits"), nullptr, true);
    p->force_animation();
}
void stop_credits(HGMenuLevel* m) {
    prevent(m->curtain.get(), m->credits.get());
    the_engine()->retire(m->credits.get());
}

void leave_mission(HGMenuLevel* m) {
    m->in_mission = false;
    session::end_mission();
}
void leave_match(HGMenuLevel* m, bool certain) {
    const Multiplayer* const game = session::game();
    if (!game->hosting && !game->guest) {
        session::open_page(1, 2, 49, HGMenuLevel::kObjectives);
        return;
    }
    if (!certain) {
        session::ask_in_mission();
        return;
    }
    if (game->hosting) {
        session::close();
        m->in_mission = false;
    } else session::leave();
    session::open_page(0, 1, 49, HGMenuLevel::kRiot);
    m->match_left = true;
}
void resume(HGMenuLevel* m) { session::game()->hosting ? session::pause_for_all(false) : go_on(m); }
void restart(HGMenuLevel* m) {
    go_to_page(m, HGMenuLevel::kPlaying);
    session::clear_team_pictures(session::team_pictures());
    session::play_alone();
    stop_sounds(m);
    session::keep(session::game()->unknown_text, empty_text());
    session::mark_restart();
    session::load_mission();
    call(the_engine(), XIIIEngine::kSelectLevel, session::level().get());
    objectives::reset(m);
}
void quit(HGMenuLevel*) { session::quit(); }

// ---- saved games
void take_save_name(HGMenuLevel* m, const char* name) {
    const auto take = [name](SaveList* list, PlateButton* button) {
        if (SavePage* const line = save_list::chosen_page(list)) {
            call(line, XIIIPage::kClearPaper);
            print_centered(line, name);
            save_page::choose(line, 1);
        }
        set_enabled(button, name && *name);
        button->force_animation();
    };
    if (m->page == HGMenuLevel::kSave) take(m->saves.get(), m->save_button.get());
    if (m->page == HGMenuLevel::kLoad) take(m->loads.get(), m->load_button.get());
}
void accept_save_name(HGMenuLevel* m) {
    save_list::rename_chosen(m->saves.get(), m->save_name->text);
    save_game(m);
}
void leave_save_name(HGMenuLevel* m) {
    if (m->save_name->text[0]) {
        save_list::release_all(m->saves.get());
        the_engine()->timer();
        call(m->save_name.get(), XIIIPage::kClearPaper);
        control::focus(m->save_name.get());
        return;
    }
    resume(m);
}
void show_chosen_save(HGMenuLevel* m, bool on) {
    const bool load = m->page == HGMenuLevel::kLoad;
    CenteredEdit* const name = load ? m->load_name.get() : m->save_name.get();
    PlateButton* const button = load ? m->load_button.get() : m->save_button.get();
    PlateButton* const remove = load ? m->remove_load.get() : m->remove_save.get();
    call(name, XIIIPage::kClearPaper);
    if (!on) {
        prevent(button, remove);
        if (load) call(name, XIIIPage::kClearPaper);
        else print_centered(name, "<noname>");
        return;
    }
    call(name, EditBox::kSetText, save_list::chosen_save(load ? m->loads.get() : m->saves.get())->name.get());
    control::focus(name);
    control::enable(remove);
    force(remove, button);
}
void save_game(HGMenuLevel* m) {
    port::Temporary<files::Path> file;
    if (save_list::chosen_index(m->saves.get()) < 0) { // a new one: the first free number
        const GuestText folder("save");
        port::Temporary<files::Path> path;
        int32_t number = 0;
        do {
            std::snprintf(file->data(), file->size(), "Save%03d%03d", profile_list::index(m->profiles.get()), number++);
            files::get_folder_name(files::kGame, path->data());
            files::append_to_path(path->data(), folder, path->data());
            files::append_to_path(path->data(), file->data(), path->data());
        } while (files::validate_file_name(1, true, path->data(), path->data()));
    } else {
        std::strcpy(file->data(), save_list::chosen_save(m->saves.get())->file.get());
        if (char* const extension = std::strchr(file->data(), '.')) *extension = 0;
    }
    go_to_page(the_menu(), HGMenuLevel::kPlaying);
    session::save(m->level_number, m->save_name->text, file->data());
    stop_sounds(m);
    call(the_engine(), XIIIEngine::kSelectLevel, session::level().get());
}
void load_game(HGMenuLevel* m) {
    const SaveNode* const save = save_list::chosen_save(m->loads.get());
    if (!save) return;
    port::Temporary<files::Path> path;
    files::get_folder_name(files::kGame, path->data());
    files::append_to_path(path->data(), GuestText("level"), path->data());
    files::append_to_path(path->data(), save->level.get(), path->data());
    Multiplayer* const game = session::game();
    session::keep(game->level_name, save->level.get());
    session::keep(game->level_path, path->data());
    session::keep(game->unknown_text, save->path.get());
    session::choose_team_pictures(save->number);
    choose_level(m, save->number);
    m->loads->prevent_animation();
    m->curtain->force_animation();
    the_engine()->timer();
    the_engine()->timer();
    if (m->in_mission) session::load(save->path.get());
    else {
        go_to_page(the_menu(), HGMenuLevel::kPlaying);
        session::play_alone();
        start_level(m, 8);
    }
    stop_sounds(m);
    objectives::reset(m);
}
void remove_save(HGMenuLevel* m) {
    SaveList* const list = m->page == HGMenuLevel::kLoad ? m->loads.get() : m->saves.get();
    files::remove_file(save_list::chosen_path(list));
    show_chosen_save(m, false);
    list->prevent_animation();
    list->force_animation();
}
} // namespace hgn::screens::level
