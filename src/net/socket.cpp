#include "net/socket.h"
#include "core/log.h"
#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>

namespace hgn::net {
namespace {
sockaddr_in native(const Address& a) {
    sockaddr_in s{};
    s.sin_family = AF_INET;
    s.sin_addr.s_addr = htonl(a.ip);
    s.sin_port = htons(a.port);
    return s;
}
Address address(const sockaddr_in& s) { return {ntohl(s.sin_addr.s_addr), ntohs(s.sin_port)}; }
bool send_one(int fd, const Address& to, std::span<const char> packet) {
    const sockaddr_in s = native(to);
    return ::sendto(fd, packet.data(), packet.size(), MSG_NOSIGNAL, reinterpret_cast<const sockaddr*>(&s), sizeof s) >= 0;
}
void send_at_once(int fd) { // orders are small and the players wait for them
    const int on = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
}
} // namespace

void report(const char* what, int error) { log::warn(log::Cat::Network, "{}: {}", what, std::strerror(error)); }

std::string Address::text() const { return std::to_string(ip >> 24) + '.' + std::to_string(ip >> 16 & 255) + '.' + std::to_string(ip >> 8 & 255) + '.' + std::to_string(ip & 255); }

Socket::Socket(bool stream) : fd_(::socket(AF_INET, (stream ? SOCK_STREAM : SOCK_DGRAM) | SOCK_CLOEXEC | SOCK_NONBLOCK, 0)) {
    if (fd_ < 0) report("no socket", errno);
    else if (stream) send_at_once(fd_);
}
Socket::Socket(int fd) : fd_(fd) {}
Socket::~Socket() { if (fd_ >= 0) ::close(fd_); }

Address Socket::local() const {
    sockaddr_in s{};
    socklen_t n = sizeof s;
    return ::getsockname(fd_, reinterpret_cast<sockaddr*>(&s), &n) == 0 ? address(s) : Address{};
}
bool Socket::bind(uint16_t port) {
    const sockaddr_in s = native({INADDR_ANY, port});
    return ::bind(fd_, reinterpret_cast<const sockaddr*>(&s), sizeof s) == 0;
}
bool Socket::allow_broadcast() {
    const int on = 1;
    return setsockopt(fd_, SOL_SOCKET, SO_BROADCAST, &on, sizeof on) == 0;
}
bool Socket::send_to(const Address& to, std::span<const char> packet) const {
    if (send_one(fd_, to, packet)) return true;
    if (errno != ENETUNREACH || to.ip != kEverybody) return false;
    // Without a default route, for example two computers on one cable, Linux does not know where "everybody" is. Ask each network by
    // its own broadcast address, and this computer.
    bool sent = false;
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) == 0) {
        for (const ifaddrs* i = list; i; i = i->ifa_next)
            if (i->ifa_addr && i->ifa_addr->sa_family == AF_INET && i->ifa_flags & IFF_UP && i->ifa_flags & IFF_BROADCAST && i->ifa_broadaddr)
                sent |= send_one(fd_, {ntohl(reinterpret_cast<const sockaddr_in*>(i->ifa_broadaddr)->sin_addr.s_addr), to.port}, packet);
        freeifaddrs(list);
    }
    return send_one(fd_, {INADDR_LOOPBACK, to.port}, packet) || sent;
}
ptrdiff_t Socket::receive_from(Address& from, std::span<char> packet) const {
    for (;;) {
        sockaddr_in s{};
        socklen_t n = sizeof s;
        const ssize_t r = ::recvfrom(fd_, packet.data(), packet.size(), MSG_TRUNC, reinterpret_cast<sockaddr*>(&s), &n);
        if (r < 0 && errno == EINTR) continue;
        if (r > ssize_t(packet.size())) continue;  // Windows reports longer ones as an error
        if (r >= 0) from = address(s);
        return r;
    }
}
bool Socket::listen() { return ::listen(fd_, 5) == 0; }
Socket Socket::accept(Address& from) const {
    sockaddr_in s{};
    socklen_t n = sizeof s;
    Socket other(::accept4(fd_, reinterpret_cast<sockaddr*>(&s), &n, SOCK_CLOEXEC | SOCK_NONBLOCK));
    if (other) { send_at_once(other.fd_); from = address(s); }
    return other;
}
bool Socket::connect(const Address& to) {
    const sockaddr_in s = native(to);
    return ::connect(fd_, reinterpret_cast<const sockaddr*>(&s), sizeof s) == 0 || errno == EINPROGRESS;
}
int Socket::pending_error() const {
    int error = 0;
    socklen_t n = sizeof error;
    return getsockopt(fd_, SOL_SOCKET, SO_ERROR, &error, &n) == 0 ? error : errno;
}
void Socket::abort() {
    if (fd_ < 0) return;
    const linger none{1, 0};
    setsockopt(fd_, SOL_SOCKET, SO_LINGER, &none, sizeof none);
    ::close(std::exchange(fd_, -1));
}
void Socket::finish_sending() const { ::shutdown(fd_, SHUT_WR); }
} // namespace hgn::net
