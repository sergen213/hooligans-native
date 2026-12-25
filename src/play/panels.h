#pragma once
// The panels over a mission. They are missing while no mission runs.
#include "play/world.h"
#include "ui/edit_box.h"

namespace hgn::play {
#pragma pack(push, 1)
struct PanelBounds { int32_t left, top; };        // below 0: from the right or lower border of the screen
struct Panel : XIIICell {                         // HGPanel: has one size when it is open and another when it is closed
    enum Slot : uint32_t { kClose = kXIIICellSlots, kOpen, kPanelSlots };
    bool is_open;
    PanelBounds open_at;
    int32_t open_width, open_height;
    PanelBounds closed_at;
    int32_t closed_height, closed_width;
    Ptr<Panel> opens, closes;                     // another one that opens, or closes, with it
    Ptr<XIIIFontNode> font;

    void open() { call(this, kOpen); }
    void close() { call(this, kClose); }
};
static_assert(offsetof(Panel, font) == 0x91 && sizeof(Panel) == 0x95);
struct PanelBack : XIIISprite {                   // HGPanelBack: a click opens or closes the panel
    Ptr<const char> file;
    Ptr<Panel> panel;
};
static_assert(sizeof(PanelBack) == 0xc4);

// ---- mini map
struct MiniMap : XIIISprite {                     // HGMiniMap
    Ptr<XIIIGraphicNode> map, dots, shown;        // dots: the people and cars; shown: both together
    bool has_changed;
    int32_t map_width, map_height;
    float scale;                                  // pixels for each cell
    int32_t columns, rows;                        // of the mission, in cells
    addr lock;                                    // of the dots
};
static_assert(offsetof(MiniMap, scale) == 0xd1 && sizeof(MiniMap) == 0xe1);
struct ViewFrame : XIIISprite {                   // HGMinimapPointer: the part that is on the screen
    Ptr<XIIIGraphicNode> graphic;
    int32_t width, height;
};
static_assert(sizeof(ViewFrame) == 0xc8);
struct MiniMapPanel : Panel {                     // HGMiniMapPanel
    Ptr<MiniMap> minimap;
    Ptr<ViewFrame> view_frame;
    Ptr<XIIISprite> marks[2];                     // places that the present speech is about
    Ptr<XIIIPage> money;
};
static_assert(sizeof(MiniMapPanel) == 0xa9);

// ---- own leaders
struct Shortcut : XIIISprite {                    // HGShortcut
    enum State : int32_t { kUsual, kDead, kIsSelected };
    Ptr<Thing> thing;
    int32_t state;
    Ptr<Sequence> pictures[3];
};
static_assert(sizeof(Shortcut) == 0xd0);
struct ShortcutPanel : Panel {                    // HGShortcutPanel
    static constexpr int32_t kWidth = 31;         // of one
    uint32_t unused;
    Ptr<XIIISprite> end, start;
    Ptr<XIIIObjects> shortcuts;
};
static_assert(sizeof(ShortcutPanel) == 0xa5);

// ---- money, points, time and texts
struct Timer : XIIIPage {                         // HGTimer
    int32_t seconds, steps;
    uint8_t shows_zero;                           // a byte: the original reads it before it sets it
    Ptr<XIIIPage> cover;                          // while there is no time limit
};
static_assert(sizeof(Timer) == 0x163);
struct SpeechPage : XIIIPage { uint32_t has_two_places; }; // HGMTPage: a click shows the place, or one of two
static_assert(sizeof(SpeechPage) == 0x15a);
struct ChatBox;
struct ChatEdit : EditBox {                       // HGChatboxEdit
    static constexpr std::string_view kType = ".?AVHGChatboxEdit@@";
    uint8_t ignores_letter;                       // the one that has opened it
    int32_t cursor_line;
    Ptr<ChatBox> box;
};
static_assert(sizeof(ChatEdit) == 0x9193);
struct ChatBox : XIIICell {                       // HGChatbox
    Ptr<XIIIFontNode> own_font, font;
    Ptr<XIIIPage> line;
    Ptr<ChatEdit> edit;
    Ptr<SpeechPage> speech;
    uint32_t unused;
};
static_assert(sizeof(ChatBox) == 0x80);
struct ExtensionPanel : Panel {                   // HGExtensionPanel
    static constexpr int32_t kQueue = 10;
    Ptr<XIIIFontNode> digits;
    Ptr<ChatBox> chat;
    Ptr<XIIIPage> points, value;
    Ptr<Timer> timer;
    int32_t steps_left;                           // of the present speech
    int32_t first, next;                          // in the queue
    int32_t queue[kQueue];                        // numbers of speeches; -1: none
    bool was_open, shall_be_open;                 // after the speech
    int32_t speech;                               // the last one
    uint8_t opened_itself;
};
static_assert(offsetof(ExtensionPanel, was_open) == 0xdd && sizeof(ExtensionPanel) == 0xe4);

// ---- windows
struct MessageWindow : XIIICell { uint32_t unused; }; // HGMessageWindow
static_assert(sizeof(MessageWindow) == 0x6c);
struct WaitWindow : XIIICell {                    // HGPopupWindow: the game waits, is paused, or the player wants to leave
    bool is_paused, asks, is_waiting;
    Ptr<XIIIPage> background, waiting, paused, question;
    Ptr<XIIIButton> yes, no;
};
static_assert(sizeof(WaitWindow) == 0x83);
struct TeamCounters {                             // of a match, and of some missions
    static constexpr int32_t kTeams = 4;
    Ptr<XIIICell> cell;
    Ptr<XIIIFontNode> small, large;
    Ptr<XIIISprite> badges[kTeams];
    Ptr<XIIIPage> pages[kTeams];                  // the best team is first
    int32_t teams;
    int32_t shown[kTeams];
    bool is_shown;
};
static_assert(offsetof(TeamCounters, teams) == 0x2c && sizeof(TeamCounters) == 0x41);
#pragma pack(pop)

namespace panels {
constexpr auto kThis = port::Convention::Thiscall;
template <class... A> using Call = port::Original<void(void*, A...)>;
template <class R, class... A> using Ask = port::Original<R(void*, A...)>;
inline MiniMap* minimap() { return variable<MiniMap>(0x545240).get(); }
inline MiniMapPanel* minimap_panel() { return variable<MiniMapPanel>(0x5451d0).get(); }
inline ShortcutPanel* shortcuts() { return variable<ShortcutPanel>(0x5451cc).get(); }
inline ExtensionPanel* extension() { return variable<ExtensionPanel>(0x5451d4).get(); }
inline XIIICell* info() { return variable<XIIICell>(0x5451d8).get(); } // HGInfoPanel, is still original
inline TeamCounters* counters() { return variable<TeamCounters>(0x5451dc).get(); }
inline XIIIList* selected() { return variable<XIIIList>(0x5451e4).get(); } // nodes with the selected things
inline XIIISprite* tutorial() { return variable<XIIISprite>(0x5451e8).get(); }
inline MessageWindow* messages() { return variable<MessageWindow>(0x5451ec).get(); }
inline WaitWindow* wait_window() { return variable<WaitWindow>(0x5451f0).get(); }
inline Thing* shown_thing() { return guest::ref<Ptr<Thing>>(guest::to_guest(info()) + 0xe9).get(); } // in the info panel
inline Thing* thing_of(const XIIINode* node) { return guest::ptr<Thing>(node->data); }

inline constexpr Call<Thing*, bool> show_info{"hooligans", 0x4190f0, kThis};
inline constexpr Call<> refresh_info{"hooligans", 0x419410, kThis};
inline constexpr Ask<XIIICell*, Panel*> construct_info{"hooligans", 0x417d60, kThis};
inline constexpr Call<Thing*> tutorial_arrived{"hooligans", 0x4334e0, kThis};
inline constexpr Call<Thing*, const logic::MoveStep*> tutorial_moved{"hooligans", 0x433550, kThis};
inline constexpr Call<Thing*, Thing*, bool> tutorial_entered{"hooligans", 0x433460, kThis}; // false: left

// ---- what all share
void append(XIIICell*, XIIIList* child);          // and populates it
XIIIPage* create_label(XIIICell*, Ptr<XIIIPage>&, int32_t left, int32_t top, int32_t width, int32_t height, XIIIFontNode*); // transparent paper
XIIIFontNode* add_font(const char* name, int32_t height, int32_t space, int32_t gap);
Panel* construct(Panel*, Panel* opens);
void set_closes(Panel*, Panel*);
void on_populate(Panel*);
void open(Panel*);
void close(Panel*);
void on_populate_back(PanelBack*);
bool on_click_back(PanelBack*, Input*);
bool on_enter_back(PanelBack*, Input*);
bool on_leave_back(PanelBack*, Input*);

MiniMap* construct_minimap(MiniMap*, int32_t width, int32_t height);
void on_populate_minimap(MiniMap*);
void set_map(MiniMap*, XIIIGraphicNode*, int32_t columns, int32_t rows);
void do_select_frame_minimap(MiniMap*);
void remove_from_minimap(MiniMap*, int32_t x, int32_t y, uint32_t direction, logic::GroundMap*); // no ground: one cell
void add_to_minimap(MiniMap*, int32_t x, int32_t y, uint32_t direction, logic::GroundMap*, uint32_t color); // color: number of the player
void on_free_minimap(MiniMap*);
bool on_click_minimap(MiniMap*, Input*);
MiniMapPanel* construct_minimap_panel(MiniMapPanel*, Panel* opens);
void on_populate_minimap_panel(MiniMapPanel*);
void open_minimap(MiniMapPanel*);
void close_minimap(MiniMapPanel*);
void show_view(MiniMapPanel*, const View*);
void show_money(MiniMapPanel*, int32_t);
void show_marks(MiniMapPanel*, int32_t x1, int32_t y1, int32_t x2, int32_t y2); // -1: none
void hide_marks(MiniMapPanel*);
void on_populate_view_frame(ViewFrame*);
void set_view_frame(ViewFrame*, int32_t left, int32_t top, int32_t width, int32_t height);

Shortcut* construct_shortcut(Shortcut*, Thing*);
void on_populate_shortcut(Shortcut*);
bool on_click_shortcut(Shortcut*, Input*);
void do_select_frame_shortcut(Shortcut*);
void on_populate_shortcut_end(XIIISprite*);
bool on_click_shortcut_end(XIIISprite*, Input*);
void on_populate_shortcuts(ShortcutPanel*);
void add_shortcut(ShortcutPanel*, Thing*);
void open_shortcuts(ShortcutPanel*);
void close_shortcuts(ShortcutPanel*);

ChatBox* construct_chat(ChatBox*);
void on_populate_chat(ChatBox*);
void on_populate_chat_edit(ChatEdit*);
bool on_chat_key(ChatEdit*, Input*);
char insert_in_chat(ChatEdit*, char);
void send_chat(ChatBox*, const char*);
void add_chat(ChatBox*, const char*, bool is_own, bool clears);
void begin_chat(ChatBox*);
void show_speech_page(ChatBox*, const char* picture, const char* unused, const char* voice, uint32_t has_two_places);
ExtensionPanel* construct_extension(ExtensionPanel*, Panel* opens, XIIIFontNode* digits);
void on_populate_extension(ExtensionPanel*);
void open_extension(ExtensionPanel*);
void close_extension(ExtensionPanel*);
void show_message(ExtensionPanel*, const char*, int32_t player);
void open_chat(ExtensionPanel*);
void show_points(ExtensionPanel*, int32_t);
void show_value(ExtensionPanel*, int32_t);
void set_goals(ExtensionPanel*, int32_t steps);   // time limit
void begin_mission(ExtensionPanel*);              // without one
void step(ExtensionPanel*);
void show_speech(ExtensionPanel*, int32_t number);
void look_at_speech(ExtensionPanel*, int32_t place); // 0 or 1
bool on_click_speech(SpeechPage*, Input*);
Timer* construct_timer(Timer*);
void on_populate_timer(Timer*);
void set_timer(Timer*, int32_t steps);
void hide_timer(Timer*);
void step_timer(Timer*);

void do_select_frame_messages(MessageWindow*);
void remove_message(MessageWindow*, XIIIPage*);
WaitWindow* construct_wait_window(WaitWindow*);
void on_populate_wait_window(WaitWindow*);
void begin_waiting(WaitWindow*);
void end_waiting(WaitWindow*);
void pause(WaitWindow*);
void resume(WaitWindow*);
void ask(WaitWindow*);
void do_not_leave(WaitWindow*);
void leave(WaitWindow*);
bool on_wait_window_key(XIIIPage* background, Input*);
void on_yes(XIIIButton*);
void on_no(XIIIButton*);

TeamCounters* construct_counters(TeamCounters*, XIIICell*);
void create_counters(TeamCounters*);
void show_counters(TeamCounters*);
void refresh_counters(TeamCounters*);
} // namespace panels
} // namespace hgn::play
