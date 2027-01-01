#pragma once
// Small pages of the menu: lists of files, check boxes, texts that can be clicked, the edit boxes, the credits and the flags.
#include "screens/menu.h"

namespace hgn::screens {
#pragma pack(push, 1)
struct FileListPage : XIIIPage {                  // HGFileListPage: one line of a list of files or levels
    static constexpr std::string_view kType = ".?AVHGFileListPage@@";
    uint8_t chosen;
    bool hovered;
    char file[260], title[260];
    uint32_t index;
    char text[260];
    int32_t press_sound;
};
static_assert(sizeof(FileListPage) == 0x46c && offsetof(FileListPage, chosen) == 0x156 && offsetof(FileListPage, file) == 0x158);

struct OptionBox : XIIIPage {                     // HGOptionsCB
    Ptr<XIIICell> cell;
    int32_t option;
    bool on;
    Ptr<XIIIPage> mark;
};
static_assert(sizeof(OptionBox) == 0x163);

struct PanelPage : XIIIPage {                     // HGMenuPage: shows what is behind it, cut out with a mask
    Ptr<XIIIGraphicNode> panel;                   // null: the background of the menu
    Ptr<const char> mask_name;
    uint8_t unknown[8];
    int32_t press_sound;
};
static_assert(sizeof(PanelPage) == 0x16a);
struct SettingPage : PanelPage { int32_t setting; }; // HGMenuCBPage
static_assert(sizeof(SettingPage) == 0x16e);
struct NamePage : PanelPage {                     // HGMenuPlayerName
    Ptr<const char> name;                         // null: nobody
    bool clicked, marked;
};
static_assert(sizeof(NamePage) == 0x170);
struct ClickPage : XIIIPage { addr target; };     // HGMenuClickPage: the part of a scroll bar; HGMenuSeasonPage: the number of a level

struct CreditsPage : XIIIPage {
    using Row = std::array<Ptr<const char>, 17>;  // the lines about one person
    Ptr<XIIIFontNode> title_font, line_font;
    Ptr<XIIIPage> window;
    uint8_t unknown[4];
    int32_t person;                               // whose picture was clicked; -1: none
    Ptr<Row> row;
    int32_t line, unknown_172, skipped;           // skipped: height of the lines without text
    bool finished;
};
static_assert(offsetof(CreditsPage, finished) == 0x17a);

struct MenuEdit : EditBox {                       // HGMenuEdit
    Ptr<XIIIGraphicNode> panel;
    int32_t panel_argument;                       // all callers pass zero
    Ptr<XIIIGraphicNode> prepared_paper;
    Ptr<XIIIPage> light;                          // lies over the box while it can be written in
    int32_t setting;
    int32_t right, top_of_text;
    Color drawn_color;
    int32_t press_sound;
    int32_t widest;                               // text in pixels
    int32_t lift;                                 // of the light
};
static_assert(offsetof(MenuEdit, lift) == 0x91b1);
struct CenteredEdit : MenuEdit { int32_t middle, line; }; // HGMenuIPEdit and those on top of it
struct PlayerEdit : CenteredEdit { int32_t player; };     // HGMenuIDEdit
static_assert(offsetof(PlayerEdit, player) == 0x91bd);

struct Flag : XIIISprite { Ptr<XIIIGraphicNode> picture; };
#pragma pack(pop)

namespace file_list {
FileListPage* construct(FileListPage*, const char* title, const char* file, uint32_t index, const char* text);
FileListPage* chosen(XIIICell* list);             // null: none
char* chosen_file(XIIICell*);
char* chosen_title(XIIICell*);
char* chosen_text(XIIICell*);
uint32_t chosen_index(XIIICell*);
void release(FileListPage*);
bool on_mouse_leave(FileListPage*, Input*);
bool on_mouse_click(FileListPage*, Input*);
bool on_mouse_double_click(FileListPage*, Input*);
bool do_mouse_down(FileListPage*, Input*);
} // namespace file_list

namespace option_box {
OptionBox* construct(OptionBox*, XIIICell*, int32_t option, bool on);
void on_populate(OptionBox*);
void on_force(OptionBox*);
void on_prevent(OptionBox*);
bool on_mouse_down(OptionBox*, Input*);
void set(OptionBox*, bool on);
} // namespace option_box

namespace panel_page {
void set_panel(PanelPage*, XIIIGraphicNode* panel, const char* mask);
void draw(PanelPage*);
bool do_mouse_down(PanelPage*, Input*);
SettingPage* construct_setting(SettingPage*);
NamePage* construct_player_name(NamePage*);
void on_populate(SettingPage*);
bool on_mouse_down_on_setting(SettingPage*, Input*);
bool on_mouse_down_on_player(NamePage*, Input*);
void show_chosen(PanelPage*, bool on);
template <addr Table> XIIIPage* construct_clickable(XIIIPage* p) {
    construct_page(kProgram, p);
    use_table(p, Table);
    port::Original<void(XIIISprite*, bool)>{"hooligans", 0x463600, port::Convention::Thiscall}(p, true);
    return p;
}
bool on_mouse_down_in_bar(ClickPage*, Input*);
bool on_mouse_down_on_level(ClickPage*, Input*);
} // namespace panel_page

namespace credits {
void on_force(CreditsPage*);
void on_prevent(CreditsPage*);
bool on_key_down(CreditsPage*, Input*);
bool on_mouse_down(CreditsPage*, Input*);
void on_select_frame(CreditsPage*);
} // namespace credits

namespace menu_edit {
MenuEdit* construct(MenuEdit*);
void on_populate(MenuEdit*);
void set_panel(MenuEdit*, XIIIGraphicNode* panel, int32_t argument);
void on_force(MenuEdit*);
void on_update(MenuEdit*);                        // the text ends on the right
char insert_digit(MenuEdit*, char);
void on_enter(MenuEdit*, XIIIControl*);
void on_leave(MenuEdit*, XIIIControl*);
bool on_mouse_enter(MenuEdit*, Input*);
bool on_mouse_leave(MenuEdit*, Input*);
bool on_key_down(MenuEdit*, Input*);
bool do_mouse_down(MenuEdit*, Input*);

void on_populate_centered(CenteredEdit*);
void on_populate_player(PlayerEdit*);
void on_update_centered(CenteredEdit*);
char insert_address(MenuEdit*, char);
bool on_key_down_in_address(MenuEdit*, Input*);

char insert_capital(MenuEdit*, char);
bool on_key_down_in_player(PlayerEdit*, Input*);
void on_enter_player(PlayerEdit*, XIIIControl*);
void on_leave_player(PlayerEdit*, XIIIControl*);

bool on_key_down_in_save(CenteredEdit*, Input*);
void on_update_save(CenteredEdit*);
} // namespace menu_edit

namespace flag {
void on_populate(Flag*);
void draw(Flag*, int32_t step, XIIIGraphicNode* to, XIIIGraphicNode* from); // one of 24 pictures of a moving flag
} // namespace flag
} // namespace hgn::screens
