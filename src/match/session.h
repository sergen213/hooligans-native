#pragma once
// A network match from the lobby to the end: a computer is its host or a guest. The lobby (lobby.h, and the original's
// functions from 0x404dd0) calls these functions and gets its events back.
#include "match/exchange.h"
#include "match/checks.h"

namespace hgn::match {
#pragma pack(push, 1)
struct Text { int32_t size; Ptr<char> data; };
struct FoundHost {                                // a line on the page with the games
    char game[32];                                // "number of the level~its name~kind of game~players"
    char player[14], address[15];                 // an address of 15 characters ends in the ping
    int32_t ping;
    uint32_t port;
    bool typed, answered;                         // set by the page: address typed by hand, and it has answered
    uint32_t host;                                // number of src/net
};
struct LobbyEvents { addr joined, left, text; };  // void (Player*), void (Player*), void (Text*)
struct SearchEvents { addr found, disconnected; }; // void (FoundHost*), void (connection)
struct ConnectionTable { addr unused, closed, received; };

struct Session {                                  // the variables of the original, in its order
    static constexpr int kSearches = 256;
    Ptr<Exchange> exchange;                       // also in single player missions
    uint32_t gap0;
    Text received_by_host;
    uint8_t gap1[0x58];
    LobbyEvents host_events;
    uint8_t gap2[0x14];
    Text greeting;                                // the last text the host has sent; each new guest gets it first
    uint8_t gap3[0x30];
    uint32_t server;
    uint32_t gap4;
    Player from_guest;
    uint8_t gap5[3];
    SearchEvents search_events;
    uint8_t gap6[0x10];
    LobbyEvents guest_events;
    int32_t search_count;
    Player from_host;
    uint8_t gap7[3];
    Player own;
    uint8_t gap8[3];
    uint32_t connection;                          // to the host
    uint8_t host_receiver_flags;
    uint8_t gap9[3];
    Callbacks callbacks;
    OrderPackage host_start_order;                // static storage beside the callbacks, not owned by an exchange
    uint8_t gap10[6];
    ConnectionTable guest_table;
    uint32_t gap11;
    Text received_by_guest;
    uint32_t searches[kSearches];
};
#pragma pack(pop)
static_assert(sizeof(FoundHost) == 0x4b && offsetof(FoundHost, address) == 0x2e && offsetof(FoundHost, host) == 0x47);
static_assert(offsetof(Session, host_events) == 0x68 && offsetof(Session, greeting) == 0x88 && offsetof(Session, server) == 0xc0 && offsetof(Session, from_guest) == 0xc8);
static_assert(offsetof(Session, search_events) == 0xf0 && offsetof(Session, guest_events) == 0x108 && offsetof(Session, from_host) == 0x118 && offsetof(Session, own) == 0x140);
static_assert(offsetof(Session, connection) == 0x168 && offsetof(Session, host_receiver_flags) == 0x16c && offsetof(Session, callbacks) == 0x170);
static_assert(offsetof(Session, host_start_order) == 0x178 && offsetof(OrderPackage, data) == 2);
static_assert(offsetof(Session, guest_table) == 0x188 && offsetof(Session, searches) == 0x1a0 && sizeof(Session) == 0x5a0);

// ---- what the rest of the program holds; defined in bindings.cpp ---------------------------------------
Session& session();
std::span<const KindOfGame, kKindsOfGame> kinds_of_game();
Badges badges();
struct Tables { addr local, host, guest; };       // virtual tables of the exchanges
Tables tables();
struct Handlers { addr closed, received; };       // what the original enters into Session::guest_table
Handlers original_guest_handlers();

// ---- orders ---------------------------------------------------------------------------------------------
void start_game(const Callbacks*);                // makes the exchange for one player, or goes on with the exchange a network match has already made
void end_exchange();
void make_host_exchange(uint32_t server, int32_t delay);
void make_guest_exchange(uint32_t connection);
void give_order(OrderPackage*);
bool run_step(int32_t number);                    // false: wait and ask again
int32_t forget_orders();                          // ours, for one player: those that wait would be carried out in the mission that follows. Returns their number

// ---- host -----------------------------------------------------------------------------------------------
void open_match(const LobbyEvents*, const FoundHost*, int32_t delay);
void close_match();
void send_guest_away(const Player*);
void rename_match(const char* line);
void send_to_guests(Text*);                       // the host's lobby gets it too
bool greet(uint32_t connection);
void receive_from_guest(uint32_t connection);

// ---- guest ----------------------------------------------------------------------------------------------
void prepare_guest(const SearchEvents*, const LobbyEvents*, const Callbacks*, const Player* own);
void leave_match();
void hang_up();
void search_address(const FoundHost*);
void search_network();
void show_hosts();                                // what the searches since the last call have found
void join_match(const FoundHost*, const Callbacks*);
void send_to_host(const Text*);
void receive_from_host(uint32_t connection);
void release_host_start_game_buffer();
void finish_host_receiver();                      // once at program exit, not when leaving a match
void lost_host(uint32_t connection);
} // namespace hgn::match
