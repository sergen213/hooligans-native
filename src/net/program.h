#pragma once
// The network objects of the running program. The original code keeps them in 32-bit fields, so each has a number; 0 is none.
#include "net/search.h"
#include "net/server.h"
#include <atomic>
#include <map>

namespace hgn::net {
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

struct Network {
    int32_t kind, protocol;
    std::optional<std::string> address;           // of one computer; none: everybody
    int32_t port;
    std::unique_ptr<Search> search;               // none: there is nobody to ask
};
struct Program {
    Loop loop;
    Numbers<Connection> connections;              // for ever: the program still uses a connection after its end, and so does it with hosts
    Numbers<Host> hosts;
    Numbers<Server> servers;
    Numbers<Network> networks;

    uint32_t search(std::optional<std::string> address, int32_t port) { return open_network(kTcpIp, 0, std::move(address), port); }
    uint32_t open_network(int32_t kind, int32_t protocol, std::optional<std::string> address, int32_t port);
    static constexpr int32_t kTcpIp = 2;          // the only kind of network the original implements
};
void start_program(Loop::Hooks);
Program& program();                               // after start_program()
} // namespace hgn::net
