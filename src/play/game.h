#pragma once
// HGGame: the running mission or match, its players, and the files in which missions are saved.
#include "match/session.h"
#include "play/world.h"

namespace hgn::play {
#pragma pack(push, 1)
struct Game {
    static constexpr int32_t kPlaces = 4, kTextRoom = 260;
    static constexpr addr kHostHimself = 1, kComputer = 2; // in `players`; more than 10: address of a match::Player
    addr table;
    addr logic_data, mastermind_data, bots_data;  // of a saved mission; 0: as at the start
    uint32_t logic_size, mastermind_size, bots_size;
    int32_t look_x, look_y;                       // middle of the screen; -1: where the player starts
    int32_t own_number;                           // 1, 2, 4 or 5
    addr players[kPlaces];
    char own_name[kTextRoom];
    Ptr<XIIINode> listener;                       // of the simulation: for the screen, and two for the computer players
    Ptr<XIIIObject> knowledge_listener, task_listener;
    char level_file[kTextRoom], level_name[kTextRoom], level_path[kTextRoom], saved_path[kTextRoom];
    bool alone, hosting, guest, leaving;
    Ptr<XIIINode> search;                         // command that ends the search for matches
    bool finished;
    uint32_t unknown_561;
    bool has_restarted;
};
static_assert(sizeof(Game) == 0x566 && offsetof(Game, own_number) == 0x24 && offsetof(Game, listener) == 0x13c && offsetof(Game, level_name) == 0x24c);
static_assert(offsetof(Game, saved_path) == 0x454 && offsetof(Game, alone) == 0x558 && offsetof(Game, search) == 0x55c && offsetof(Game, finished) == 0x560);
#pragma pack(pop)

inline XIIILevel* menu() { return variable<XIIILevel>(0x545fb4).get(); } // HGMenuLevel
inline XIIIEngine* engine() { return variable<XIIIEngine>(0x545210).get(); }

namespace game {
inline Game* the() { return variable<Game>(0x5450f0).get(); }
void on_populate(XIIIEngine*);                    // the program starts
void on_free(XIIIEngine*);
Game* construct(Game*);
void destruct(Game*);
void forget_players(Game*);
void begin(Game*);                                // the countdown of a match is over, or a mission starts
bool load_level(Game*);
bool start_mission(Game*);                        // the level is loaded
bool create_mission(Game*);
bool end_mission();
bool end(Game*);
bool quit(Game*);
bool save(Game*, uint32_t level, const char* name, const char* file);
// False replaces the savegame exception. A missing part leaves both outputs alone; a short read leaves the new buffer and advertised size.
[[nodiscard]] bool read_part(const char* name, addr archive, addr* data, uint32_t* size);
bool load(Game*, const char* path);
bool open_page(bool with_picture, int32_t, int32_t, int32_t page); // of the menu; the mission waits behind it, or ends
bool give_order(void* package);

void play_alone(Game*);
bool end_alone(Game*);
bool host(Game*, const char* game_name, const char* player);
bool close(Game*);
void rename(Game*, const char*);
bool browse(Game*, const char* player);
bool leave(Game*);
void choose_badges(Game*, int32_t badge);
bool pause_for_all(Game*, bool on);
bool greet(Game*, int32_t number, const char* name); // a guest who has joined: his number and his name
bool tell_level(Game*, const char* name, int32_t kind_of_game);
bool run_match(Game*);
bool tell_name(Game*, int32_t number, const char* name);
int32_t take_place(Game*, addr player);           // the number of the player; 0: no place is free
int32_t free_place(Game*, int32_t place);
int32_t number_of_place(Game*, int32_t place);
bool search_network(Game*);
void on_search_ends(XIIINode*);
bool search_address(Game*, const char* address);
bool ask_address(Game*, const char* address);
bool join(Game*, const match::FoundHost*);
bool load_running_level();                        // these are called by the match
void carry_out(logic::OrderPackage*);
void on_player_joined(const match::Player*);
void on_player_left(const match::Player*);
} // namespace game
} // namespace hgn::play
