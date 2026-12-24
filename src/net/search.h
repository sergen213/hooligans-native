#pragma once
// Looking for games in the network.
#include "net/loop.h"
#include "net/socket.h"
#include <chrono>
#include <deque>
#include <optional>

namespace hgn::net {
struct Host { std::string name, info; int32_t ping; Address address; };

class Search {
public:
    // Asks one computer, or with nullopt everybody in the network on all ports a host may have. Collects answers until it is destroyed.
    Search(Loop&, std::optional<Address> one);
    size_t count() const;
    std::shared_ptr<Host> take();                 // the oldest answer nobody has taken; nullptr: none

private:
    bool ask(std::optional<Address> one);
    bool collect();                               // on the network thread
    int32_t ping() const;

    std::chrono::system_clock::time_point asked_;
    Socket socket_;
    mutable std::mutex mutex_;
    std::deque<std::shared_ptr<Host>> hosts_;     // guarded by mutex_
    Loop::Watch watch_;
};
} // namespace hgn::net
