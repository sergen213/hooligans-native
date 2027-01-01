#pragma once
// The host's side: it can be found, takes guests and sends to all of them.
#include "net/connection.h"
#include "net/protocol.h"
#include <vector>

namespace hgn::net {
class Server : public std::enable_shared_from_this<Server> {
public:
    struct Handlers {
        // A guest is connected. False sends it away. Runs on the network thread, as in the original: the game greets it from there.
        std::function<bool(Connection&)> joined;
        Connection::Handlers guest;
    };
    // Port 0 takes the first free one a search asks. nullptr when there is none.
    static std::shared_ptr<Server> open(Loop&, uint16_t port, Handlers);
    ~Server() { close(); }
    void close();                                 // no more guests, and goodbye to those that are there
    void send_to_all(std::span<const char>);

    void set_name(std::string);
    void set_info(std::string);
    std::string name() const;
    std::string info() const;

private:
    struct Dial { Socket socket; Address guest; Loop::Watch watch; };
    Server(Loop& loop, Handlers handlers) : loop_(loop), handlers_(std::move(handlers)) {}
    // On the network thread:
    bool answer_requests();
    void connect_to(const Address& guest);
    void connected(Dial&);
    void greet(Dial&);
    // On the game's thread:
    void forget(const Connection&);

    Loop& loop_;
    const Handlers handlers_;
    Socket socket_;
    Loop::Watch watch_;
    std::once_flag stop_accepting_, disconnect_guests_;
    mutable std::mutex mutex_;                    // guards everything below
    std::condition_variable join_finished_;
    std::thread::id joining_;                     // the loop runs only one callback at a time
    std::string name_ = "<noname>", info_;
    std::vector<std::shared_ptr<Dial>> dials_;    // connections being set up
    std::vector<std::shared_ptr<Connection>> guests_;
};
} // namespace hgn::net
