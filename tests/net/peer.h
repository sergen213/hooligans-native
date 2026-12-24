#pragma once
// The other side of a conversation, written with plain sockets so that it sees every byte.
#include <arpa/inet.h>
#include <netinet/in.h>
#include <poll.h>
#include <string>
#include <sys/socket.h>
#include <unistd.h>
#include <utility>

namespace hgn::net::test {
extern bool g_private_network;                    // false: the system does not allow it
constexpr const char* kNeedsNetwork = "needs a private network (unprivileged user namespaces)";

inline sockaddr_in here(uint16_t port) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    a.sin_port = htons(port);
    return a;
}
class Peer {
public:
    explicit Peer(int type) : fd_(::socket(AF_INET, type | SOCK_CLOEXEC, 0)) {}
    Peer(Peer&& o) noexcept : fd_(std::exchange(o.fd_, -1)) {}
    ~Peer() { close(); }
    void close() { if (fd_ >= 0) ::close(std::exchange(fd_, -1)); }
    void reset() { // as when a computer crashes
        const linger l{1, 0};
        setsockopt(fd_, SOL_SOCKET, SO_LINGER, &l, sizeof l);
        close();
    }
    bool bind(uint16_t port, bool everywhere = false) const {
        sockaddr_in a = here(port);
        if (everywhere) a.sin_addr.s_addr = INADDR_ANY;
        return ::bind(fd_, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0;
    }
    uint16_t port() const {
        sockaddr_in a{};
        socklen_t n = sizeof a;
        ::getsockname(fd_, reinterpret_cast<sockaddr*>(&a), &n);
        return ntohs(a.sin_port);
    }
    bool ready(int ms) const { pollfd p{fd_, POLLIN, 0}; return ::poll(&p, 1, ms) > 0; }

    void send_to(uint16_t port, std::string text) const {
        text.resize(256);
        send_to(here(port), text);
    }
    void send_to(const sockaddr_in& a, const std::string& bytes) const { ::sendto(fd_, bytes.data(), bytes.size(), 0, reinterpret_cast<const sockaddr*>(&a), sizeof a); }
    // The next packet as "length:text"; behind the text the original sends bytes without a meaning.
    std::string packet(int ms = 1000, sockaddr_in* from = nullptr) const {
        if (!ready(ms)) return "nothing";
        char b[2048]{};
        sockaddr_in a{};
        socklen_t n = sizeof a;
        const ssize_t r = ::recvfrom(fd_, b, sizeof b - 1, 0, reinterpret_cast<sockaddr*>(&a), &n);
        if (from) *from = a;
        return std::to_string(r) + ':' + b;
    }

    Peer accept() const { return ready(3000) ? Peer(::accept4(fd_, nullptr, nullptr, SOCK_CLOEXEC), 0) : Peer(-1, 0); }
    bool listen() const { return ::listen(fd_, 5) == 0; }
    bool connect(uint16_t port) const { const sockaddr_in a = here(port); return ::connect(fd_, reinterpret_cast<const sockaddr*>(&a), sizeof a) == 0; }
    void send(const std::string& bytes) const { [[maybe_unused]] const auto n = ::send(fd_, bytes.data(), bytes.size(), MSG_NOSIGNAL); }
    // Exactly n bytes; "+end" when the connection ends before, "+late" after a second without any.
    std::string receive(size_t n) const {
        std::string got;
        while (got.size() < n) {
            if (!ready(1000)) return got + "+late";
            char b[4096];
            const ssize_t r = ::recv(fd_, b, std::min(sizeof b, n - got.size()), 0);
            if (r <= 0) return got + "+end";
            got.append(b, size_t(r));
        }
        return got;
    }

private:
    Peer(int fd, int) : fd_(fd) {}
    int fd_;
};
} // namespace hgn::net::test
