#include "net/connection.h"
#include "net/protocol.h"
#include <algorithm>
#include <cerrno>
#include <poll.h>
#include <sys/socket.h>

namespace hgn::net {
namespace {
constexpr int kPatience = 2000;                   // ms for the rest of a message
}

void Connection::start(Handlers handlers) {
    handlers_ = std::move(handlers);
    watch_ = loop_.watch(socket_.fd(), POLLIN, [this] { return look(); });
}
bool Connection::look() {
    char c;
    const ssize_t n = ::recv(socket_.fd(), &c, 1, MSG_PEEK);
    if (n < 0 && (errno == EAGAIN || errno == EINTR)) return true;
    // Windows reports an end without a goodbye, a crash for example, as an error. The original only logs that and the game never learns
    // that the other side is gone; here it is an end like any other.
    if (auto self = weak_from_this().lock()) loop_.post([self = std::move(self), more = n > 0] { more ? self->received() : self->closed(); });
    return false;                                 // one event at a time
}
void Connection::received() {
    if (!socket_) return;
    handlers_.received(*this);
    watch_.resume();
}
void Connection::closed() {
    if (!socket_) return;
    handlers_.closed(*this);
    watch_.stop();
    std::lock_guard lock(sending_);
    socket_.abort();
}

Connection::Got Connection::take(std::span<char> to, bool wait_for_all) {
    if (!socket_) return Got::Broken;
    size_t have = std::min(begun_.size(), to.size());
    std::copy_n(begun_.begin(), have, to.begin());
    begun_.erase(0, have);
    while (have < to.size()) {
        const ssize_t n = ::recv(socket_.fd(), to.data() + have, to.size() - have, 0);
        if (n > 0) { have += size_t(n); continue; }
        if (n == 0) return Got::End;
        if (errno == EINTR) continue;
        if (errno != EAGAIN) return Got::Broken;
        // The original takes a part for the whole message, and everything after it is read at the wrong place.
        if ((wait_for_all || have) && loop_.wait(socket_.fd(), POLLIN, wait_for_all ? -1 : kPatience)) continue;
        begun_.assign(to.data(), have);
        return Got::Later;
    }
    return Got::All;
}
bool Connection::read(std::span<char> to) {
    const Got got = take(to, false);
    return got == Got::All || got == Got::End;
}
bool Connection::receive(std::span<char> to) { return take(to, true) == Got::All; }
bool Connection::write(std::span<const char> from) {
    std::lock_guard lock(sending_);
    while (socket_ && !from.empty()) {
        const ssize_t n = ::send(socket_.fd(), from.data(), from.size(), MSG_NOSIGNAL);
        if (n >= 0) { from = from.subspan(size_t(n)); continue; }
        if (errno == EINTR) continue;
        if (errno != EAGAIN) return false;
        if (loop_.wait(socket_.fd(), POLLOUT, kPatience)) continue;
        ::shutdown(socket_.fd(), SHUT_RDWR);      // half a message has gone out, so nothing after it could be understood
        return false;
    }
    return bool(socket_);
}
void Connection::cut_off() {
    std::lock_guard lock(sending_);
    if (socket_) ::shutdown(socket_.fd(), SHUT_RDWR);
}
void Connection::hang_up() {
    std::lock_guard lock(sending_);
    if (socket_) socket_.finish_sending();
}

std::shared_ptr<Connection> Connection::join(Loop& loop, const Address& host, Handlers handlers) {
    const auto failed = [](const char* what) { report(what, errno); return nullptr; };
    Socket door = Socket::stream();
    if (!door) return nullptr;
    if (!door.bind(0)) return failed("no port for the host's connection");
    if (!door.listen()) return failed("cannot wait for the host");
    {
        const Socket question = Socket::datagrams();
        if (!question) return nullptr;
        if (!question.send_to(host, join_packet(door.local().port))) return failed("cannot ask the host");
    }
    Address remote;
    Socket socket;
    while (!socket) {
        if (!loop.wait(door.fd(), POLLIN, -1)) return nullptr;
        socket = door.accept(remote);
        if (!socket && errno != EAGAIN && errno != EINTR && errno != ECONNABORTED) return failed("the host's connection failed");
    }
    door.abort();
    const auto connection = std::make_shared<Connection>(loop, std::move(socket), remote);
    Packet greeting;                              // only its length matters
    while (!connection->read(greeting) && loop.wait(connection->socket_.fd(), POLLIN, -1)) {}
    connection->start(std::move(handlers));
    return connection;
}
} // namespace hgn::net
