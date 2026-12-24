#pragma once
// IPv4 sockets of Linux with one owner. They never block: whoever wants to wait asks the Loop.
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>

namespace hgn::net {
struct Address {
    uint32_t ip = 0;                              // host byte order, like the port
    uint16_t port = 0;
    std::string text() const;                     // "10.0.0.1", without the port
    bool operator==(const Address&) const = default;
};
constexpr uint32_t kEverybody = 0xffffffff;       // 255.255.255.255

class Socket {
public:
    static Socket datagrams() { return Socket(false); }
    static Socket stream() { return Socket(true); }
    Socket() = default;
    Socket(Socket&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
    Socket& operator=(Socket&& other) noexcept { std::swap(fd_, other.fd_); return *this; }
    ~Socket();
    explicit operator bool() const { return fd_ >= 0; }
    int fd() const { return fd_; }
    Address local() const;                        // all zero when it has none

    // The functions with a bool leave the reason of a failure in errno.
    bool bind(uint16_t port);                     // on all networks of this computer; 0: any free port
    bool allow_broadcast();
    bool send_to(const Address&, std::span<const char> packet) const;
    ptrdiff_t receive_from(Address&, std::span<char> packet) const; // -1: nothing there

    bool listen();
    Socket accept(Address& from) const;
    bool connect(const Address&);                 // true also when it is still being set up
    int pending_error() const;                    // result of connect() once the socket can be written to
    // Ends the connection at once, as the original does after its last message (SO_LINGER with no time).
    void abort();
    void finish_sending() const;                  // the other side sees the end after everything sent so far

private:
    explicit Socket(bool stream);
    explicit Socket(int fd);
    int fd_ = -1;
};
// Writes down why something failed; `what` names the place.
void report(const char* what, int error);
} // namespace hgn::net
