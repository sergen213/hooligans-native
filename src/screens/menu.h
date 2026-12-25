#pragma once
// HGMenuLevel, the level with the pages of the menu, and what the parts on its pages call in it.
#include "base/cell.h"
#include "base/level.h"
#include "base/list.h"
#include "ui/calls.h"
#include "ui/edit_box.h"
#include <array>
#include <cassert>
#include <cstring>

namespace hgn::screens {
using namespace hgn::ui;
namespace platform = hgn::ui::platform;
struct ChangeButton; struct ClickPage; struct CreditsPage; struct FilmSprite; struct HGMenuSound; struct OptionBox; struct PanelPage; struct PlateButton; struct ProfileData;
struct ProfileList; struct SaveList; struct ScrollBar; struct SeasonButton; struct ServerList; struct NamePage; struct SettingBox; struct SettingPage; struct Slider; struct SplashPage; struct StatisticsButton; struct Story;
struct MenuEdit; struct CenteredEdit; struct PlayerEdit;
using Address = std::array<uint8_t, 4>;           // of a computer

#pragma pack(push, 1)
struct HGMenuBackground : XIIISprite {
    static constexpr std::string_view kType = ".?AVHGMenuBackground@@";
    Ptr<XIIIGraphicNode> picture;                 // in the colours of the player
    Ptr<XIIIObject> unknown_c0;
};
static_assert(sizeof(HGMenuBackground) == 0xc4);
struct HGMenuLevel : XIIILevel {
    static constexpr std::string_view kType = ".?AVHGMenuLevel@@";
    enum Page : int32_t {
        kNoPage, kPublisher, kDeveloper, kIntroduction, kAfterIntroduction, kMain, kPlaying, kMissionMenu, kObjectives, kLoad, kSave, kPlayers, kSeason, kWon, kLost, kRiot, kCreate, kCreateReady, kHosting,
        kBrowse, kBrowseReady, kJoined, kDisconnected, kAddAddress, kDisconnectedInGame, kOptions
    };
    static constexpr int32_t kLevels = 11, kNames = 4, kKinds = 4, kSettings = 4, kObjectiveCount = 10, kStatistics = 14, kPictures = 8, kSliders = 5, kBoxes = 9;
    enum Bar : int32_t { kNoBar, kMenuBar, kMissionBar }; // the buttons on the left

    Ptr<XIIICell> cell;
    Ptr<HGMenuBackground> background;
    Ptr<XIIIGraphicNode> wall;                    // picture behind everything
    Ptr<XIIIObject> unknown_a0;
    Ptr<XIIIGraphicNode> tint;                    // in the colours of the player
    uint8_t unknown_a8[4];
    bool in_mission;                              // the menu lies over a mission
    uint8_t unknown_ad[36];
    bool can_resume;
    uint8_t unknown_d2[12];
    Ptr<SplashPage> publisher, developer;
    Ptr<XIIIPage> curtain;                        // black, over the whole screen
    Ptr<List> hosts;                              // data: match::FoundHost
    int32_t page;
    Ptr<XIIIFontNode> font, small_font;
    Color color1, color2;                         // of the player: lines and paper
    int32_t marked_player;
    int32_t color1_number, color2_number;
    int32_t level_number, last_level;             // chosen, and the last one that is open
    bool searching;                               // for games in the network
    Ptr<const char> film;                         // about the mission
    Ptr<PlateButton> mission_bar[6], menu_bar[6];
    uint8_t unknown_149[4];
    Ptr<XIIISprite> main_panel;
    Ptr<XIIICell> files;                          // levels of matches
    addr wall_graphic;                            // that the background is painted from
    Text player_name;
    Ptr<XIIIPage> home;                           // the title: back to the main page
    Ptr<Story> story;
    uint32_t crowd_colors[8];                     // pixels
    char logo_folder[260];
    int32_t shirt, team_icon;                     // team_icon -1: the file is missing
    int32_t named_team;                           // the one that gave the team its name
    Ptr<XIIISprite> players_panel;
    Ptr<PlateButton> create_player, remove_player;
    Ptr<ProfileList> profiles;
    Ptr<ScrollBar> profiles_bar;
    Ptr<PlayerEdit> name_edit, team_edit;
    Ptr<PlateButton> confirm_player;
    Ptr<ChangeButton> color_buttons[4], icon_buttons[4]; // back and forward for each of both
    Ptr<XIIIPage> shirt_picture, team_picture;
    Ptr<XIIISprite> season_panel;
    Ptr<SeasonButton> start_season;
    Ptr<ClickPage> level_marks[kLevels], level_labels[kLevels];
    Ptr<XIIIPage> level_cursor;
    Ptr<PanelPage> level_name, level_text;
    Ptr<XIIIFontNode> number_font;
    Ptr<XIIISprite> riot_panel;
    Ptr<PlateButton> join_button, host_button, skirmish_button, cancel_button;
    Ptr<NamePage> names[kNames];                  // of the players of a match
    Ptr<PlateButton> previous_kind, next_kind;
    Ptr<PanelPage> kind_icons[kKinds], kind_name;
    int32_t kind_of_game;
    Ptr<SettingPage> setting_names[kSettings];
    Ptr<MenuEdit> setting_edits[kSettings];
    Ptr<ChangeButton> setting_ups[kSettings], setting_downs[kSettings];
    Ptr<SettingBox> setting_boxes[kSettings];
    Ptr<PlateButton> scan_button, add_button, remove_button, connect_button;
    Ptr<PanelPage> connected;
    Ptr<ServerList> servers;
    Ptr<PanelPage> disconnected, kicked;
    Ptr<PlateButton> disconnected_ok;
    Ptr<ScrollBar> servers_bar;
    Ptr<PanelPage> server_titles[5];              // name, level, kind, ping, players
    bool typed_search, sent_away;                 // the address was typed; the host has ended the match for this player
    Ptr<PanelPage> servers_title;
    Ptr<PlateButton> bot_button, kick_button, start_button;
    Ptr<PanelPage> waiting;
    Ptr<PlateButton> go_button;
    Ptr<PanelPage> address_title, address_box;
    Ptr<CenteredEdit> address;
    Ptr<PlateButton> address_ok;
    Ptr<PanelPage> levels_title;
    Ptr<SaveList> saves;                          // on the page to save
    Ptr<ScrollBar> saves_bar;
    Ptr<SaveList> loads;                          // on the page to load
    Ptr<ScrollBar> loads_bar;
    Ptr<XIIISprite> save_panel;
    Ptr<PlateButton> remove_save;
    Ptr<CenteredEdit> save_name;
    Ptr<PlateButton> save_button;
    Ptr<XIIISprite> load_panel;
    Ptr<PlateButton> remove_load;
    Ptr<CenteredEdit> load_name;
    Ptr<PlateButton> load_button;
    Ptr<XIIIPage> statistics_paper, won_picture, lost_picture, police_picture;
    Ptr<XIIISprite> team_pictures[kPictures];
    Ptr<XIIIButton> continue_button;
    Ptr<XIIIPage> no_restart;                     // covers the button in matches
    Ptr<XIIIButton> restart_button;
    Ptr<StatisticsButton> previous_player, next_player;
    Ptr<XIIIPage> statistics[kStatistics];
    Ptr<XIIIPage> statistics_name;
    uint8_t unknown_503[8];
    int32_t shown_player;                         // place in the statistics
    Ptr<XIIIMediaNode> tune, tune_loop;
    uint8_t unknown_517;
    int32_t frames_to_tune;                       // the music starts two frames after the page; 0: not at all
    Ptr<XIIIFontNode> statistics_font;
    int32_t player_count;
    Ptr<char> player_names[kNames];               // of a match, for its statistics
    Ptr<PanelPage> objectives_title;
    int32_t objective_states[kObjectiveCount];    // -1: not shown, 1: done
    Ptr<PanelPage> objectives[kObjectiveCount], objective_checks[kObjectiveCount];
    Ptr<XIIISprite> options_panel;
    Ptr<Slider> sliders[kSliders];
    Ptr<OptionBox> option_boxes[kBoxes];
    Ptr<HGMenuSound> sounds;
    Ptr<FilmSprite> film_sprite, subtitles;
    Ptr<XIIICell> film_cell;
    Ptr<CreditsPage> credits;
    bool match_left;                              // the session has to be ended when the menu comes back
    int32_t end_of_match;                         // 1: left, 2: the host is gone
};
static_assert(offsetof(HGMenuLevel, publisher) == 0xde && offsetof(HGMenuLevel, page) == 0xee && offsetof(HGMenuLevel, color1) == 0xfa && offsetof(HGMenuLevel, searching) == 0x114);
static_assert(offsetof(HGMenuLevel, main_panel) == 0x14d && offsetof(HGMenuLevel, home) == 0x165 && offsetof(HGMenuLevel, logo_folder) == 0x18d && offsetof(HGMenuLevel, shirt) == 0x291);
static_assert(offsetof(HGMenuLevel, profiles) == 0x2a9 && offsetof(HGMenuLevel, icon_buttons) == 0x2cd && offsetof(HGMenuLevel, level_marks) == 0x2ed && offsetof(HGMenuLevel, level_cursor) == 0x345);
static_assert(offsetof(HGMenuLevel, names) == 0x369 && offsetof(HGMenuLevel, kind_of_game) == 0x395 && offsetof(HGMenuLevel, setting_boxes) == 0x3d9 && offsetof(HGMenuLevel, servers) == 0x3fd);
static_assert(offsetof(HGMenuLevel, sent_away) == 0x426 && offsetof(HGMenuLevel, address) == 0x447 && offsetof(HGMenuLevel, save_panel) == 0x463 && offsetof(HGMenuLevel, load_button) == 0x47f);
static_assert(offsetof(HGMenuLevel, team_pictures) == 0x493 && offsetof(HGMenuLevel, statistics) == 0x4c7 && offsetof(HGMenuLevel, tune) == 0x50f && offsetof(HGMenuLevel, player_names) == 0x524);
static_assert(offsetof(HGMenuLevel, objective_states) == 0x538 && offsetof(HGMenuLevel, sliders) == 0x5b4 && offsetof(HGMenuLevel, sounds) == 0x5ec && sizeof(HGMenuLevel) == 0x605);
#pragma pack(pop)

inline HGMenuLevel* the_menu() { return guest::ref<Ptr<HGMenuLevel>>(kProgram.at(0x545fb4)).get(); }
inline Point menu_place() { return guest::ref<Point>(kProgram.at(0x545fb8)); } // of the pages on the screen
inline constexpr Point kPanel{253, 41};           // place of the large panel on a page

// What the parts of its pages ask the_menu() for; see level.h.
namespace menu {
void go_to_page(int32_t page);
void start_level(int32_t stage);
void next_game_type(int32_t by);
void choose_level(int32_t level);
void scroll_statistics(int32_t by);
void quit();
void resume();
void restart();
void leave_mission();
void show_credits();
void stop_credits();
void take_player_names();
void use_player();
void remove_player();
void scan();
void remove_address();
void add_computer_player();
void kick();
void join_address();
void remove_save();
void save_game();
void load_game();
void player_clicked();
void accept_save_name();
void leave_save_name();
void change_setting(int32_t setting, int32_t by);
void enter_setting(int32_t setting, int32_t value);
void next_color(int32_t what, int32_t by);
void next_icon(int32_t what, int32_t by);
void set_option(int32_t option, bool on);
void leave_statistics(bool again);
void take_save_name(const char* name);
void show_names(const ProfileData* player);
void set_slider(int32_t slider, int32_t percent);
void set_colors(int32_t color1, int32_t color2);
void set_icons(int32_t shirt, int32_t team);
void set_addresses(int32_t count, const Address* addresses);
void show_chosen_save(bool on);
void play_credits();
void end_credits();
bool can_host();
bool can_join();
int32_t copy_addresses(Ptr<Address>* to);
} // namespace menu

void play(int32_t sound);                         // number of a sound of the menu; 0: none
XIIIPage* new_page();
Sequence* new_sequence(XIIIGraphicNode* picture); // with one picture for a button; without picture empty

// Each colour in the first and third place becomes the one behind it.
void recolor(XIIIGraphicNode*, const Color& from1, const Color& to1, const Color& from2, const Color& to2);
void highlight(XIIIPage*, const XIIIGraphicNode* size, bool on); // black letters in the first colour of the player, or back
char* copy_text(const char* text);                // on the heap of the game
int32_t whole(double value);                      // cuts the fraction off, and more than 32 bits
template <class T> T* add(XIIIList* to, T* part) { // of a page
    to->append(part);
    return part;
}
XIIIPage* add_page(XIIIList* to);
void leave_out_transparent(XIIIPage*);            // the pixels of its paper in the transparent colour
void print(XIIIPage*, const char* text);          // the original takes the text for a format; ours prints what it says
void print_centered(XIIIPage*, const char* text);

// A text that stays in an object by its address. While original code is left, it is the one of the original.
struct StoredText {
    addr at;
    const char* text;
    operator const char*() const {
        assert(std::strcmp(guest::ptr<const char>(kProgram.at(at)), text) == 0);
        return guest::ptr<const char>(kProgram.at(at));
    }
};
inline constexpr StoredText kClickSound{0x52e65c, "mnbtclick2"};
inline constexpr Color kBlack{0, 0, 0}, kWhite{255, 255, 255}, kTransparent{255, 0, 255};

namespace background {
HGMenuBackground* construct(HGMenuBackground*);
void destruct(HGMenuBackground*);
void on_populate(HGMenuBackground*);
// A new picture: the one of the mission or of the menu, tinted with the other one, with the place of the panel cut out.
void paint(HGMenuBackground*, addr behind, XIIIGraphicNode* tint);
void clear(HGMenuBackground*);
bool on_key_down(HGMenuBackground*, Input*);
uint32_t number();                                // of the last picture that was painted, from 1
} // namespace background

// Cuts the shape of the mask out of the picture.
void cut_out(XIIIGraphicNode* picture, addr mask);
} // namespace hgn::screens
