#pragma once
// HGMenuPButton: a button of the menu. Its pictures are made from the background of the menu, a shape and a mask, in the colours of the
// player. The classes on top of it only say what happens after a click.
#include "screens/menu.h"

namespace hgn::screens {
#pragma pack(push, 1)
struct PlateButton : XIIIButton {
    static constexpr std::string_view kType = ".?AVHGMenuPButton@@";
    Ptr<const char> shape_name, mask_name;
    bool can_be_dimmed;
    Ptr<XIIIGraphicNode> shape;
    uint32_t drawn_on;                            // number of the background that the pictures were made from
    Ptr<XIIIGraphicNode> panel;                   // that the button is on; null: on the background
    Ptr<Sequence> up_sequence;
    Ptr<XIIIGraphicNode> up_picture;
    Ptr<Sequence> down_sequence;
    Ptr<XIIIGraphicNode> down_picture;
    Ptr<Sequence> dimmed_sequence;
    Ptr<XIIIGraphicNode> dimmed_picture;
    Ptr<Sequence> hilited_sequence;
    Ptr<XIIIGraphicNode> hilited_picture;
    bool chosen;                                  // its page is shown: the button looks pressed
    int32_t press_sound, hover_sound;
    bool hovered;
};
static_assert(sizeof(PlateButton) == 0x17f);

struct SeasonButton : PlateButton { int32_t level; };
struct RepeatButton : PlateButton {               // goes on working while it is held
    static constexpr std::string_view kType = ".?AVHGMenuRepeatButton@@";
    enum Slot : uint32_t { kOnRepeat = kXIIIButtonSlots };
    int32_t delay, waited;                        // in frames
    int32_t repeats;
    bool held;
};
static_assert(sizeof(RepeatButton) == 0x18c);
struct ChangeButton : RepeatButton {              // two numbers that say what it changes and by how much; HGMenuScrollButton has the list in the second
    int32_t what, by;
};
static_assert(sizeof(ChangeButton) == 0x194);

struct SettingBox : ChangeButton { bool on; };    // HGMenuCheckbox
static_assert(sizeof(SettingBox) == 0x195);

struct StatisticsButton : XIIIButton {            // HGStatsScrollButton
    int32_t direction;
    uint8_t unknown[4];
    Ptr<const char> up_name, down_name;
    uint8_t unknown_150[4];
    Ptr<XIIIPage> hilited_page, down_page;
};
static_assert(sizeof(StatisticsButton) == 0x15c);
#pragma pack(pop)

namespace plate_button {
PlateButton* construct(PlateButton*);
void on_free(PlateButton*);
void set_up(PlateButton*, XIIIGraphicNode* panel, const char* shape, const char* mask, bool can_be_dimmed);
void on_populate(PlateButton*);
void draw(PlateButton*);
void choose(PlateButton*);                        // looks pressed until release()
void release(PlateButton*);
bool do_mouse_down(PlateButton*, Input*);
bool do_mouse_move(PlateButton*, Input*);
bool do_mouse_leave(PlateButton*, Input*);
} // namespace plate_button

namespace repeat_button {
RepeatButton* construct(RepeatButton*);
ChangeButton* construct_change(ChangeButton*);
void set_change(ChangeButton*, int32_t by, int32_t what);
void on_select_frame(RepeatButton*);
bool on_mouse_down(RepeatButton*, Input*);
bool on_mouse_enter(RepeatButton*, Input*);
bool on_mouse_leave(RepeatButton*, Input*);
bool do_mouse_down_on_setting(ChangeButton*, Input*); // HGMenuMGameSettingButton
void change_setting(ChangeButton*);
void scroll_list(ChangeButton*);
void change_color(ChangeButton*);
void change_icon(ChangeButton*);
} // namespace repeat_button

namespace statistics_button {
void on_populate(StatisticsButton*);
bool on_mouse_move(StatisticsButton*, Input*);
bool on_mouse_up(StatisticsButton*, Input*);
bool on_mouse_down(StatisticsButton*, Input*);
bool on_mouse_leave(StatisticsButton*, Input*);
void on_prevent(StatisticsButton*);
} // namespace statistics_button

namespace clicks {                                // what the buttons do
template <int32_t Page> void go_to(XIIIButton*) { menu::go_to_page(Page); }
template <int32_t By> void next_game_type(XIIIButton*) { menu::next_game_type(By); }
template <bool Restart> void leave_statistics(XIIIButton*) { menu::leave_statistics(Restart); }
template <void (*Do)()> void run(XIIIButton*) { Do(); }
bool on_mouse_down_home(XIIIButton*, Input*);     // on the title of the main page
void leave_mission(XIIIButton*);
void confirm_player(XIIIButton*);
void create_player(XIIIButton*);
void start_season(SeasonButton*);
void browse(PlateButton*);
void host(PlateButton*);
void scan(PlateButton*);
void start_match(XIIIButton*);
void join_match(XIIIButton*);
void start_network_level(XIIIButton*);
void cancel(XIIIButton*);
void accept_address(XIIIButton*);
void look_for_address(XIIIButton*);
void check_setting(ChangeButton*);                // HGMenuCheckbox
} // namespace clicks
bool read_address(const EditBox*);                // four numbers from 0 to 255
} // namespace hgn::screens
