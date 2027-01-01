#include "match/session.h"
#include "base/memory.h"
#include "match/incoming.h"
#include "net/program.h"
#include "net/protocol.h"
#include <mutex>

namespace hgn::match {
namespace {
enum class Kind : uint8_t { Joined = 0, Left = 1, Text = 3, Delay = 4, Orders = 5, None = 0xff };
constexpr uint8_t kHostOrderInitialized = 1;

std::mutex g_greeting;                            // the network thread greets with the text that the game may just be replacing

template <class... A> void event(addr function, A... args) {
    if (function) port::Original<void(A...)>::call(function, port::Convention::Cdecl, args...);
}
std::string text_message(const Text& t) {
    std::string m(1 + sizeof t.size, 0);
    m[0] = char(Kind::Text);
    std::memcpy(&m[1], &t.size, sizeof t.size);
    if (t.size > 0) m.append(t.data.get(), size_t(t.size));
    return m;
}
std::string player_message(Kind kind, const Player& p) { return char(kind) + std::string(reinterpret_cast<const char*>(&p), sizeof p); }

bool take_player(net::Connection& c, Player& p) {
    if (!take(c, p)) return false;
    const auto* const name = reinterpret_cast<const char*>(&p); // 14 letters or more run on into the address, as in the original
    if (net::is_printable({name, strnlen(name, sizeof p)})) return true;
    complain(c, "a name");
    return false;
}
// Reads a text and gives it to the lobby, if the lobby can take it.
void take_text(net::Connection& c, Sender sender, Text& t, addr event_function) {
    int32_t size;
    if (!take(c, size)) return;
    if (size < 0 || size > kLongestText) {
        complain(c, "a text with a length");
        c.cut_off();                              // where the next message begins is not known any more
        return;
    }
    const Ptr<char> data{base::allocate(uint32_t(size) + 1)};
    t = {size, data};
    if (!size || c.receive({data.get(), size_t(size)})) {
        data.get()[size] = 0;                   // the lobby reads some texts up to their end
        if (acceptable_text({data.get(), size_t(size)}, sender, kinds_of_game(), badges())) event(event_function, &t);
        else complain(c, "a text");
    }
    guest::free(data.value);
}
void replace_exchange(Exchange* x) { session().exchange = {guest::to_guest(x)}; } // the old one is never given back here

// A connection can outlive its match. The original then takes the exchange of the next game, even that of a mission, for its own.
template <class T> T* exchange_of(addr table) { return session().exchange && session().exchange->table == table ? static_cast<T*>(session().exchange.get()) : nullptr; }
HostExchange* host_exchange() { return exchange_of<HostExchange>(tables().host); }
GuestExchange* guest_exchange(uint32_t connection) { return connection == session().connection ? exchange_of<GuestExchange>(tables().guest) : nullptr; }
} // namespace

// ---- orders ---------------------------------------------------------------------------------------------
void make_host_exchange(uint32_t server, int32_t delay) { replace_exchange(new_exchange<HostExchange>(tables().host, server, delay)); }
void make_guest_exchange(uint32_t connection) { replace_exchange(new_exchange<GuestExchange>(tables().guest, connection)); }
void start_game(const Callbacks* c) {
    if (!session().exchange) replace_exchange(new_exchange<LocalExchange>(tables().local));
    session().exchange->start(c);
}
void end_exchange() {
    if (!session().exchange) return;
    guest::free(session().exchange.value);        // orders that still wait are forgotten, as in the original
    session().exchange = {};
}
void give_order(OrderPackage* p) { if (session().exchange) session().exchange->add(p); }
int32_t forget_orders() {
    LocalExchange* const x = exchange_of<LocalExchange>(tables().local);
    return x ? x->forget() : 0;
}
bool run_step(int32_t number) { return session().exchange && session().exchange->step(number); }

// ---- host -----------------------------------------------------------------------------------------------
void open_match(const LobbyEvents* events, const FoundHost* line, int32_t delay) {
    Session& s = session();
    s.host_events = *events;
    {
        std::lock_guard lock(g_greeting);
        if (s.greeting.data) guest::free(s.greeting.data.value);
        s.greeting = {};
    }
    net::Program& n = net::program();
    const auto server = net::Server::open(n.loop, 0, {
        [](net::Connection& c) { return greet(net::program().connections.add(c.shared_from_this())); },
        {[](net::Connection& c) { receive_from_guest(net::program().connections.add(c.shared_from_this())); },
         [](net::Connection&) {}}});              // the original does nothing: a guest without a goodbye stops the match for ever
    if (server) { server->set_name(line->game); server->set_info(line->player); }
    s.server = n.servers.add(server);
    make_host_exchange(s.server, delay);
}
void close_match() {
    if (const auto server = net::program().servers.remove(session().server)) server->close();
    end_exchange();
}
void send_guest_away(const Player* p) {
    if (HostExchange* const x = host_exchange()) x->remove_player(*p);
    if (const auto c = net::program().connections.get(p->connection)) c->hang_up();
}
void rename_match(const char* line) { if (const auto server = net::program().servers.get(session().server)) server->set_name(line); }
void send_to_guests(Text* t) {
    Session& s = session();
    {
        std::lock_guard lock(g_greeting);
        if (s.greeting.data) guest::free(s.greeting.data.value);
        s.greeting = {t->size, {}};
        if (t->size) {
            s.greeting.data = {base::allocate(uint32_t(t->size))};
            std::memcpy(s.greeting.data.get(), t->data.get(), size_t(t->size));
        }
    }
    if (const auto server = net::program().servers.get(s.server)) server->send_to_all(text_message(*t));
    event(s.host_events.text, t);
}
bool greet(uint32_t connection) {                 // on the network thread
    std::lock_guard lock(g_greeting);
    if (const auto c = net::program().connections.get(connection)) c->write(text_message(session().greeting));
    return true;
}
void receive_from_guest(uint32_t connection) {
    const auto c = net::program().connections.get(connection);
    Kind kind = Kind::None;                       // stays when the connection has just ended
    if (!c || !c->read({reinterpret_cast<char*>(&kind), 1})) return;
    Session& s = session();
    HostExchange* const exchange = host_exchange();
    Player& p = s.from_guest;
    const auto tell_guests = [&](Kind k) { if (const auto server = net::program().servers.get(s.server)) server->send_to_all(player_message(k, p)); };
    switch (kind) {
    case Kind::Joined:
        if (!take_player(*c, p)) { c->hang_up(); return; }
        p.connection = connection;
        p.port = c->remote().port;
        if (!exchange || exchange->running || !exchange->add_player(p)) { c->hang_up(); return; }
        event(s.host_events.joined, &p);
        tell_guests(Kind::Joined);
        return;
    case Kind::Left:
        if (!take_player(*c, p)) return;
        p.connection = connection;
        event(s.host_events.left, &p);
        if (HostExchange* const still = host_exchange()) still->remove_player(p);
        tell_guests(Kind::Left);
        return;
    case Kind::Text: take_text(*c, Sender::Guest, s.received_by_host, s.host_events.text); return;
    case Kind::Orders:
        if (exchange) exchange->receive(connection);
        else c->cut_off();                        // nobody reads them, so the next message would begin in the middle
        return;
    case Kind::Delay: c->cut_off(); return;       // only a host sends it; the original waits here for ever
    default: return;
    }
}

// ---- guest ----------------------------------------------------------------------------------------------
void prepare_guest(const SearchEvents* search, const LobbyEvents* events, const Callbacks* callbacks, const Player* own) {
    Session& s = session();
    s.search_events = *search;
    s.guest_events = *events;
    s.callbacks = *callbacks;
    s.own = *own;
    const Handlers handlers = original_guest_handlers();
    s.guest_table.closed = handlers.closed;
    s.guest_table.received = handlers.received;
    s.connection = 0;
    s.search_count = 0;
}
void leave_match() {
    session().search_count = 0;
    if (const auto c = net::program().connections.get(session().connection)) c->write(player_message(Kind::Left, session().own));
}
void hang_up() {
    Session& s = session();
    s.search_count = 0;
    if (const auto c = net::program().connections.get(s.connection)) c->hang_up();
    s.connection = 0;
}
void search_address(const FoundHost* wanted) {
    Session& s = session();
    if (s.search_count < Session::kSearches) s.searches[s.search_count++] = net::program().search(std::string(wanted->address), int32_t(wanted->port));
}
void search_network() {
    Session& s = session();
    if (s.search_count < Session::kSearches) s.searches[s.search_count++] = net::program().search(std::nullopt, 0);
}
void show_hosts() {
    Session& s = session();
    for (int32_t i = 0; i < s.search_count; ++i) {
        const auto network = net::program().networks.remove(s.searches[i]); // nobody asks this search again
        while (const auto host = network && network->search ? network->search->take() : nullptr) {
            port::Temporary<FoundHost> line;
            std::memcpy(line->game, host->name.c_str(), std::min(host->name.size() + 1, sizeof line->game - 1));
            std::memcpy(line->player, host->info.c_str(), std::min(host->info.size() + 1, sizeof line->player)); // 14 letters run on into the address, as in the original
            line->ping = host->ping;
            const std::string address = host->address.text();
            std::memcpy(line->address, address.c_str(), address.size() + 1);
            line->port = host->address.port;
            line->host = net::program().hosts.add(host);
            event(s.search_events.found, &*line);
        }
    }
    s.search_count = 0;
}
void join_match(const FoundHost* line, const Callbacks* callbacks) {
    Session& s = session();
    s.callbacks = *callbacks;
    s.connection = 0;
    net::Program& n = net::program();
    const auto host = n.hosts.get(line->host);
    const auto c = host ? net::Connection::join(n.loop, host->address, {
        [](net::Connection& x) { receive_from_host(net::program().connections.add(x.shared_from_this())); },
        [](net::Connection& x) { lost_host(net::program().connections.add(x.shared_from_this())); }}) : nullptr;
    if (!c) return;                               // the original crashes
    s.connection = n.connections.add(c);
    const std::string address = c->local().text();
    std::memcpy(s.own.address, address.c_str(), address.size() + 1);
    c->write(player_message(Kind::Joined, s.own)); // still with the old port; the host puts in the right one
    s.own.port = c->local().port;
    make_guest_exchange(s.connection);
}
void send_to_host(const Text* t) { if (const auto c = net::program().connections.get(session().connection)) c->write(text_message(*t)); }
void lost_host(uint32_t connection) { event(session().search_events.disconnected, connection); }
void release_host_start_game_buffer() {
    guest::free(session().host_start_order.data.value); // the original destructor leaves the package itself untouched
}
void finish_host_receiver() {
    if (session().host_receiver_flags & kHostOrderInitialized) release_host_start_game_buffer();
}
void receive_from_host(uint32_t connection) {
    Session& s = session();
    if (!(s.host_receiver_flags & kHostOrderInitialized)) {
        s.host_receiver_flags |= kHostOrderInitialized;
        s.host_start_order = {};
    }
    const auto c = net::program().connections.get(connection);
    Kind kind = Kind::None;
    if (!c || !c->read({reinterpret_cast<char*>(&kind), 1})) return;
    Player& p = s.from_host;
    const auto is_own = [&] { return std::strcmp(p.address, s.own.address) == 0 && p.port == s.own.port; };
    switch (kind) {
    case Kind::Joined:
        if (take_player(*c, p) && !is_own()) event(s.guest_events.joined, &p);
        return;
    case Kind::Left:
        if (!take_player(*c, p)) return;
        if (is_own()) { hang_up(); end_exchange(); }
        else event(s.guest_events.left, &p);
        return;
    case Kind::Text: take_text(*c, Sender::Host, s.received_by_guest, s.guest_events.text); return;
    case Kind::Delay: {                           // the match begins
        int32_t delay;
        GuestExchange* const exchange = guest_exchange(connection);
        if (!take(*c, delay) || !exchange) return;
        exchange->start(&s.callbacks);
        exchange->set_delay(delay);
        return;
    }
    case Kind::Orders:
        if (GuestExchange* const exchange = guest_exchange(connection)) exchange->receive(connection);
        else c->cut_off();                        // nobody reads them, so the next message would begin in the middle
        return;
    default: return;
    }
}
} // namespace hgn::match
