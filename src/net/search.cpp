#include "net/search.h"
#include "net/protocol.h"
#include <cerrno>
#include <poll.h>

namespace hgn::net {
Search::Search(Loop& loop, std::optional<Address> one) : socket_(Socket::datagrams()) {
    if (socket_ && ask(one)) watch_ = loop.watch(socket_.fd(), POLLIN, [this] { return collect(); });
}
bool Search::ask(std::optional<Address> one) {
    asked_ = std::chrono::system_clock::now();
    const Packet question = search_packet();
    if (one) { socket_.send_to(*one, question); return true; } // a failure looks like a host that does not answer
    if (!socket_.allow_broadcast()) { report("cannot search the network", errno); return false; }
    for (uint16_t port = kFirstPort; port <= kLastPort; ++port) socket_.send_to({kEverybody, port}, question);
    return true;
}
size_t Search::count() const { std::lock_guard lock(mutex_); return hosts_.size(); }
std::shared_ptr<Host> Search::take() {
    std::lock_guard lock(mutex_);
    if (hosts_.empty()) return nullptr;
    auto host = std::move(hosts_.front());
    hosts_.pop_front();
    return host;
}

// The original looks for answers only every 200 ms and takes these 200 ms off again, so its ping is a multiple of them. It also reads only
// the seconds of the clock: an answer after the full minute has a ping of about minus one minute.
int32_t Search::ping() const {
    using namespace std::chrono;
    const auto now = system_clock::now();
    const auto waited = duration_cast<milliseconds>(now - asked_) / 200ms * 200ms;
    return int32_t((waited - (floor<minutes>(now) - floor<minutes>(asked_))).count());
}
bool Search::collect() {
    Packet packet;
    Address from;
    for (ptrdiff_t n; (n = socket_.receive_from(from, packet)) >= 0;) {
        const auto answer = read_answer(std::span(packet).first(size_t(n)));
        if (!answer) continue;                     // the original puts "NETWORK ERROR" in place of what is missing, and the program crashes on it
        const auto host = std::make_shared<Host>(answer->name, answer->info, ping(), from);
        std::lock_guard lock(mutex_);
        hosts_.push_back(host);
    }
    return true;
}
} // namespace hgn::net
