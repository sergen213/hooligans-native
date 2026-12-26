#include "screens/statistics.h"
#include "screens/level.h"
#include "screens/tables.h"
#include "ui/buttons.h"
#include "ui/sprite.h"
#include <format>

namespace hgn::screens {
namespace statistics {
using session::Multiplayer;
namespace {
constexpr int32_t kPolice = 3, kLineHeight = 23, kPoliceLines = 4;
constexpr StoredText kPoliceName{0x5304ec, "mnStatsPolice"}, kOpponentName{0x5304dc, "mnStatsOpponent"};
template <class T> const T* table(addr at) { return guest::ptr<const T>(kProgram.at(at)); }
Point at(int32_t x, int32_t y) { return {menu_place().x + x, menu_place().y + y}; }

template <class T> T* add_to(HGMenuLevel* m, Ptr<T>& member, T* part) {
    member.value = guest::to_guest(part);
    m->cell->append(part);
    return part;
}
XIIIPage* add_page(HGMenuLevel* m, Ptr<XIIIPage>& member) { return add_to(m, member, new_page()); }
void add_picture(HGMenuLevel* m, Ptr<XIIIPage>& member, const char* file) {
    add_page(m, member)->create_from_picture(menu_place().x, menu_place().y, GuestText(file), nullptr, true);
    member->prevent_animation();
}
void create_page(XIIIPage* p, Point at, int32_t width, int32_t height, const Color& paper, XIIIFontNode* font) {
    port::Temporary<Color> color;
    *color = paper;
    p->create(at.x, at.y, width, height, &*color, font, true);
}
template <addr Table> XIIIButton* construct_button(XIIIButton* b) {
    button::construct(b);
    use_table(b, Table);
    return b;
}
void add_button(HGMenuLevel* m, Ptr<XIIIButton>& member, XIIIButton* b, int32_t y, StoredText hilited) {
    const Point place = at(505, y);
    button::set_up_empty(add_to(m, member, b), place.x, place.y, 112, 17, true, hilited, nullptr, nullptr, nullptr, nullptr);
}
void add_scroll_button(HGMenuLevel* m, Ptr<StatisticsButton>& member, int32_t direction, int32_t x, StoredText picture, StoredText up, StoredText down) {
    auto* const b = static_cast<StatisticsButton*>(ui::create<XIIIButton, construct_button<tables::kStatisticsButton>, StatisticsButton>());
    b->direction = direction;
    std::memset(b->unknown, 0, sizeof b->unknown);
    b->up_name.value = guest::to_guest(static_cast<const char*>(up));
    b->down_name.value = guest::to_guest(static_cast<const char*>(down));
    add_to(m, member, b);
    const Point place = at(x, 414);
    button::set_up(b, place.x, place.y, true, picture, nullptr, nullptr, nullptr, nullptr, nullptr);
    call(b, XIIISprite::kSetTransparencyCheck, true);
    b->force_animation();
}
XIIISprite* construct_team_picture(XIIISprite* s) {
    sprite::construct(s);
    use_table(s, tables::kTeamPicture);
    return s;
}
bool has_won(int32_t player) { return session::player_value(player, session::kHasWon) != 0; }
void open_next_level(HGMenuLevel* m) {
    const int32_t next = m->level_number + 1;
    if (m->last_level >= next) return;
    m->last_level = next;
    profile_list::current(m->profiles.get())->last_level = m->last_level;
}
template <class T> void remove(Ptr<T>& part) {
    the_engine()->retire(part.get());
    part.value = 0;
}
} // namespace

void create(HGMenuLevel* m) {
    XIIIEngine* const engine = the_engine();
    Multiplayer* const game = session::game();
    int32_t count = 3;                            // the player, his opponent, the police
    if (!game->alone) {
        count = 1;
        for (const Ptr<char>& name : m->player_names) count += name && m->player_names[0];
    }
    m->player_count = count;
    call(engine, XIIIEngine::kSetPulseDuration, 1000u);
    call(engine, XIIIEngine::kSetFramesPerPulse, 24u);
    create_page(add_page(m, m->statistics_paper), {0, 0}, engine->screen_width, engine->screen_height, kBlack, nullptr);
    m->statistics_paper->force_animation();
    add_picture(m, m->won_picture, "mnstatsvicbase");
    add_picture(m, m->lost_picture, "mnstatsdefbase");
    add_picture(m, m->police_picture, "mnstatspolbase");
    const auto* const pictures = guest::ptr<const Ptr<XIIIGraphicNode>>(session::team_pictures() + 0x34);
    for (int32_t i = 0; i < HGMenuLevel::kPictures; ++i) {
        m->team_pictures[i].value = 0;
        if (!pictures[i]) continue;
        auto* const s = static_cast<Flag*>(ui::create<XIIISprite, construct_team_picture, Flag>());
        s->picture.value = pictures[i].value;
        add_to(m, m->team_pictures[i], static_cast<XIIISprite*>(s));
        s->populate();
        s->prevent_animation();
    }
    for (int32_t i = 0; i < HGMenuLevel::kStatistics; ++i) {
        create_page(add_page(m, m->statistics[i]), at(286, 68 + kLineHeight * i), 103, 13, kBlack, m->statistics_font.get());
        m->statistics[i]->force_animation();
    }
    create_page(add_page(m, m->no_restart), at(503, 412), 116, 21, kBlack, nullptr);
    add_button(m, m->restart_button, ui::create<XIIIButton, construct_button<tables::kRestartButton>>(), 414, {0x53049c, "mnstatsRestart"});
    if (game->alone) {
        m->no_restart->prevent_animation();
        m->restart_button->force_animation();
    } else {
        m->no_restart->force_animation();
        m->restart_button->prevent_animation();
        if (game->guest) {
            game->finished = true;
            game->leaving = true;
            session::leave();
        }
    }
    add_button(m, m->continue_button, ui::create<XIIIButton, construct_button<tables::kContinueButton>>(), 436, {0x53048c, "mnstatsContinue"});
    m->continue_button->force_animation();
    add_scroll_button(m, m->previous_player, -1, 329, {0x530468, "mnstprior"}, {0x530480, "mnstpriorH"}, {0x530474, "mnstpriorS"});
    add_scroll_button(m, m->next_player, 1, 371, {0x530444, "mnstnext"}, {0x53045c, "mnstnextH"}, {0x530450, "mnstnextS"});
    m->shown_player = game->own_number > kPolice ? game->own_number - 1 : int32_t(game->own_number);
    scroll(m, 0);
    const bool won = has_won(m->shown_player);
    m->tune_loop.value = guest::to_guest(m->XIIILevel::sounds->add_loaded(GuestText(won ? "mnvictoryloop" : "mndefeatloop")));
    m->tune.value = guest::to_guest(m->XIIILevel::sounds->add_loaded(GuestText(won ? "mnvictory" : "mndefeat")));
    m->frames_to_tune = 1;
}
void scroll(HGMenuLevel* m, int32_t by) {
    const int32_t count = m->player_count;
    do {
        m->shown_player += by;
        if (m->shown_player < 0) m->shown_player += count;
        if (m->shown_player >= count) m->shown_player -= count;
    } while (!session::game()->alone && m->shown_player == 0); // the police has no place in a match
    const int32_t* const order = table<int32_t>(0x4d58c0);
    show_picture(m, order[m->shown_player]);
    show_name(m, order[m->shown_player]);
    show_numbers(m, order[m->shown_player]);
}
void show_picture(HGMenuLevel* m, int32_t player) {
    for (Ptr<XIIISprite>& picture : m->team_pictures) if (picture) picture->prevent_animation();
    if (player == kPolice) {
        prevent(m->won_picture.get(), m->lost_picture.get());
        m->police_picture->force_animation();
        return;
    }
    const bool won = has_won(player);
    (won ? m->won_picture : m->lost_picture)->force_animation();
    prevent((won ? m->lost_picture : m->won_picture).get(), m->police_picture.get());
    XIIISprite* const picture = m->team_pictures[player].get();
    if (!picture) return;
    picture->set_location(menu_place().x + 25, menu_place().y + 24);
    picture->force_animation();
}
void show_name(HGMenuLevel* m, int32_t player) {
    if (m->statistics_name) {
        m->statistics_name->prevent_animation();
        destroy(m->statistics_name);
    }
    const Multiplayer* const game = session::game();
    const char *name = nullptr, *picture = nullptr;
    if (game->alone && player == game->own_number) name = m->player_name.data.get();
    else if (player == kPolice) picture = kPoliceName;
    else if (game->alone) picture = kOpponentName;
    else name = m->player_names[player < kPolice ? player - 1 : player - 2].get();
    if (!name && !picture) return;
    const Point place = at(286, 31);
    XIIIPage* const p = add_page(m, m->statistics_name);
    if (name) {
        create_page(p, place, 325, 14, kTransparent, m->statistics_font.get());
        leave_out_transparent(p);
        print_centered(p, name);
    } else p->create_from_picture(place.x, place.y, picture, nullptr, true);
    p->force_animation();
}
void show_numbers(HGMenuLevel* m, int32_t player) {
    for (Ptr<XIIIPage>& line : m->statistics) {
        call(line.get(), XIIIPage::kClearPaper);
        line->prevent_animation();
    }
    const bool police = player == kPolice;
    const int32_t* const what = table<int32_t>(police ? 0x4d5888 : 0x4d5850);
    for (int32_t i = 0; i < (police ? kPoliceLines : HGMenuLevel::kStatistics); ++i) {
        XIIIPage* const line = m->statistics[i].get();
        if (police) call(line, XIIIPage::kClearPaper);
        print(line, GuestText(std::format("{}", session::player_value(player, what[i]))));
        line->force_animation();
    }
}

void leave(HGMenuLevel* m, bool again) {
    if (session::game()->hosting) session::close();
    remove(m->statistics_paper);
    remove(m->won_picture);
    remove(m->lost_picture);
    the_engine()->retire(m->police_picture.get()); // the original forgets to clear this one
    for (Ptr<XIIISprite>& picture : m->team_pictures) {
        if (picture) the_engine()->retire(picture.get());
        picture.value = 0;
    }
    remove(m->statistics_name);
    remove(m->continue_button);
    remove(m->no_restart);
    remove(m->restart_button);
    remove(m->previous_player);
    remove(m->next_player);
    for (Ptr<XIIIPage>& line : m->statistics) remove(line);
    m->tune->stop();
    m->tune_loop->stop();
    remove(m->tune);
    remove(m->tune_loop);
    m->frames_to_tune = 0;                        // the original forgets this and crashes when the player leaves within two pictures

    constexpr int32_t kLastLevel = HGMenuLevel::kLevels - 1;
    const bool won = has_won(session::game()->own_number) && session::game()->alone;
    if (again) {
        if (won && m->level_number < kLastLevel) {
            open_next_level(m);
            level::choose_level(m, m->level_number);
            profile_list::save(m->profiles.get());
        }
        level::restart(m);
        return;
    }
    if (won) {
        if (m->level_number >= kLastLevel) {
            level::play_end(m);
            return;
        }
        open_next_level(m);
        level::choose_level(m, m->level_number + 1);
        profile_list::save(m->profiles.get());
    }
    m->sounds->force_animation();
    const bool alone = session::game()->alone;
    level::leave_mission(m);
    level::set_background(m, m->wall_graphic, false);
    level::go_to_page(m, alone ? HGMenuLevel::kSeason : HGMenuLevel::kRiot);
}
} // namespace statistics

namespace objectives {
namespace {
constexpr int32_t kDone = 1, kLineHeight = 30;
PanelPage* add_mask(HGMenuLevel* m, Ptr<PanelPage>& member, XIIIGraphicNode* panel, const char* mask, int32_t x, int32_t y, int32_t width, int32_t height) {
    PanelPage* const p = ui::create<PanelPage, construct_panel_page>();
    member.value = guest::to_guest(p);
    m->cell->append(p);
    panel_page::set_panel(p, panel, mask);
    p->create_black(menu_place().x + x, menu_place().y + y, width, height);
    p->force_animation();
    return p;
}
void remove(Ptr<PanelPage>& p) {
    if (!p) return;
    p->prevent_animation();
    destroy(p);
}
} // namespace
void show(HGMenuLevel* m) {
    hide(m);
    XIIIGraphicNode* const panel = picture_of(m->main_panel.get());
    add_mask(m, m->objectives_title, panel, StoredText{0x530514, "mnoobject"}, 264, 64, 333, 31);
    constexpr size_t kRoom = 16;
    char* const name = guest::ptr<char>(kProgram.at(tables::kObjectiveName)); // the parts keep its address
    int32_t y = 111;
    for (int32_t i = 0; i < HGMenuLevel::kObjectiveCount; ++i) {
        if (m->objective_states[i] < 0) {
            m->objectives[i].value = 0;
            continue;
        }
        std::format_to_n(name, kRoom - 1, "mno{:02}{:02}", m->level_number + 1, i).out[0] = 0;
        add_mask(m, m->objectives[i], panel, name, 264, y, 333, 30);
        if (m->objective_states[i] == kDone) add_mask(m, m->objective_checks[i], panel, StoredText{0x5304fc, "mnocheck"}, 267, y, 7, 7);
        y += kLineHeight;
    }
}
void hide(HGMenuLevel* m) {
    remove(m->objectives_title);
    for (int32_t i = 0; i < HGMenuLevel::kObjectiveCount; ++i) {
        remove(m->objectives[i]);
        remove(m->objective_checks[i]);
    }
}
void set(HGMenuLevel* m, int32_t index, int32_t state) { m->objective_states[index] = state; }
void reset(HGMenuLevel* m) { for (int32_t& state : m->objective_states) state = -1; }
} // namespace objectives
} // namespace hgn::screens
