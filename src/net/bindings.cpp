// The functions of XIIIConnection.dll, as the original program calls them. The program only stores what it gets and hands it back, so
// it gets numbers for our objects. Where the original would crash because an object is missing, nothing happens.
#include "net/bindings.h"
#include "net/search.h"
#include "net/server.h"
#include "port/port.h"
#include <arpa/inet.h>

namespace hgn::net {
namespace {
using enum port::Convention;
using port::addr;

template <class T> class Numbers {
public:
    uint32_t add(std::shared_ptr<T> object) {     // the same number for the same object
        if (!object) return 0;
        std::lock_guard lock(mutex_);
        for (const auto& [number, known] : objects_) if (known == object) return number;
        static std::atomic<uint32_t> next{0x1000};
        const uint32_t number = next++;
        objects_.emplace(number, std::move(object));
        return number;
    }
    std::shared_ptr<T> get(uint32_t number) const {
        std::lock_guard lock(mutex_);
        const auto it = objects_.find(number);
        return it == objects_.end() ? nullptr : it->second;
    }
    std::shared_ptr<T> remove(uint32_t number) {
        std::lock_guard lock(mutex_);
        auto node = objects_.extract(number);
        return node ? std::move(node.mapped()) : nullptr;
    }
private:
    mutable std::mutex mutex_;
    std::map<uint32_t, std::shared_ptr<T>> objects_;
};

struct Network { int32_t kind, protocol; std::optional<std::string> address; int32_t port; std::unique_ptr<Search> search; };
struct State {
    Loop loop;
    Numbers<Connection> connections;              // for ever: the program still uses a connection after its end, and so does it with hosts
    Numbers<Host> hosts;
    Numbers<Server> servers;
    Numbers<Network> networks;
};
State* g_state;                                   // lives until the process ends

// ---- calls of the program's functions ---------------------------------------------------------------------
struct ConnectionTable { addr unused, closed, received; }; // void (connection), each may be missing
struct ServerTable { addr joined; };                       // bool (connection)

Connection::Event event(const port::Ptr<ConnectionTable> table, addr ConnectionTable::*which) {
    return [table, which](Connection& c) {
        if (const addr f = table ? (*table).*which : 0) guest::call(f, {g_state->connections.add(c.shared_from_this())});
    };
}
Connection::Handlers handlers(ConnectionTable* table) {
    const port::Ptr<ConnectionTable> t{guest::to_guest(table)};
    return {event(t, &ConnectionTable::received), event(t, &ConnectionTable::closed)};
}

// ---- helpers ----------------------------------------------------------------------------------------------
bool copy(const std::string& from, char* to) {
    if (!to) return false;
    std::memcpy(to, from.c_str(), from.size() + 1);
    return true;
}
template <class T, class V> bool put(const std::shared_ptr<T>& object, uint32_t* to, V value) {
    if (!object || !to) return false;
    *to = uint32_t(value(*object));
    return true;
}
template <class T, class V> bool put(const std::shared_ptr<T>& object, char* to, V value) { return object && copy(value(*object), to); }

// ---- connections ------------------------------------------------------------------------------------------
uint32_t open_connection(uint32_t host, ConnectionTable* table) {
    const auto h = g_state->hosts.get(host);
    return h ? g_state->connections.add(Connection::join(g_state->loop, h->address, handlers(table))) : 0;
}
void close_connection(uint32_t connection) { if (const auto c = g_state->connections.get(connection)) c->hang_up(); }
bool read(uint32_t connection, char* to, uint32_t bytes) { const auto c = g_state->connections.get(connection); return c && c->read({to, bytes}); }
bool write(uint32_t connection, const char* from, uint32_t bytes) { const auto c = g_state->connections.get(connection); return c && c->write({from, bytes}); }
bool remote_address(uint32_t c, char* to) { return put(g_state->connections.get(c), to, [](Connection& x) { return x.remote().text(); }); }
bool remote_port(uint32_t c, uint32_t* to) { return put(g_state->connections.get(c), to, [](Connection& x) { return x.remote().port; }); }
bool local_address(uint32_t c, char* to) { return put(g_state->connections.get(c), to, [](Connection& x) { return x.local().text(); }); }
bool local_port(uint32_t c, uint32_t* to) { return put(g_state->connections.get(c), to, [](Connection& x) { return x.local().port; }); }

// ---- search -----------------------------------------------------------------------------------------------
constexpr int32_t kTcpIp = 2;                     // the only kind of network the original implements

uint32_t open(int32_t kind, int32_t protocol, std::optional<std::string> address, int32_t port) {
    const auto network = std::make_shared<Network>(kind, protocol, address, port, nullptr);
    if (kind == kTcpIp) {
        std::optional<Address> one;
        if (address) one = Address{ntohl(inet_addr(address->c_str())), uint16_t(port)};
        if (!one || one->ip != kEverybody) network->search = std::make_unique<Search>(g_state->loop, one); // else not an address: nobody to ask
    }
    return g_state->networks.add(network);
}
uint32_t open_network(int32_t kind, int32_t protocol, const char* address, int32_t port) {
    return open(kind, protocol, address ? std::optional<std::string>(address) : std::nullopt, port);
}
bool close_network(uint32_t* network) {
    if (network) g_state->networks.remove(std::exchange(*network, 0));
    return false;                                 // also when all went well
}
uint32_t refresh_network(uint32_t* network) {
    const auto old = network ? g_state->networks.get(*network) : nullptr;
    if (!old) return 0;
    close_network(network);
    return *network = open(old->kind, old->protocol, old->address, old->port);
}
int32_t network_count(uint32_t network) { const auto n = g_state->networks.get(network); return n && n->search ? int32_t(n->search->count()) : 0; }
bool read_network(uint32_t network, uint32_t* host) {
    const auto n = g_state->networks.get(network);
    const auto found = n && n->search ? n->search->take() : nullptr;
    if (found) *host = g_state->hosts.add(found);
    return found != nullptr;
}
bool host_name(uint32_t h, char* to) { return put(g_state->hosts.get(h), to, [](Host& x) { return x.name; }); }
bool host_info(uint32_t h, char* to) { return put(g_state->hosts.get(h), to, [](Host& x) { return x.info; }); }
bool host_ping(uint32_t h, uint32_t* to) { return put(g_state->hosts.get(h), to, [](Host& x) { return x.ping; }); }
bool host_address(uint32_t h, char* to) { return put(g_state->hosts.get(h), to, [](Host& x) { return x.address.text(); }); }
bool host_port(uint32_t h, uint32_t* to) { return put(g_state->hosts.get(h), to, [](Host& x) { return x.address.port; }); }

// ---- server -----------------------------------------------------------------------------------------------
uint32_t create_server(ServerTable* table, ConnectionTable* guests, uint32_t port) {
    const auto joined = [t = port::Ptr<ServerTable>{guest::to_guest(table)}](Connection& c) {
        return t && t->joined && uint8_t(guest::call(t->joined, {g_state->connections.add(c.shared_from_this())}));
    };
    return g_state->servers.add(Server::open(g_state->loop, uint16_t(port), {joined, handlers(guests)}));
}
bool set_server_name(uint32_t server, const char* name) {
    const auto s = g_state->servers.get(server);
    if (s && name) s->set_name(name);
    return s && name;
}
bool set_server_info(uint32_t server, const char* info) {
    const auto s = g_state->servers.get(server);
    if (s && info) s->set_info(info);
    return s && info;
}
uint32_t create_server_ex(const char* name, const char* info, ServerTable* table, ConnectionTable* guests, uint32_t port) {
    const uint32_t server = create_server(table, guests, port);
    set_server_name(server, name);
    set_server_info(server, info);
    return server;
}
void destroy_server(uint32_t server) { if (const auto s = g_state->servers.remove(server)) s->close(); }
bool server_name(uint32_t s, char* to) { return put(g_state->servers.get(s), to, [](Server& x) { return x.name(); }); }
bool server_info(uint32_t s, char* to) { return put(g_state->servers.get(s), to, [](Server& x) { return x.info(); }); }
void multi_cast(uint32_t server, const char* from, uint32_t bytes) { if (const auto s = g_state->servers.get(server)) s->send_to_all({from, bytes}); }

constexpr port::Binding kExports[] = {
    port::bind<&close_connection, Cdecl>("xiiiconnection", 0x10001760, "CloseConnection"),
    port::bind<&close_network, Cdecl>("xiiiconnection", 0x10001af0, "CloseNetwork"),
    port::bind<&create_server, Cdecl>("xiiiconnection", 0x10002280, "CreateServer"),
    port::bind<&create_server_ex, Cdecl>("xiiiconnection", 0x100024c0, "CreateServerEx"),
    port::bind<&destroy_server, Cdecl>("xiiiconnection", 0x10002500, "DestroyServer"),
    port::bind<&host_address, Cdecl>("xiiiconnection", 0x10001a70, "GetHostAddress"),
    port::bind<&host_info, Cdecl>("xiiiconnection", 0x10001a10, "GetHostInfo"),
    port::bind<&host_name, Cdecl>("xiiiconnection", 0x100019d0, "GetHostName"),
    port::bind<&host_ping, Cdecl>("xiiiconnection", 0x10001a50, "GetHostPing"),
    port::bind<&host_port, Cdecl>("xiiiconnection", 0x10001ac0, "GetHostPort"),
    port::bind<&local_address, Cdecl>("xiiiconnection", 0x10001390, "GetLocalAddress"),
    port::bind<&local_port, Cdecl>("xiiiconnection", 0x10001430, "GetLocalPort"),
    port::bind<&remote_address, Cdecl>("xiiiconnection", 0x10001310, "GetRemoteAddress"),
    port::bind<&remote_port, Cdecl>("xiiiconnection", 0x10001360, "GetRemotePort"),
    port::bind<&server_info, Cdecl>("xiiiconnection", 0x10002720, "GetServerInfo"),
    port::bind<&server_name, Cdecl>("xiiiconnection", 0x100026e0, "GetServerName"),
    port::bind<&multi_cast, Cdecl>("xiiiconnection", 0x10002610, "MultiCast"),
    port::bind<&network_count, Cdecl>("xiiiconnection", 0x10001900, "NetworkCount"),
    port::bind<&open_connection, Cdecl>("xiiiconnection", 0x10001510, "OpenConnection"),
    port::bind<&open_network, Cdecl>("xiiiconnection", 0x100017f0, "OpenNetwork"),
    port::bind<&read, Cdecl>("xiiiconnection", 0x100014b0, "Read"),
    port::bind<&read_network, Cdecl>("xiiiconnection", 0x10001950, "ReadNetwork"),
    port::bind<&refresh_network, Cdecl>("xiiiconnection", 0x100018c0, "RefreshNetwork"),
    port::bind<&set_server_info, Cdecl>("xiiiconnection", 0x100026a0, "SetServerInfo"),
    port::bind<&set_server_name, Cdecl>("xiiiconnection", 0x10002660, "SetServerName"),
    port::bind<&write, Cdecl>("xiiiconnection", 0x10001480, "Write"),
};

// The program's functions can only be called on threads that have a 32-bit side.
void start_guest_thread(Loop::Task task) {
    static Loop::Task g_task;
    g_task = std::move(task);
    static constexpr auto body = [](uint32_t) -> uint32_t { g_task(); return 0; };
    static const addr entry = guest::stdcall_thunk<+body>("network thread");
    guest::create_thread(entry, 0, 0, false, nullptr);
}
} // namespace

void provide_exports(std::function<void(std::function<void()>)> post) {
    g_state = new State{Loop({&start_guest_thread, std::move(post), [] { return guest::has_exited(); }}), {}, {}, {}, {}};
    for (const port::Binding& b : kExports) guest::export_symbol(b.module, b.name, guest::make_thunk(b.name, b.run, 0));
}
} // namespace hgn::net
