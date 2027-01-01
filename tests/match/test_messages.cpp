// A computer that sends nonsense against our host and our guest. The program around them is played by this file: it has the variables that
// bindings.cpp finds in the original, and it takes the events.
#include "match/program.h"
#include "net/program.h"
#include "peer.h"
#include "runtime/internal.h"
#include "runtime/sync.h"
#include <chrono>
#include <deque>
#include <functional>
#include <gtest/gtest.h>
#include <mutex>
#include <thread>
using namespace hgn;
using namespace hgn::net::test;
using namespace std::string_literals;

namespace hgn::match { // what bindings.cpp defines for the real program
namespace {
Session* g_session;
KindOfGame* g_kinds;
Ptr<base::Image>* g_pictures;
uint32_t* g_done;
Tables g_tables;
}
Session& session() { return *g_session; }
Tables tables() { return g_tables; }
Handlers original_guest_handlers() { return {0x11, 0x12}; }
std::span<const KindOfGame, kKindsOfGame> kinds_of_game() { return std::span<const KindOfGame, kKindsOfGame>(g_kinds, kKindsOfGame); }
Badges badges() { return {std::span<const Ptr<base::Image>, kBadges>(g_pictures, kBadges), std::span<const uint32_t, kBadges>(g_done, kBadges), 2}; }
} // namespace hgn::match

namespace {
using namespace hgn::match;
constexpr uint16_t kPort = 13013;
std::mutex g_mutex;
std::deque<std::function<void()>> g_tasks;
std::vector<std::string> g_events;                // what the program was told, on its own thread

void on_joined(const Player* p) { g_events.push_back("joined " + std::string(reinterpret_cast<const char*>(p))); }
void on_left(const Player* p) { g_events.push_back("left " + std::string(reinterpret_cast<const char*>(p))); }
void on_text(const Text* t) { g_events.push_back("text " + std::string(t->data.get(), size_t(t->size)).substr(0, 5)); }
void on_start() { g_events.push_back("start"); }
void on_order(const OrderPackage* p, int32_t step) { g_events.push_back("order " + std::to_string(int(p->kind)) + " of step " + std::to_string(step)); }
void on_disconnected(uint32_t) { g_events.push_back("disconnected"); }

// Functions of the virtual tables.
void start_guest_exchange(guest::Call& c) { guest::ptr<GuestExchange>(c.r.ecx)->start(guest::ptr<Callbacks>(c.args[0])); }
void step_guest_exchange(guest::Call& c) { static int32_t previous = -1; c.r.eax = guest::ptr<GuestExchange>(c.r.ecx)->step(int32_t(c.args[0]), previous); }
void add_nothing(guest::Call&) {}
void receive_guest_exchange(guest::Call& c) { guest::ptr<GuestExchange>(c.r.ecx)->receive(c.args[0]); }
void receive_host_exchange(guest::Call& c) { guest::ptr<HostExchange>(c.r.ecx)->receive(c.args[0]); }
void start_local_exchange(guest::Call& c) { guest::ptr<LocalExchange>(c.r.ecx)->start(guest::ptr<Callbacks>(c.args[0])); }

std::function<void()> g_body;
uint32_t body(uint32_t) { g_body(); return 0; }
void on_guest(std::function<void()> f) {          // events are calls of 32-bit functions, which need such a thread
    g_body = std::move(f);
    static const addr entry = guest::stdcall_thunk<body>("test body");
    const uint32_t threads[] = {guest::create_thread(entry, 0, 0, false, nullptr)};
    ASSERT_EQ(guest::wait_objects(threads, false, 60000), 0u);
}
bool run(const std::function<bool()>& until, int ms = 2000) {
    for (const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms); std::chrono::steady_clock::now() < end;) {
        std::function<void()> task;
        { std::lock_guard lock(g_mutex); if (!g_tasks.empty()) { task = std::move(g_tasks.front()); g_tasks.pop_front(); } }
        if (task) task();
        else if (until()) return true;
        else std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return until();
}
std::string bytes(const auto& v) { return {reinterpret_cast<const char*>(&v), sizeof v}; }
std::string text(const std::string& s) { return "\3"s + bytes(int32_t(s.size())) + s; }
std::string order(int16_t kind, const std::string& content) { return bytes(kind) + bytes(int32_t(content.size())) + content; }
std::string orders(int32_t step, const std::vector<std::string>& all) {
    std::string m = "\5"s + bytes(step) + bytes(int32_t(all.size()));
    for (const std::string& o : all) m += o;
    return m;
}
std::string record(const std::string& name) {
    Player p{};
    std::memcpy(p.name, name.data(), std::min(name.size(), sizeof p));
    return bytes(p);
}
size_t count(const std::string& e) { return size_t(std::ranges::count(g_events, e)); }

class Messages : public testing::Test {
protected:
    static void SetUpTestSuite() {
        if (!g_private_network) return;
        ASSERT_TRUE(guest::init_memory());
        guest::install_signal_handlers();
        net::start_program({[](net::Loop::Task t) { std::thread(std::move(t)).detach(); },
                            [](net::Loop::Task t) { std::lock_guard lock(g_mutex); g_tasks.push_back(std::move(t)); }, [] { return false; }});
        g_session = guest::ptr<Session>(guest::alloc(sizeof(Session)));
        g_kinds = guest::ptr<KindOfGame>(guest::alloc(sizeof(KindOfGame) * kKindsOfGame));
        g_pictures = guest::ptr<Ptr<base::Image>>(guest::alloc(32));
        g_done = guest::ptr<uint32_t>(guest::alloc(32));
        const auto table = [](std::initializer_list<guest::Handler> functions) {
            const addr t = guest::alloc(16);
            uint32_t i = 0;
            for (const guest::Handler h : functions) guest::ref<addr>(t + 4 * i++) = guest::make_thunk("exchange", h, 4);
            return t;
        };
        g_tables = {table({&start_local_exchange, &add_nothing, &add_nothing, &add_nothing}), table({&add_nothing, &add_nothing, &add_nothing, &receive_host_exchange}),
                    table({&start_guest_exchange, &add_nothing, &step_guest_exchange, &receive_guest_exchange})};
        events_ = guest::ptr<LobbyEvents>(guest::alloc(sizeof(LobbyEvents)));
        *events_ = {guest::cdecl_thunk<on_joined>("joined"), guest::cdecl_thunk<on_left>("left"), guest::cdecl_thunk<on_text>("text")};
        callbacks_ = guest::ptr<Callbacks>(guest::alloc(sizeof(Callbacks)));
        *callbacks_ = {guest::cdecl_thunk<on_start>("start"), guest::cdecl_thunk<on_order>("order")};
    }
    void SetUp() override {
        if (!g_private_network) GTEST_SKIP() << kNeedsNetwork;
        g_events.clear();
        std::memset(static_cast<void*>(g_session), 0, sizeof(Session));
    }
    void as_host(const std::function<void()>& f) {
        on_guest([&] {
            FoundHost* const line = guest::ptr<FoundHost>(guest::alloc(sizeof(FoundHost)));
            open_match(events_, line, 6);
            f();
            close_match();
        });
    }
    static Peer guest_of_ours() {
        const Peer door(SOCK_STREAM), question(SOCK_DGRAM);
        EXPECT_TRUE(door.bind(0) && door.listen());
        question.send_to(kPort, "XIIIConnection|0.01|1|" + std::to_string(door.port()));
        Peer p = door.accept();
        EXPECT_EQ(p.receive(256 + 5).substr(256), "\3\0\0\0\0"s); // greeting, and a first text without content
        return p;
    }
    static bool ended(const Peer& p) { return run([&] { return p.ready(0); }) && p.receive(1) == "+end"; }

    // Our guest at a host that is a plain socket.
    void as_guest(const std::function<void(const Peer&)>& f) {
        on_guest([&] {
            const Peer host(SOCK_DGRAM);
            Peer link(SOCK_STREAM);
            ASSERT_TRUE(host.bind(0));
            auto* const search = guest::ptr<SearchEvents>(guest::alloc(sizeof(SearchEvents)));
            search->disconnected = guest::cdecl_thunk<on_disconnected>("disconnected");
            Player* const own = guest::ptr<Player>(guest::alloc(sizeof(Player)));
            prepare_guest(search, events_, callbacks_, own);
            std::jthread answer([&] {
                const std::string request = host.packet(3000);
                EXPECT_TRUE(link.connect(uint16_t(std::stoi(request.substr(request.rfind('|') + 1)))));
                link.send("XIIIConnection|0.01|ServerToClientConnect" + std::string(256 - 41, 0));
            });
            FoundHost* const line = guest::ptr<FoundHost>(guest::alloc(sizeof(FoundHost)));
            line->host = net::program().hosts.add(std::make_shared<net::Host>("", "", 0, net::Address{INADDR_LOOPBACK, host.port()}));
            join_match(line, callbacks_);
            answer.join();
            EXPECT_EQ(link.receive(38)[0], 0);    // he joins
            f(link);
            hang_up();
            end_exchange();
            link.close();
            run([] { return false; }, 20);        // the end of this connection is not an event of the next test
        });
    }
    static inline LobbyEvents* events_;
    static inline Callbacks* callbacks_;
};

TEST_F(Messages, HostEndsATextWithAnImpossibleLength) {
    as_host([] {
        for (const int32_t length : {-1, 0x7fffffff, int32_t(kLongestText) + 1}) {
            const Peer guest = guest_of_ours();
            guest.send("\3"s + bytes(length) + "6 1 2");
            EXPECT_TRUE(ended(guest)) << length;
        }
        EXPECT_TRUE(g_events.empty());
    });
}
TEST_F(Messages, HostLeavesOutBadTextsAndGoesOn) {
    as_host([] {
        const Peer guest = guest_of_ours();
        guest.send(text("2 0 LEVEL\0"s) + text("4 0 9999") + text("7 8 9\0\0\0\0"s) + "\0"s + record("ALICE"));
        EXPECT_TRUE(run([] { return !g_events.empty(); }));
        EXPECT_EQ(g_events, std::vector<std::string>{"joined ALICE"});
    });
}
TEST_F(Messages, HostIsNotStoppedByAMessageForGuests) { // the original waits for ever
    as_host([] {
        const Peer guest = guest_of_ours();
        guest.send("\4"s + bytes(6));
        EXPECT_TRUE(ended(guest));
    });
}
TEST_F(Messages, RecordsWithoutAnEndStayShort) {
    as_host([] {
        const Peer guest = guest_of_ours();
        guest.send("\0"s + record(std::string(37, 'A')) + "\1"s + record(std::string(37, 'A')));
        EXPECT_TRUE(run([] { return g_events.size() == 2; }));
        for (const std::string& e : g_events) EXPECT_LE(e.size(), 7 + sizeof(Player) + 3) << e;
    });
}
TEST_F(Messages, HostSendsAGuestWithAFormatForANameAway) {
    as_host([] {
        const Peer guest = guest_of_ours();
        guest.send("\0"s + record("%s%n"));
        EXPECT_TRUE(ended(guest));
        EXPECT_TRUE(g_events.empty());
    });
}
TEST_F(Messages, HostHasRoomForThreeGuests) {
    as_host([] {
        std::vector<Peer> guests;
        for (int i = 0; i < 4; ++i) guests.push_back(guest_of_ours());
        for (const Peer& g : guests) { g.send("\0"s + record("GUEST")); run([] { return false; }, 50); }
        EXPECT_EQ(count("joined GUEST"), 3u);
        guests[3].receive(3 * 38);
        EXPECT_EQ(guests[3].receive(1), "+end");
    });
}
TEST_F(Messages, HostLeavesOutBadOrders) {
    as_host([] {
        auto* const x = static_cast<HostExchange*>(session().exchange.get());
        x->start(callbacks_);
        x->player_count = 1;                      // the guest's orders make the step complete
        const Peer guest = guest_of_ours();
        guest.send(orders(7, {order(0x39, bytes(1234567)), order(0, "S 2 no end"), order(5, std::string(14, 'x')), order(0, "S 2 hello\0"s)}));
        run([&] { return guest.ready(0); });
        const std::string expected = orders(7, {order(0, ""), order(0, ""), order(5, std::string(14, 'x')), order(0, "S 2 hello\0"s)});
        EXPECT_EQ(guest.receive(expected.size()), expected);
    });
}
TEST_F(Messages, HostOrderIsInitializedBeforeReadingAndReleasedOnlyAtExit) {
    Session& state = session();
    state.host_receiver_flags = 0x80;
    OrderPackage& order = state.host_start_order;
    order.size = 12;
    receive_from_host(0);                         // even if the connection has already gone
    EXPECT_EQ(int32_t(order.size), 0);
    EXPECT_EQ(state.host_receiver_flags, 0x81);
    const addr buffer = guest::alloc(12);
    order = {logic::OrderKind::Data, {buffer}, 12};
    receive_from_host(0);
    make_guest_exchange(0);
    end_exchange();
    EXPECT_FALSE(guest::is_released(buffer));
    finish_host_receiver();
    EXPECT_TRUE(guest::is_released(buffer));
    EXPECT_EQ(addr(order.data.value), buffer);
    EXPECT_EQ(int32_t(order.size), 12);
    EXPECT_EQ(state.host_receiver_flags, 0x81);
}
TEST_F(Messages, GuestEndsATextWithAnImpossibleLength) {
    as_guest([](const Peer& host) {
        host.send("\3"s + bytes(0x7fffffff));
        EXPECT_TRUE(run([] { return count("disconnected") == 1; }));
        EXPECT_EQ(g_events.size(), 1u);
    });
}
TEST_F(Messages, GuestLeavesOutBadTextsAndGoesOn) {
    as_guest([](const Peer& host) {
        host.send(text("3 9 NAME\0"s) + text("2 77 LEVEL\0"s) + text("4 0 5000 ") + text("1 2 5 " + std::string(500, 'x') + '\0') + text("3 1 BOB\0"s));
        EXPECT_TRUE(run([] { return !g_events.empty(); }));
        EXPECT_EQ(g_events, std::vector<std::string>{"text 3 1 B"});
    });
}
TEST_F(Messages, GuestLeavesOutBadOrders) {
    as_guest([](const Peer& host) {
        host.send("\4"s + bytes(2) + orders(0, {order(0x39, bytes(1234567)), order(0, "S 2 no end"), order(5, std::string(14, 'x')), order(0, "S 2 hello\0"s)}) + text("3 1 BOB\0"s));
        EXPECT_TRUE(run([] { return count("text 3 1 B") == 1; }));
        EXPECT_TRUE(run_step(2));
        EXPECT_EQ(g_events, (std::vector<std::string>{"start", "text 3 1 B", "order 5 of step 0", "order 0 of step 0"}));
    });
}
TEST_F(Messages, GuestEndsAnOrderWithAnImpossibleLength) {
    for (const int32_t length : {-1, 0x40000000, kLongestOrder + 1}) {
        g_events.clear();
        as_guest([&](const Peer& host) {
            host.send("\4"s + bytes(2) + "\5"s + bytes(0) + bytes(1) + bytes(int16_t(5)) + bytes(length));
            EXPECT_TRUE(run([] { return count("disconnected") == 1; })) << length;
        });
    }
}
TEST_F(Messages, WaitingOrdersAreForgottenForOnePlayerOnly) {
    on_guest([] {
        end_exchange();
        start_game(callbacks_);
        g_events.clear();
        auto* const x = static_cast<LocalExchange*>(session().exchange.get());
        const auto package = [] {
            auto* const p = guest::ptr<OrderPackage>(guest::alloc(sizeof(OrderPackage)));
            p->kind = logic::OrderKind(5);
            p->data.value = guest::alloc(8);
            p->size = 8;
            return p;
        };
        OrderPackage* const waiting = package();
        const addr content = waiting->data.value;
        x->add(waiting);
        x->add(package());
        EXPECT_EQ(forget_orders(), 2);
        EXPECT_TRUE(guest::is_released(guest::to_guest(waiting)) && guest::is_released(content));
        EXPECT_TRUE(x->step(1));
        EXPECT_TRUE(g_events.empty());
        x->add(package());                        // those that come later are carried out
        EXPECT_TRUE(x->step(2));
        EXPECT_EQ(g_events.size(), 1u);
        EXPECT_EQ(forget_orders(), 0);
        end_exchange();
        make_host_exchange(0, 2);
        EXPECT_EQ(forget_orders(), 0);            // a match
        end_exchange();
    });
}
TEST_F(Messages, AnOldHostCannotDisturbTheNextGame) { // the original takes the exchange of a mission for that of the match
    as_guest([](const Peer& host) {
        hang_up();
        end_exchange();
        start_game(callbacks_);                   // a mission
        const std::string before(reinterpret_cast<const char*>(session().exchange.get()), sizeof(LocalExchange));
        host.send("\4"s + bytes(2) + orders(0, {order(0, "")}) + text("3 1 BOB\0"s));
        EXPECT_TRUE(run([] { return count("disconnected") == 1; }));
        EXPECT_EQ(std::string(reinterpret_cast<const char*>(session().exchange.get()), sizeof(LocalExchange)), before);
        EXPECT_EQ(count("start"), 1u);
    });
}
} // namespace
