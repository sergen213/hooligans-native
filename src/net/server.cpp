#include "net/server.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <poll.h>

namespace hgn::net {
std::shared_ptr<Server> Server::open(Loop& loop, uint16_t port, Handlers handlers) {
    const std::shared_ptr<Server> server(new Server(loop, std::move(handlers)));
    server->socket_ = Socket::datagrams();
    if (!server->socket_) return nullptr;
    uint16_t at = port ? port : kFirstPort;
    while (!server->socket_.bind(at)) {
        if (port || errno != EADDRINUSE || at == kLastPort) { report("no port for a game", errno); return nullptr; }
        ++at;
    }
    server->watch_ = loop.watch(server->socket_.fd(), POLLIN, [s = server.get()] { return s->answer_requests(); });
    return server;
}
void Server::close() {
    watch_.stop();
    std::vector<std::shared_ptr<Dial>> dials;
    { std::lock_guard lock(mutex_); dials.swap(dials_); }
    for (const auto& dial : dials) dial->watch.stop(); // afterwards nobody can join any more
    std::vector<std::shared_ptr<Connection>> guests;
    { std::lock_guard lock(mutex_); guests.swap(guests_); }
    for (const auto& guest : guests) guest->hang_up();
    socket_ = {};
}
void Server::send_to_all(std::span<const char> message) {
    std::vector<std::shared_ptr<Connection>> guests;
    { std::lock_guard lock(mutex_); guests = guests_; }
    for (const auto& guest : guests) guest->write(message);
}
void Server::set_name(std::string v) { std::lock_guard lock(mutex_); name_ = std::move(v); }
void Server::set_info(std::string v) { std::lock_guard lock(mutex_); info_ = std::move(v); }
std::string Server::name() const { std::lock_guard lock(mutex_); return name_; }
std::string Server::info() const { std::lock_guard lock(mutex_); return info_; }

bool Server::answer_requests() {
    std::vector<Address> searching;
    Packet packet;
    Address from;
    for (ptrdiff_t n; (n = socket_.receive_from(from, packet)) >= 0;) {
        const auto request = read_request(std::span(packet).first(size_t(n)));
        if (!request) continue;
        if (request->kind == Request::Search) searching.push_back(from);
        else connect_to({from.ip, request->port});
    }
    if (searching.empty()) return true;
    // The original host looks for questions every 200 ms, so its answer is never there at once. An original guest that finds one when it
    // looks for the first time shows a ping of -200.
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
    for (const Address& guest : searching) socket_.send_to(guest, answer_packet(name(), info()));
    return true;
}
void Server::connect_to(const Address& guest) {
    const auto dial = std::make_shared<Dial>(Socket::stream(), guest);
    if (!dial->socket) return;
    if (!dial->socket.connect(guest)) { report("cannot connect to a guest", errno); return; }
    { std::lock_guard lock(mutex_); dials_.push_back(dial); }
    dial->watch = loop_.watch(dial->socket.fd(), POLLOUT, [this, d = dial.get()] { connected(*d); return false; });
}
void Server::connected(Dial& dial) {
    std::shared_ptr<Dial> done;                   // keeps it until the end of this function
    {
        std::lock_guard lock(mutex_);
        const auto it = std::ranges::find(dials_, &dial, &std::shared_ptr<Dial>::get);
        if (it == dials_.end()) return;           // close() has it
        done = std::move(*it);
        dials_.erase(it);
    }
    if (const int error = dial.socket.pending_error()) { report("cannot connect to a guest", error); return; }
    const auto guest = std::make_shared<Connection>(loop_, std::move(dial.socket), dial.guest);
    guest->write(greeting_packet());
    { std::lock_guard lock(mutex_); guests_.push_back(guest); }
    Connection::Handlers handlers = handlers_.guest;
    handlers.closed = [server = weak_from_this(), closed = handlers_.guest.closed](Connection& c) {
        closed(c);
        if (const auto s = server.lock()) s->forget(c);
    };
    guest->start(std::move(handlers));
    if (!handlers_.joined(*guest)) guest->hang_up();
}
void Server::forget(const Connection& guest) {
    std::lock_guard lock(mutex_);
    std::erase_if(guests_, [&](const auto& g) { return g.get() == &guest; });
}
} // namespace hgn::net
