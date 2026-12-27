#pragma once
// HGMenuLevel: making its pages, changing between them, and everything that their parts ask for. menu.h has the same calls for the parts.
#include "screens/lists.h"
#include "screens/pages.h"
#include "screens/plate_button.h"
#include "screens/scroll.h"
#include "screens/session.h"
#include "screens/sounds.h"
#include "screens/splash.h"
#include <string>

namespace hgn::screens {
#pragma pack(push, 1)
struct GameSetting {                              // one of the four of a kind of game
    Ptr<const char> label;                        // null: the kind has no such setting
    int32_t value, usual_value, smallest, largest; // largest 0: no limit
    bool has_box, chosen, usually_chosen;         // has_box: can be switched off
};
struct GameKind {
    int32_t number;                               // for the simulation
    Ptr<const char> title, icon, small_icon;
    GameSetting settings[HGMenuLevel::kSettings];
};
struct LevelInfo {                                // of a mission
    int32_t x, y;                                 // on the map
    int32_t number;
    Ptr<const char> file, briefing, film, subtitles, title, text;
};
struct SubtitleCommand : XIIICommandNode { Ptr<const char> picture, film; }; // HGSubtitlingNode
#pragma pack(pop)
static_assert(sizeof(GameSetting) == 0x17 && sizeof(GameKind) == 0x6c && sizeof(LevelInfo) == 36 && sizeof(SubtitleCommand) == 0x61);
inline GameKind& game_kind(int32_t kind) { return guest::ptr<GameKind>(kProgram.at(0x52eda8))[kind]; }
inline const LevelInfo& level_info(int32_t level) { return guest::ptr<const LevelInfo>(kProgram.at(0x4d55c8))[level]; }
inline const char* empty_text() { return guest::ptr<const char>(kProgram.at(0x5451a8)); }
inline XIIIGraphicNode* picture_of(XIIISprite* s) { return static_cast<Sequence*>(s->first.get())->first_frame()->graphic(); }
template <class... T> void force(T*... parts) { (parts->force_animation(), ...); }
template <class... T> void prevent(T*... parts) { (parts->prevent_animation(), ...); }
template <class T, size_t N> void force_all(Ptr<T> (&parts)[N]) { for (Ptr<T>& p : parts) p->force_animation(); }
template <class T, size_t N> void prevent_all(Ptr<T> (&parts)[N]) { for (Ptr<T>& p : parts) p->prevent_animation(); }
inline void set_enabled(XIIIControl* c, bool on) { on ? control::enable(c) : control::disable(c); }
PanelPage* construct_panel_page(PanelPage*);

namespace level {
using session::Multiplayer;
// ---- making it: setup.cpp
void fill_colors1();
void fill_colors2();
HGMenuLevel* construct(HGMenuLevel*);
void destruct(HGMenuLevel*);
void on_populate(HGMenuLevel*);
void on_free(HGMenuLevel*);
void create_bars(HGMenuLevel*);
void create_players_page(HGMenuLevel*);
void create_season_page(HGMenuLevel*);
void create_riot_page(HGMenuLevel*);
void create_kinds(HGMenuLevel*, XIIIGraphicNode* panel);
void create_settings(HGMenuLevel*, XIIIGraphicNode* panel);
void create_browser(HGMenuLevel*, XIIIGraphicNode* panel);
void create_lobby(HGMenuLevel*, XIIIGraphicNode* panel);
void create_options_page(HGMenuLevel*);
void create_save_page(HGMenuLevel*);
void create_load_page(HGMenuLevel*);
XIIIPage* construct_icon_page(XIIIPage*);

// ---- pages: level.cpp
void do_timer(HGMenuLevel*);
void on_select_frame(HGMenuLevel*);
void on_pause(HGMenuLevel*);
void on_resume(HGMenuLevel*);
void go_to_page(HGMenuLevel*, int32_t page);
void hide_all(HGMenuLevel*);
void show_bar(HGMenuLevel*, int32_t bar);
void enable_bar(HGMenuLevel*, int32_t bar, bool on);
void set_background(HGMenuLevel*, addr behind, bool in_mission);
void cut_panel(HGMenuLevel*, XIIISprite* panel, const char* mask); // makes its picture from the background
void show_players(HGMenuLevel*);
void show_season(HGMenuLevel*);
void show_options(HGMenuLevel*);
void list_levels(HGMenuLevel*, const char* folder, const char* file); // files with numbers behind the name

// ---- players and options: players.cpp
void show_names(HGMenuLevel*, const ProfileData*); // null: none
void take_player_names(HGMenuLevel*);
void remove_player(HGMenuLevel*);
void use_player(HGMenuLevel*);
void next_icon(HGMenuLevel*, int32_t what, int32_t by);
void set_icons(HGMenuLevel*, int32_t shirt, int32_t team);
void set_colors(HGMenuLevel*, int32_t color1, int32_t color2); // numbers
void next_color(HGMenuLevel*, int32_t what, int32_t by);
void paint_colors(HGMenuLevel*, Color color1, Color color2);
void choose_crowd_colors(HGMenuLevel*);
void set_slider(HGMenuLevel*, int32_t slider, int32_t percent);
void set_option(HGMenuLevel*, int32_t option, bool on);
bool shadows(HGMenuLevel*);
bool gore(HGMenuLevel*);
double effects_volume(HGMenuLevel*);
int32_t scroll_speed(HGMenuLevel*);
int32_t game_speed(HGMenuLevel*);
int32_t frames_between_orders(HGMenuLevel*);      // for the connection of the player

// ---- missions, films and saved games: missions.cpp
void choose_level(HGMenuLevel*, int32_t level);
void start_level(HGMenuLevel*, int32_t stage);
void start_briefing(HGMenuLevel*, const char* film);
void show_subtitle(SubtitleCommand*);
void start_film(HGMenuLevel*, const char* film, const char* subtitles);
void play_end(HGMenuLevel*);
void play_credits(HGMenuLevel*);
void end_credits(HGMenuLevel*);
void show_credits(HGMenuLevel*);
void stop_credits(HGMenuLevel*);
void leave_mission(HGMenuLevel*);
void leave_match(HGMenuLevel*, bool certain);
void resume(HGMenuLevel*);
void restart(HGMenuLevel*);
void quit(HGMenuLevel*);
void take_save_name(HGMenuLevel*, const char*);
void accept_save_name(HGMenuLevel*);
void leave_save_name(HGMenuLevel*);
void show_chosen_save(HGMenuLevel*, bool);
void save_game(HGMenuLevel*);
void load_game(HGMenuLevel*);
void remove_save(HGMenuLevel*);
void renumber_saves(HGMenuLevel*, int32_t player);

// ---- matches: matches.cpp
void show_kind(HGMenuLevel*, bool can_change);
void next_kind(HGMenuLevel*, int32_t by);
void show_settings(HGMenuLevel*, bool can_change);
void hide_settings(HGMenuLevel*);
void change_setting(HGMenuLevel*, int32_t setting, int32_t by); // by 0: on or off
void enter_setting(HGMenuLevel*, int32_t setting, int32_t value); // less than 0: the old one stays
GameSetting* settings(HGMenuLevel*);              // of the present kind, as they go to the other players
int32_t settings_size(HGMenuLevel*);
void take_settings(HGMenuLevel*, const GameSetting*);
void set_up_match(HGMenuLevel*);
int32_t compare_numbers(const int32_t*, const int32_t*);
void clear_numbers(Array*);
void clear_guests(HGMenuLevel*);
void player_clicked(HGMenuLevel*);
void show_player(HGMenuLevel*, int32_t number, const char* name);
const char* player_name(HGMenuLevel*, int32_t number);
void announce_match(HGMenuLevel*);
void add_computer_player(HGMenuLevel*);
void kick(HGMenuLevel*);
void join_address(HGMenuLevel*);
void scan(HGMenuLevel*);
void show_hosts(HGMenuLevel*, bool finished);
void remove_address(HGMenuLevel*);
void clear_hosts(HGMenuLevel*);                   // those that were found in the network
void add_host(HGMenuLevel*, const match::FoundHost*);
int32_t copy_addresses(HGMenuLevel*, Ptr<Address>*); // typed ones, into a new block; returns the number
void set_addresses(HGMenuLevel*, int32_t count, const Address*);
match::FoundHost* can_join(HGMenuLevel*);
char* can_host(HGMenuLevel*);                     // the file that is chosen
std::string match_line(char level, const char* title, int32_t kind, int32_t players); // as in match::FoundHost, where a long title has no room
std::string match_line(const HGMenuLevel*, char level, int32_t players); // of the chosen level
char chosen_level_digit(const HGMenuLevel*);
void write_name(NamePage*, const char* name);     // null: none
} // namespace level
} // namespace hgn::screens
