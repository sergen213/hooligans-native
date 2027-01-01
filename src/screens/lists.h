#pragma once
// The lists of the menu: players, saved games, and matches in the network.
#include "match/session.h"
#include "screens/files.h"
#include "screens/scroll.h"

namespace hgn::screens {
#pragma pack(push, 1)
struct ProfileData : XIIINode {                   // HGProfileData: a player, in the file "Profiles"
    static constexpr std::string_view kType = ".?AVHGProfileData@@";
    Ptr<char> player, team;
    int32_t player_icon, team_icon;
    int32_t level;
    Ptr<char> level_name;
    int32_t color1, color2;                       // numbers of colours
    int32_t last_level;                           // that is open
    int32_t master_volume, music_volume, effects_volume, game_speed, scroll_speed;
    bool shadows, gore;
    int32_t connection;                           // 0 to 2: how fast it is
    int32_t address_count;
    Ptr<Address> addresses;                       // of matches, typed by the player
};
static_assert(sizeof(ProfileData) == 0x6e && offsetof(ProfileData, connection) == 0x62);
struct ProfilePage : XIIIPage {                   // HGProfileListPage
    static constexpr std::string_view kType = ".?AVHGProfileListPage@@";
    bool chosen, hovered;
    Ptr<ProfileData> profile;
    Ptr<XIIIPage> name, level;
    Ptr<const char> press_sound;                  // a file
};
static_assert(sizeof(ProfilePage) == 0x168);
struct ProfileList : ScrollCell {                 // HGProfileList
    int32_t lines;
    Ptr<XIIIList> profiles;
    Ptr<ProfileData> current, confirmed;
    bool unknown_80;
};
static_assert(sizeof(ProfileList) == 0x81);

struct SaveNode : Node {
    Ptr<char> file, path;
    Ptr<char> level, name;
    int32_t number;                               // of the level
    files::Clock clock;
};
static_assert(sizeof(SaveNode) == 0x2e);
struct SavePage : XIIIPage {                      // HGSavegameListPage
    static constexpr std::string_view kType = ".?AVHGSavegameListPage@@";
    bool chosen, hovered;
    Ptr<SaveNode> save;
    uint8_t unknown[8];
};
static_assert(sizeof(SavePage) == 0x164);
struct SaveList : ScrollCell {                    // HGSavegameList
    static constexpr int32_t kShown = 10, kLineHeight = 17;
    uint32_t unknown_70;
    List saves;
    int32_t unknown_90, unknown_94;
    int32_t first_shown;
};
static_assert(sizeof(SaveList) == 0x9c && offsetof(SaveList, saves) == 0x74);

struct ServerPage : XIIIPage {                    // HGServerListPage
    static constexpr std::string_view kType = ".?AVHGServerListPage@@";
    bool chosen, hovered;
    Ptr<match::FoundHost> host;
    Ptr<XIIIPage> name, state, level, kind, ping, players;
};
static_assert(sizeof(ServerPage) == 0x174);
struct ServerList : ScrollCell { int32_t lines; }; // HGServerList
static_assert(sizeof(ServerList) == 0x74);
#pragma pack(pop)

// The cast only tests the type. The menu reads the line at the original node, not at an adjusted pointer.
template <class Page> Page* line_of_type(XIIINode* node) {
    return object_cast<Page>(node) ? static_cast<Page*>(node) : nullptr;
}
template <class Page, class Visit> void for_each_line(const XIIIList* list, Visit visit) {
    for (XIIINode* node = list->first.get(); node; node = node->next.get())
        if (Page* const line = line_of_type<Page>(node)) visit(line);
}
template <class Page> Page* chosen_line(const XIIIList* list) {
    for (XIIINode* node = list->first.get(); node; node = node->next.get())
        if (Page* const line = line_of_type<Page>(node); line && line->chosen) return line;
    return nullptr;
}
void construct_line(XIIIPage* line, addr table);

bool on_load_profile(ProfileData*, XIIIStream*);   // the addresses, which are no plain members
bool on_save_profile(ProfileData*, XIIIStream*);

namespace profile_list {
ProfileData* create_profile(void*);
ProfileList* construct(ProfileList*);
void on_populate(ProfileList*);
void on_free(ProfileList*);
void on_prevent(ProfileList*);
void on_force(ProfileList*);
void load(ProfileList*);
void save(ProfileList*);
void add_new(ProfileList*);                       // a player, who is shown then
ProfilePage* add_line(ProfileList*, ProfileData*);
int32_t index(ProfileList*);                      // of the current player, -1: none
void show(ProfileList*, ProfileData*);            // makes this player the current one
ProfileData* current(ProfileList*);
void rename(ProfileList*, char* player, char* team); // takes both texts over
void remove(ProfileList*, int32_t index);
void set_colors(ProfileList*, int32_t color1, int32_t color2);
void set_icons(ProfileList*, int32_t player, int32_t team);
} // namespace profile_list

namespace profile_page {
void on_populate(ProfilePage*);
void on_prevent(ProfilePage*);
void on_force(ProfilePage*);
bool on_mouse_enter(ProfilePage*, Input*);
bool on_mouse_leave(ProfilePage*, Input*);
bool on_mouse_click(ProfilePage*, Input*);
bool on_mouse_double_click(ProfilePage*, Input*);
bool do_mouse_down(ProfilePage*, Input*);
void choose(ProfilePage*, uint32_t);
void release(ProfilePage*);
} // namespace profile_page

int32_t read_line(XIIIStream*, files::Path&);      // like that of the stream, but what does not fit is left out

namespace save_list {
SaveList* construct(SaveList*);
void destruct(SaveList*);
void on_populate(SaveList*);
void on_prevent(SaveList*);
void on_force(SaveList*);
void scroll_lines(SaveList*, int32_t);
void scroll_pages(SaveList*, int32_t);
void read_files(SaveList*);                       // those of the current player
void sort(SaveList*);                             // the newest one first
SavePage* add_line(SaveList*, int32_t index, SaveNode*);
SaveNode* chosen_save(SaveList*);
SavePage* chosen_page(SaveList*);
int32_t chosen_index(SaveList*);                  // -1: none
char* chosen_file(SaveList*);
char* chosen_path(SaveList*);
void rename_chosen(SaveList*, const char* name);
void release_all(SaveList*);
} // namespace save_list

namespace save_page {
void on_populate(SavePage*);
bool on_mouse_enter(SavePage*, Input*);           // of the lines in FileListPage as well
bool on_mouse_click(SavePage*, Input*);
void choose(SavePage*, uint32_t);
} // namespace save_page

namespace server_list {
void show(ServerList*, List* hosts);
void add_line(ServerList*, match::FoundHost*);
match::FoundHost* chosen(ServerList*);            // null: none
} // namespace server_list
namespace server_page {
void on_populate(ServerPage*);
void on_prevent(ServerPage*);
void on_force(ServerPage*);
bool on_mouse_enter(ServerPage*, Input*);
bool on_mouse_leave(ServerPage*, Input*);
bool on_mouse_click(ServerPage*, Input*);
void release(ServerPage*);
} // namespace server_page
} // namespace hgn::screens
