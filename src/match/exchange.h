#pragma once
// The exchange of orders. Every computer runs the whole simulation, and only orders travel. The orders given in step n are carried out in
// step n + delay on all computers. Each guest sends his orders of a step to the host; when the host has those of all players, it sends
// them to everybody as the orders of this step. A computer that has not got them yet does not run the step.
#include "logic/orders.h"

namespace hgn::match {
using logic::OrderPackage;
using port::addr;
using port::Ptr;

#pragma pack(push, 1)
struct Entry {
    Ptr<OrderPackage> order;                      // none: the player had nothing to do in this step
    bool own;                                     // given on this computer
    Ptr<Entry> next;
};
struct Step {                                     // the orders of one step
    int32_t number;
    Ptr<Entry> first, last;
    int32_t count, bytes;                         // bytes: of all orders in a message
    int32_t players;                              // how many have sent theirs
    Ptr<Step> next;
};
struct Steps {
    Ptr<Step> first, last, current;

    Step* find_or_add(int32_t number);            // a new one comes last
    void select(int32_t number) { current = {guest::to_guest(find_or_add(number))}; }
    void add(Entry*);                             // to the current one, which then owns it
    void player_done() { ++current->players; }
    Step* complete(int32_t players) const { return first && first->players >= players ? first.get() : nullptr; }
    void drop_first();
};
struct Player {                                   // also a message: joined, left
    char name[14], address[15];                   // an address of 15 characters ends in the port
    uint32_t port;
    uint32_t connection;                          // a number of src/net, on the computer that made the record

    bool operator==(const Player& other) const { return std::memcmp(this, &other, sizeof other) == 0; }
};
struct Callbacks { addr start, order; };          // void (), void (OrderPackage*, int step)

struct Exchange {                                 // HCommsBase
    enum Slot : uint32_t { kStart, kAdd, kStep, kReceive };
    addr table;
    Callbacks callbacks;
    bool running;

    void start(const Callbacks* c) { port::virtual_call<void>(this, kStart, c); }
    void add(OrderPackage* p) { port::virtual_call<void>(this, kAdd, p); }  // takes the package
    bool step(int32_t n) { return port::virtual_call<bool>(this, kStep, n); } // carries out what is due. False: the orders are missing, wait
    void receive(uint32_t connection) { port::virtual_call<void>(this, kReceive, connection); }

    void init(addr virtual_table);                // the constructor of the original: some members stay unset
    void begin(const Callbacks&);
protected:
    void carry_out(const Entry*, int32_t number);
};

struct LocalExchange : Exchange {                 // HSinglePlayerComms: orders are carried out in the step in which they are given
    Ptr<Entry> first, last;

    LocalExchange* init(addr virtual_table);
    void start(const Callbacks* c) { begin(*c); }
    void add(OrderPackage*);
    bool step(int32_t number);
    int32_t forget();                             // ours: drops the orders that wait and returns their number
};
struct HostExchange : Exchange {                  // HServerComms
    static constexpr int32_t kPlayers = 4;
    uint32_t server;
    Ptr<Entry> first, last;                       // own orders of the running step
    uint32_t unused;
    Steps incoming;                               // not everybody has sent his orders yet
    Player players[kPlayers];                     // the first is the host and stays empty
    int32_t player_count;
    Ptr<uint8_t> buffer;
    uint32_t capacity;
    Steps ready;                                  // sent, not yet carried out
    int32_t delay, last_received, delay_after_leaving;

    HostExchange* init(addr virtual_table, uint32_t server, int32_t delay);
    bool add_player(const Player&);               // false: there is no room
    void remove_player(const Player&);
    void start(const Callbacks*);
    void add(OrderPackage*);
    bool step(int32_t number, int32_t& previous);
    void receive(uint32_t connection);

    void send_own(int32_t number);
    void send_complete();                         // the oldest step, when all players have sent their orders
    bool carry_out_due(int32_t number);
};
struct GuestExchange : Exchange {                 // HClientComms
    uint32_t connection;
    Ptr<Entry> first, last;                       // own orders of the running step
    int32_t bytes, count;
    Ptr<uint8_t> buffer;
    uint32_t capacity;
    int32_t delay, last_received;
    Steps ready;                                  // from the host, not yet carried out

    GuestExchange* init(addr virtual_table, uint32_t connection);
    void set_delay(int32_t d) { delay = d; }
    void start(const Callbacks*);
    void add(OrderPackage*);
    bool step(int32_t number, int32_t& previous);
    void receive(uint32_t connection);

    void send_own(int32_t number);
    bool carry_out_due(int32_t number);
};
#pragma pack(pop)
template <class T, class... A> T* new_exchange(A... args);      // LocalExchange, HostExchange or GuestExchange, with the parameters of init()
static_assert(sizeof(Entry) == 9 && sizeof(Step) == 0x1c && sizeof(Steps) == 0xc && sizeof(Player) == 0x25 && offsetof(Player, port) == 0x1d);
static_assert(sizeof(Exchange) == 0xd && sizeof(LocalExchange) == 0x15 && sizeof(HostExchange) == 0xe1 && sizeof(GuestExchange) == 0x3d);
static_assert(offsetof(HostExchange, incoming) == 0x1d && offsetof(HostExchange, players) == 0x29 && offsetof(HostExchange, player_count) == 0xbd);
static_assert(offsetof(HostExchange, ready) == 0xc9 && offsetof(HostExchange, delay) == 0xd5 && offsetof(GuestExchange, ready) == 0x31 && offsetof(GuestExchange, delay) == 0x29);
} // namespace hgn::match
