#pragma once
// The match sees only these fields of the game and its menu. The other modules supply their callbacks.
#include "match/exchange.h"
#include "match/session.h"
#include <algorithm>

namespace hgn::match::program {
constexpr auto kMember = port::Convention::Thiscall;
constexpr auto kPlain = port::Convention::Cdecl;

#pragma pack(push, 1)
struct Multiplayer {
    uint8_t gap0[0x24];
    int32_t own_number;                           // 1, 2, 4 or 5
    addr players[kPlaces];                        // record of the guest there; 1: the host himself, 2: the computer, 0: free
    char own_name[0x110];
    char level_file[kTextRoom], level_name[kTextRoom], level_path[kTextRoom], saved_path[kTextRoom];
    bool alone, hosting, guest, leaving;          // leaving: this player has ended the connection himself
    addr waiting_box;
    bool finished;

    int32_t player_count() const { return int32_t(std::ranges::count_if(players, [](addr p) { return p != 0; })); }
};
struct GraphicSource { uint8_t gap[0x1c]; addr surface; uint8_t gap1[0x28]; int32_t width, height; };
struct BadgeField { uint8_t gap[0x128]; Ptr<GraphicSource> picture; };
struct Menu {
    uint8_t gap0[0x68];
    addr graphics;                                // list that makes pictures
    uint8_t gap1[0xed];
    Ptr<char> player_name;
    uint8_t gap2[0x184];
    Ptr<BadgeField> badge;                        // of the player at this computer
    uint8_t gap3[0xb0];
    int32_t kind_of_game;
    uint8_t gap4[0x8d];
    bool sent_away;                               // by the host
    uint8_t gap5[0x1da];
    int32_t end_of_match;                         // 1: left, 2: lost the host
};
struct BadgeCounters {                            // of the host. The first three count the host himself
    int32_t announced, blocks, complete, unused, answers, pictures;
};
#pragma pack(pop)
static_assert(offsetof(Multiplayer, own_name) == 0x38 && offsetof(Multiplayer, level_file) == 0x148 && offsetof(Multiplayer, alone) == 0x558 && offsetof(Multiplayer, finished) == 0x560);
static_assert(offsetof(Multiplayer, saved_path) == 0x454);
static_assert(offsetof(GraphicSource, width) == 0x48 && offsetof(Menu, player_name) == 0x159 && offsetof(Menu, badge) == 0x2e1 && offsetof(Menu, kind_of_game) == 0x395);
static_assert(offsetof(Menu, sent_away) == 0x426 && offsetof(Menu, end_of_match) == 0x601);

struct Variables {
    Multiplayer* multiplayer;
    Menu* menu;
    void* session;                                // the game that is running; may be missing
    void* engine;
    void* pause_window;                           // may be missing
    void* team_pictures;                          // of the running match, by the number of the player
    port::Ptr<base::Image>* badges;               // eight
    uint32_t* badge_bytes;                        // eight
    BadgeCounters* counters;
    bool* waits_for_number;                       // a guest that the host has not greeted yet
    bool* unknown_flag;
};
Variables variables();                            // in bindings.cpp

inline constexpr port::Original<void(Menu*, bool)> show_kind_of_game{"hooligans", 0x429ca0, kMember};
inline constexpr port::Original<void(Menu*, const void*)> take_settings{"hooligans", 0x42a2e0, kMember};
inline constexpr port::Original<void(Menu*, int32_t, addr)> show_player{"hooligans", 0x42a8c0, kMember};  // number, text that the menu keeps
inline constexpr port::Original<void(Menu*, const FoundHost*)> show_host{"hooligans", 0x42b860, kMember};
inline constexpr port::Original<void(Menu*)> clear_hosts{"hooligans", 0x42b790, kMember};
inline constexpr port::Original<void(Menu*, int32_t)> next_stage{"hooligans", 0x42bcc0, kMember};         // 5: play, 6: exchange the badges
inline constexpr port::Original<addr(addr, int32_t, int32_t)> make_picture{"hooligans", 0x450be0, kMember};
inline constexpr port::Original<void(void*, int32_t, addr)> set_team_picture{"hooligans", 0x401ac0, kMember};
inline constexpr port::Original<void(void*)> show_pause{"hooligans", 0x40d810, kMember}, hide_pause{"hooligans", 0x40d850, kMember};
inline constexpr port::Original<void(int32_t, int32_t, int32_t, int32_t)> open_page{"hooligans", 0x404cd0, kPlain};
inline constexpr port::Original<void(uint32_t)> set_random{"hooligans", 0x459540, kPlain};
inline constexpr port::Original<bool(int32_t, char*)> folder_name{"xiiigame", 0x10016db0, kPlain};
inline constexpr port::Original<bool(const char*, const char*, char*)> append_to_path{"xiiigame", 0x10018450, kPlain};
constexpr uint32_t kTakeImage = 91;               // slot of a picture: bool (Image*)
constexpr uint32_t kEndSession = 174, kContinue = 116; // slots of the running game and of the engine
} // namespace hgn::match::program
