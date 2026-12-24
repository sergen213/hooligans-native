// The user's own XIIIConnection.dll (HGN_GAME_DIR) and our code side by side: the same calls through the same 26 functions, the same
// partner, and everything that can be seen of them must be equal. Then they play with each other.
#include "net/bindings.h"
#include "peer.h"
#include "runtime/internal.h"
#include "runtime/sync.h"
#include "win32/host.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <deque>
#include <functional>
#include <gtest/gtest.h>
#include <map>
#include <mutex>
#include <random>
#include <thread>
using namespace hgn;
using namespace hgn::net::test;
using guest::addr;

namespace {
constexpr uint16_t kFirst = 13013, kLast = 13031;
const std::map<std::string, addr> kFunctions = {
    {"CloseConnection", 0x10001760}, {"CloseNetwork", 0x10001af0}, {"CreateServer", 0x10002280}, {"CreateServerEx", 0x100024c0}, {"DestroyServer", 0x10002500},
    {"GetHostAddress", 0x10001a70}, {"GetHostInfo", 0x10001a10}, {"GetHostName", 0x100019d0}, {"GetHostPing", 0x10001a50}, {"GetHostPort", 0x10001ac0},
    {"GetLocalAddress", 0x10001390}, {"GetLocalPort", 0x10001430}, {"GetRemoteAddress", 0x10001310}, {"GetRemotePort", 0x10001360}, {"GetServerInfo", 0x10002720},
    {"GetServerName", 0x100026e0}, {"MultiCast", 0x10002610}, {"NetworkCount", 0x10001900}, {"OpenConnection", 0x10001510}, {"OpenNetwork", 0x100017f0},
    {"Read", 0x100014b0}, {"ReadNetwork", 0x10001950}, {"RefreshNetwork", 0x100018c0}, {"SetServerInfo", 0x100026a0}, {"SetServerName", 0x10002660}, {"Write", 0x10001480}};

// ---- the game around the library: a window and its messages ------------------------------------------------
class NoHost final : public win32::Host {
    void present(const win32::Frame&) override {}
    void set_cursor(uint32_t) override {}
    void warp_mouse(int, int) override {}
    int message_box(std::string_view, std::string_view, uint32_t) override { return 1; }
} g_host;
std::mutex g_mutex;
std::deque<std::function<void()>> g_tasks;
void post(std::function<void()> task) { std::lock_guard lock(g_mutex); g_tasks.push_back(std::move(task)); }
uint32_t user32(const char* name, std::initializer_list<uint32_t> args) { return guest::call(guest::find_export("user32", name), args); }
uint32_t window_procedure(uint32_t, uint32_t, uint32_t, uint32_t) { return 1; }
uint32_t no_debug() { return 0; }

struct Library {
    std::string name;
    std::map<std::string, addr> at;
    std::map<std::string, int> calls;
    uint32_t operator()(const std::string& function, std::initializer_list<uint32_t> args) { ++calls[function]; return guest::call(at.at(function), args); }
    bool truth(const std::string& function, std::initializer_list<uint32_t> args) { return uint8_t((*this)(function, args)); }
} g_original{"original", {}, {}}, g_ours{"ours", {}, {}};

std::function<void()> g_body;
uint32_t body(uint32_t) { g_body(); return 0; }
void on_guest(std::function<void()> f) {
    g_body = std::move(f);
    static const addr entry = guest::stdcall_thunk<body>("test body");
    const uint32_t threads[] = {guest::create_thread(entry, 0, 0, false, nullptr)};
    ASSERT_EQ(guest::wait_objects(threads, false, 120000), 0u);
}
void pump() {
    static const addr message = guest::alloc(28);
    while (user32("PeekMessageA", {message, 0, 0, 0, 1})) user32("DispatchMessageA", {message});
    for (;;) {
        std::function<void()> task;
        { std::lock_guard lock(g_mutex); if (g_tasks.empty()) break; task = std::move(g_tasks.front()); g_tasks.pop_front(); }
        task();
    }
}
bool wait_for(const std::function<bool()>& until, int ms = 3000) {
    for (const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms); std::chrono::steady_clock::now() < end;) {
        pump();
        if (until()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return false;
}

// Guest memory for one argument.
struct Text {
    addr at;
    explicit Text(std::string_view s = {}) : at(guest::alloc(1024)) { std::memcpy(guest::ptr(at), s.data(), s.size()); }
    ~Text() { guest::free(at); }
    std::string text() const { return guest::ptr<char>(at); }
    std::string bytes(size_t n) const { return {guest::ptr<char>(at), n}; }
    uint32_t number() const { return guest::ref<uint32_t>(at); }
};

// ---- what the program does when something happens; up to four of them at a time ----------------------------
struct Player {
    std::function<bool(uint32_t)> joined;         // on the thread of the library
    std::function<void(uint32_t)> received, closed;
    addr server_table = 0, table = 0;
};
std::array<Player, 4> g_players;
template <int N> uint32_t on_joined(uint32_t c) { return g_players[N].joined(c); }
template <int N> void on_received(uint32_t c) { g_players[N].received(c); }
template <int N> void on_closed(uint32_t c) { g_players[N].closed(c); }
template <int N> void make_tables() {
    Player& p = g_players[N];
    p.server_table = guest::alloc(4);
    p.table = guest::alloc(12);
    guest::ref<addr>(p.server_table) = guest::cdecl_thunk<on_joined<N>>("joined");
    guest::ref<addr>(p.table + 4) = guest::cdecl_thunk<on_closed<N>>("closed");
    guest::ref<addr>(p.table + 8) = guest::cdecl_thunk<on_received<N>>("received");
}
void silent(Player& p) { p.joined = [](uint32_t) { return true; }; p.received = p.closed = [](uint32_t) {}; }

class Original : public testing::Test {
protected:
    static void SetUpTestSuite() {
        const char* dir = std::getenv("HGN_GAME_DIR");
        if (!g_private_network || !dir || !*dir) return;
        ASSERT_TRUE(guest::init_memory());
        guest::install_signal_handlers();
        win32::Options options;
        options.game_dir = dir;
        win32::install(options, g_host);
        guest::export_symbol("xiiigame", "?GetDebugMode@@YA?AW4tDebugMode@@XZ", guest::cdecl_thunk<no_debug>("GetDebugMode"));
        net::provide_exports(&post);
        std::string error;
        const auto module = guest::load_module(std::filesystem::path(dir) / "XIIIConnection.dll", true, error);
        ASSERT_TRUE(module) << error;
        for (const auto& [name, at] : kFunctions) {
            g_original.at[name] = guest::module_export(*module, name);
            g_ours.at[name] = guest::find_export("xiiiconnection", name);
            ASSERT_EQ(g_original.at[name], module->base + (at - module->preferred)) << name;
            ASSERT_NE(g_ours.at[name], 0u) << name;
        }
        make_tables<0>(); make_tables<1>(); make_tables<2>(); make_tables<3>();
        loaded_ = true;
        entry_ = module->entry; base_ = module->base;
    }
    void SetUp() override {
        if (!g_private_network) GTEST_SKIP() << kNeedsNetwork;
        if (!loaded_) GTEST_SKIP() << "HGN_GAME_DIR is not set";
        for (Player& p : g_players) silent(p);
    }
    // One thread is the game's own for the whole test, because it owns the window.
    void play(std::function<void()> f) {
        on_guest([f = std::move(f)] {
            static bool window = false;
            ASSERT_FALSE(std::exchange(window, true)) << "one test for each process: start them with ctest";
            const Text name("test"), window_class;
            guest::ref<addr>(window_class.at + 4) = guest::stdcall_thunk<window_procedure>("window procedure");
            guest::ref<addr>(window_class.at + 36) = name.at;
            user32("RegisterClassA", {window_class.at});
            ASSERT_NE(user32("CreateWindowExA", {0, name.at, name.at, 0, 0, 0, 800, 600, 0, 0, 0, 0}), 0u);
            guest::call(entry_, {base_, 1, 1});
            f();
        });
    }
    // Plays the same scene with both and compares what was seen. The counts go to HGN_PORT_REPORT in the form of the check mode.
    void compare(const std::function<std::vector<std::string>(Library&)>& scene) {
        play([&] {
            const auto original = scene(g_original), ours = scene(g_ours);
            EXPECT_EQ(original, ours);
            EXPECT_EQ(g_original.calls, g_ours.calls);
            const char* path = std::getenv("HGN_PORT_REPORT");
            std::FILE* f = path ? std::fopen(path, "a") : nullptr;
            if (!f) return;
            for (const auto& [name, n] : g_original.calls)
                std::fprintf(f, "xiiiconnection %08x %s library=0 calls=%d compared=%d different=%d %s\n", kFunctions.at(name), name.c_str(), n, original == ours ? n : 0, original != ours,
                             testing::UnitTest::GetInstance()->current_test_info()->name());
            std::fclose(f);
        });
    }
    static inline bool loaded_ = false;
    static inline addr entry_ = 0, base_ = 0;
};

using Seen = std::vector<std::string>;
std::string yes(bool v) { return v ? "yes" : "no"; }
std::string row(std::initializer_list<std::string> parts) { // braces: the parts are made from left to right
    std::string all;
    for (const std::string& p : parts) all += p;
    return all;
}

// ---- the host ----------------------------------------------------------------------------------------------
Seen host_scene(Library& lib) {
    Seen seen, greeted;                           // greeted: on the library's thread
    const auto see = [&](std::string s) { seen.push_back(std::move(s)); };
    const auto count = [&](const std::string& s) { return std::ranges::count(seen, s); };
    std::mutex mutex;
    std::atomic<int> guests{0};
    std::vector<uint32_t> connections;
    bool welcome = true;
    Player& p = g_players[0];
    const Text hello("\3hello"), buffer;
    p.joined = [&](uint32_t c) {
        {
            std::lock_guard lock(mutex);
            connections.push_back(c);
            greeted.push_back(row({"greeted ", yes(lib.truth("Write", {c, hello.at, 6}))}));
        }
        ++guests;
        return welcome;
    };
    p.received = [&](uint32_t c) { see(row({"message ", yes(lib.truth("Read", {c, buffer.at, 8})), " ", buffer.bytes(8)})); };
    p.closed = [&](uint32_t c) {
        see(row({"closed ", std::to_string(std::ranges::find(connections, c) - connections.begin())}));
        lib("CloseConnection", {c});
    };

    const Text name("Al's game"), info("mplevel2 Last Man 1/4"), number, out;
    const uint32_t server = lib("CreateServerEx", {name.at, info.at, p.server_table, p.table, 0});
    see(row({"server ", yes(server != 0)}));
    const Peer question(SOCK_DGRAM);
    const auto ask = [&](const std::string& text) { question.send_to(kFirst, text); see(row({text, " -> ", question.packet(600)})); };
    ask("XIIIConnection|0.01|0");
    ask("something|else|0");                      // it looks at neither name nor version
    ask("XIIIConnection|0.01|abc");
    ask("||XIIIConnection|0.01||0||");
    ask("XIIIConnection|0.01|2|5");
    ask("XIIIConnection|0.01|-1");
    for (const char* f : {"GetServerName", "GetServerInfo"}) { see(row({yes(lib.truth(f, {server, out.at})), out.text()})); see(yes(lib.truth(f, {server, 0}))); }
    const Text other("Betty"), empty("");
    see(row({yes(lib.truth("SetServerName", {server, other.at})), yes(lib.truth("SetServerName", {server, 0}))}));
    see(row({yes(lib.truth("SetServerInfo", {server, empty.at})), yes(lib.truth("SetServerInfo", {server, 0}))}));
    ask("XIIIConnection|0.01|0");

    const auto join = [&] {
        const Peer door(SOCK_STREAM);
        EXPECT_TRUE(door.bind(0) && door.listen());
        const int before = guests;
        question.send_to(kFirst, "XIIIConnection|0.01|1|" + std::to_string(door.port()));
        Peer guest = door.accept();
        see(std::string(guest.receive(256).c_str()));
        see(row({"first message ", guest.receive(6)}));
        EXPECT_TRUE(wait_for([&] { return guests > before; }));
        const uint32_t c = connections.back();
        see(row({yes(lib.truth("GetRemotePort", {c, number.at})), yes(number.number() == door.port()), yes(lib.truth("GetRemotePort", {c, 0}))}));
        see(row({yes(lib.truth("GetRemoteAddress", {c, out.at})), out.text(), yes(lib.truth("GetRemoteAddress", {c, 0}))}));
        see(row({yes(lib.truth("GetLocalAddress", {c, out.at})), out.text(), yes(lib.truth("GetLocalAddress", {c, 0}))}));
        see(row({yes(lib.truth("GetLocalPort", {c, number.at})), yes(number.number() != 0), yes(lib.truth("GetLocalPort", {c, 0}))}));
        return guest;
    };
    Peer first = join(), second = join();
    const Text all(std::string_view("to\0all", 6));
    lib("MultiCast", {server, all.at, 6});
    see(row({"first got ", first.receive(6)}));
    see(row({"second got ", second.receive(6)}));
    see(row({"alone ", yes(lib.truth("Write", {connections[1], all.at, 2})), second.receive(2)}));
    first.send("message1message2message3");       // one event for each, although they came together
    EXPECT_TRUE(wait_for([&] { return count("message yes message3"); }));
    second.send("late");
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    second.send("rest");
    EXPECT_TRUE(wait_for([&] { return count("message yes laterest"); }));

    lib("CloseConnection", {connections[0]});     // the host sends a guest away
    see(row({"sent away ", first.receive(1)}));
    first.send("goodbye!");                       // still arrives
    EXPECT_TRUE(wait_for([&] { return count("message yes goodbye!"); }));
    first.close();
    EXPECT_TRUE(wait_for([&] { return count("closed 0"); }));
    see(row({"after the end ", yes(lib.truth("Write", {connections[0], all.at, 2})), yes(lib.truth("Read", {connections[0], buffer.at, 1}))}));
    second.reset();                               // a crash
    EXPECT_TRUE(wait_for([&] { return count("closed 1"); }));
    lib("MultiCast", {server, all.at, 6});        // to nobody

    welcome = false;
    Peer unwelcome = join();
    see(row({"unwelcome ", unwelcome.receive(1)}));
    welcome = true;
    question.send_to(kFirst, "XIIIConnection|0.01|1|1"); // nobody listens there
    ask("XIIIConnection|0.01|0");
    Peer last = join();
    lib("DestroyServer", {server});
    see(row({"host gone ", last.receive(1)}));
    unwelcome.close();
    last.close();
    EXPECT_TRUE(wait_for([&] { return count("closed 2") + count("closed 3") == 2; }));
    see(row({"port free ", yes(Peer(SOCK_DGRAM).bind(kFirst, true))}));
    see(row({"no connection ", yes(lib.truth("Read", {0, buffer.at, 1})), yes(lib.truth("Write", {0, buffer.at, 1}))}));

    const uint32_t plain = lib("CreateServer", {p.server_table, p.table, 13500}); // a port of its own choice, no name
    question.send_to(13500, "XIIIConnection|0.01|0");
    see(question.packet());
    see(row({"same port again ", yes(lib("CreateServer", {p.server_table, p.table, 13500}) != 0)}));
    lib("DestroyServer", {plain});
    seen.insert(seen.end(), greeted.begin(), greeted.end());
    return seen;
}
TEST_F(Original, Host) { compare(host_scene); }

// ---- the guest ---------------------------------------------------------------------------------------------
Seen guest_scene(Library& lib) {
    Seen seen;
    Player& p = g_players[1];
    const Text out, number, address("127.0.0.1"), network, buffer;
    int closed = 0;
    p.received = [&](uint32_t c) { seen.push_back(row({"message ", yes(lib.truth("Read", {c, buffer.at, 8})), " ", buffer.bytes(8)})); };
    p.closed = [&](uint32_t c) { ++closed; seen.push_back(row({"closed, writing ", yes(lib.truth("Write", {c, buffer.at, 1}))})); };

    Peer host(SOCK_DGRAM);
    EXPECT_TRUE(host.bind(0));
    sockaddr_in asker{};
    const auto answer = [&](std::string s) { s.resize(256); host.send_to(asker, s); };
    guest::ref<uint32_t>(network.at) = lib("OpenNetwork", {2, 0, address.at, host.port()});
    seen.push_back(row({"question ", host.packet(1000, &asker)}));
    seen.push_back(row({"nobody yet ", std::to_string(lib("NetworkCount", {network.number()})), yes(lib.truth("ReadNetwork", {network.number(), number.at}))}));
    answer("XIIIConnection|0.01|2~SMALL BRAWL~0~1|BULCH");
    answer("something|else| ~A LEVEL WITH A LONG NAME~3~4|THIRTEEN CHAR");
    answer("||XIIIConnection|0.01||9~X~2~3||Y||");
    EXPECT_TRUE(wait_for([&] { return lib("NetworkCount", {network.number()}) >= 3; }));
    lib.calls["NetworkCount"] = 1;                // how often depends on the time
    std::vector<uint32_t> hosts;
    while (lib.truth("ReadNetwork", {network.number(), number.at})) {
        const uint32_t h = number.number();
        hosts.push_back(h);
        std::string line;
        for (const char* f : {"GetHostName", "GetHostInfo", "GetHostAddress"}) line += row({lib.truth(f, {h, out.at}) ? out.text() : "failed", yes(lib.truth(f, {h, 0})), " | "});
        line += row({"port ", yes(lib.truth("GetHostPort", {h, number.at}) && number.number() == host.port()), yes(lib.truth("GetHostPort", {h, 0}))});
        const bool ping = lib.truth("GetHostPing", {h, number.at});
        // When the answer is there before the original looks for the first time, its ping is -200.
        line += row({" ping ", yes(ping && int32_t(number.number()) >= -200 && int32_t(number.number()) < 100), yes(lib.truth("GetHostPing", {h, 0}))});
        seen.push_back(line);
    }
    seen.push_back(row({"taken ", std::to_string(lib("NetworkCount", {network.number()}))}));
    lib("RefreshNetwork", {network.at});
    seen.push_back(row({"again ", host.packet(), yes(network.number() != 0)}));
    seen.push_back(row({"closing ", yes(lib.truth("CloseNetwork", {network.at})), std::to_string(network.number())}));

    const auto connect = [&](const std::string& first_bytes) {
        Peer link(SOCK_STREAM);
        std::string request;
        uint16_t port = 0;
        std::jthread other([&] {
            request = host.packet(3000);
            const size_t bar = request.rfind('|');
            port = uint16_t(std::stoi(request.substr(bar + 1)));
            request.resize(bar);
            std::string greeting = "XIIIConnection|0.01|ServerToClientConnect";
            greeting.resize(256);
            EXPECT_TRUE(link.connect(port));
            link.send(greeting + first_bytes);
        });
        const uint32_t c = lib("OpenConnection", {hosts.at(0), p.table});
        other.join();
        seen.push_back(row({"request ", request, " connected ", yes(c != 0)}));
        seen.push_back(row({"local ", yes(lib.truth("GetLocalPort", {c, number.at}) && number.number() == port), yes(lib.truth("GetLocalAddress", {c, out.at})), out.text()}));
        seen.push_back(row({"remote ", yes(lib.truth("GetRemotePort", {c, number.at}) && number.number() == link.port()), yes(lib.truth("GetRemoteAddress", {c, out.at})), out.text()}));
        return std::pair(c, std::move(link));
    };
    {
        auto [c, link] = connect("together");     // the first message comes with the greeting
        EXPECT_TRUE(wait_for([&] { return seen.back() == "message yes together"; }));
        const Text order("orders");
        seen.push_back(row({"write ", yes(lib.truth("Write", {c, order.at, 6})), link.receive(6)}));
        lib("CloseConnection", {c});              // the guest leaves
        seen.push_back(row({"left ", link.receive(1)}));
        link.close();
        EXPECT_TRUE(wait_for([&] { return closed == 1; }));
    }
    {
        auto [c, link] = connect("");             // the host ends the game with a last message
        link.send("the end.");
        link.close();
        EXPECT_TRUE(wait_for([&] { return closed == 2; }));
    }
    {
        auto [c, link] = connect("");             // the host crashes
        link.reset();
        EXPECT_TRUE(wait_for([&] { return closed == 3; }));
    }
    return seen;
}
TEST_F(Original, Guest) { compare(guest_scene); }

// ---- the search --------------------------------------------------------------------------------------------
Seen search_scene(Library& lib) {
    Seen seen;
    const Text network, buffer, nonsense("not an address"), number, name;
    {
        std::vector<Peer> ports;
        for (uint16_t port = kFirst; port <= kLast; ++port) EXPECT_TRUE(ports.emplace_back(SOCK_DGRAM).bind(port, true));
        guest::ref<uint32_t>(network.at) = lib("OpenNetwork", {2, 0, 0, 0});
        for (const Peer& p : ports) seen.push_back(row({p.packet(), ", then ", p.packet(0)}));
        lib("CloseNetwork", {network.at});
        guest::ref<uint32_t>(network.at) = lib("OpenNetwork", {2, 0, nonsense.at, kFirst});
        seen.push_back(row({"nonsense ", yes(network.number() != 0)}));
        ports[0].packet(300);                     // Windows sends nothing (no permission to broadcast), our layer for the original does here
        seen.push_back(row({"other kind ", yes(lib("OpenNetwork", {1, 1, 0, 0}) != 0), ports[0].packet(300)}));
    }
    // A full list: games on all ports a search asks, from both libraries in turn. There is no place for one more.
    std::vector<std::pair<Library*, uint32_t>> servers;
    for (int i = 0; i < 20; ++i) {
        const Text n("1~GAME " + std::to_string(i) + "~0~1"), info("info");
        Library* const host = i % 2 ? &g_ours : &g_original;
        const uint32_t s = guest::call(host->at["CreateServer"], {g_players[2].server_table, g_players[2].table, 0});
        if (s) { guest::call(host->at["SetServerName"], {s, n.at}); guest::call(host->at["SetServerInfo"], {s, info.at}); servers.emplace_back(host, s); }
    }
    seen.push_back(row({"servers ", std::to_string(servers.size())}));
    guest::ref<uint32_t>(network.at) = lib("OpenNetwork", {2, 0, 0, 0});
    EXPECT_TRUE(wait_for([&] { return lib("NetworkCount", {network.number()}) >= 19; }));
    lib.calls["NetworkCount"] = 1;                // how often depends on the time
    Seen found;
    while (lib.truth("ReadNetwork", {network.number(), number.at})) {
        const uint32_t h = number.number();
        lib("GetHostName", {h, name.at});
        lib("GetHostPort", {h, number.at});
        found.push_back(name.text() + " at " + std::to_string(number.number()));
    }
    std::ranges::sort(found);
    seen.insert(seen.end(), found.begin(), found.end());
    for (const auto& [host, s] : servers) guest::call(host->at["DestroyServer"], {s});
    return seen;
}
TEST_F(Original, SearchAndFullList) { compare(search_scene); }

// ---- playing with each other -------------------------------------------------------------------------------
// The guest sends orders of random size, the host sends each back to everybody, read as the program does it: ask until it is there.
void match(Library& host_side, Library& guest_side) {
    SCOPED_TRACE("host " + host_side.name + ", guest " + guest_side.name);
    constexpr int kMessages = 400;
    std::mt19937 random(7);
    const auto message = [&] {
        std::string m(4 + random() % 6000, 0);
        for (char& c : m) c = char(random());
        const uint32_t n = uint32_t(m.size() - 4);
        std::memcpy(m.data(), &n, 4);
        return m;
    };
    const Text length;
    const auto read_message = [&](Library& lib, uint32_t c) {
        if (!lib.truth("Read", {c, length.at, 4})) return std::string();
        std::string m = length.bytes(4);
        const uint32_t n = length.number();
        const addr data = guest::alloc(n + 1);
        while (n && !lib.truth("Read", {c, data, n})) {}
        m.append(guest::ptr<char>(data), n);
        guest::free(data);
        return m;
    };
    const auto send = [](Library& lib, const char* function, uint32_t to, const std::string& m) {
        const addr data = guest::alloc(m.size());
        std::memcpy(guest::ptr(data), m.data(), m.size());
        lib(function, {to, data, uint32_t(m.size())});
        guest::free(data);
    };
    Player &h = g_players[2], &g = g_players[3];
    std::string sent, at_host, back;
    uint32_t server = 0;
    std::atomic<uint32_t> guest_at_host{0};
    int host_closed = 0, guest_closed = 0;
    h.joined = [&](uint32_t c) { guest_at_host = c; return true; };
    h.received = [&](uint32_t c) { const std::string m = read_message(host_side, c); at_host += m; send(host_side, "MultiCast", server, m); };
    h.closed = [&](uint32_t) { ++host_closed; };
    g.received = [&](uint32_t c) { back += read_message(guest_side, c); };
    g.closed = [&](uint32_t) { ++guest_closed; };
    const Text name("1~LEVEL~0~1"), info("Info"), address("127.0.0.1"), number;

    for (const bool guest_leaves : {true, false}) {
        sent = at_host = back = {};
        host_closed = guest_closed = 0;
        server = host_side("CreateServerEx", {name.at, info.at, h.server_table, h.table, 0});
        ASSERT_NE(server, 0u);
        const uint32_t network = guest_side("OpenNetwork", {2, 0, address.at, kFirst});
        ASSERT_TRUE(wait_for([&] { return guest_side.truth("ReadNetwork", {network, number.at}); }));
        const uint32_t c = guest_side("OpenConnection", {number.number(), g.table});
        ASSERT_NE(c, 0u);
        ASSERT_TRUE(wait_for([&] { return guest_at_host != 0; }));
        for (int i = 0; i < kMessages; ++i) {
            const std::string m = message();
            sent += m;
            send(guest_side, "Write", c, m);
            if (i % 5 == 0) pump();
        }
        EXPECT_TRUE(wait_for([&] { return back.size() >= sent.size(); }, 20000));
        EXPECT_TRUE(at_host == sent);
        EXPECT_TRUE(back == sent);
        if (guest_leaves) guest_side("CloseConnection", {c});
        else host_side("DestroyServer", {server});
        EXPECT_TRUE(wait_for([&] { return guest_leaves ? host_closed == 1 : guest_closed == 1; }));
        EXPECT_TRUE(wait_for([&] { return host_closed == 1 && guest_closed == 1; }));
        if (guest_leaves) host_side("DestroyServer", {server});
    }
}
TEST_F(Original, OriginalHostWithOurGuest) { play([] { match(g_original, g_ours); }); }
TEST_F(Original, OurHostWithOriginalGuest) { play([] { match(g_ours, g_original); }); }
TEST_F(Original, OurHostWithOurGuest) { play([] { match(g_ours, g_ours); }); }
TEST_F(Original, OriginalAmongItself) { play([] { match(g_original, g_original); }); }
} // namespace
