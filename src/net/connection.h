#pragma once
// The TCP connection between the host and one guest.
#include "net/loop.h"
#include "net/socket.h"

namespace hgn::net {
class Connection : public std::enable_shared_from_this<Connection> {
public:
    using Event = std::function<void(Connection&)>;
    // Both run on the game's own thread.
    struct Handlers {
        Event received;                           // something can be read; comes again while there is more
        Event closed;                             // the other side has ended the connection. It cannot be used after this call
    };
    Connection(Loop& loop, Socket socket, Address remote) : loop_(loop), socket_(std::move(socket)), remote_(remote) {}
    void start(Handlers);                         // events from now on
    // Asks a host for a connection and waits for it, as the original without a time limit: when the question is lost, the game stands
    // still. nullptr when it cannot be asked or the game ends.
    static std::shared_ptr<Connection> join(Loop&, const Address& host, Handlers);

    // Takes the next bytes. False: they are not there yet, or the connection is broken; the game then asks for the same bytes again.
    // True also at the end of the connection, although nothing arrives: the game relies on it to leave its loops.
    bool read(std::span<char> to);
    bool receive(std::span<char> to);              // waits for all of it. False: the connection or the game has ended
    bool write(std::span<const char> from);
    void cut_off();                               // ends it for both sides: what came makes no sense
    void hang_up();                               // sends nothing more; the connection ends when the other side does the same
    const Address& remote() const { return remote_; }
    Address local() const { return socket_.local(); }

private:
    enum class Got { All, Later, End, Broken };
    Got take(std::span<char> to, bool wait_for_all);
    bool look();                                  // on the network thread
    void received();
    void closed();

    Loop& loop_;
    Socket socket_;
    const Address remote_;
    Handlers handlers_;
    std::string begun_;                           // bytes of a message whose rest is late
    std::mutex sending_;                          // the network thread greets a guest while the game may already send to all
    Loop::Watch watch_;
};
} // namespace hgn::net
