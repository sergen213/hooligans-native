#include "net/loop.h"
#include <poll.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <vector>

namespace hgn::net {
namespace {
constexpr int kLookAround = 200;                  // ms between two questions whether the game has ended
}

Loop::Loop(Hooks hooks) : hooks_(std::move(hooks)), wake_(eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK)) {}
Loop::~Loop() {
    {
        std::unique_lock lock(mutex_);
        stopping_ = true;
        wake();
        changed_.wait(lock, [&] { return !started_; });
    }
    ::close(wake_);
}
void Loop::wake() const {
    const uint64_t one = 1;
    [[maybe_unused]] const ssize_t n = ::write(wake_, &one, sizeof one);
}
bool Loop::wait(int socket, short events, int limit) const {
    for (int waited = 0; limit < 0 || waited < limit; waited += kLookAround) {
        if (hooks_.ended()) return false;
        pollfd p{socket, events, 0};
        if (poll(&p, 1, kLookAround) > 0) return true;
    }
    return false;
}

Loop::Watch Loop::watch(int socket, short events, std::function<bool()> ready) {
    bool start;
    uint32_t id;
    {
        std::lock_guard lock(mutex_);
        id = next_++;
        entries_.emplace(id, Entry{socket, events, true, std::make_shared<std::function<bool()>>(std::move(ready))});
        start = !std::exchange(started_, true);
    }
    if (start) hooks_.start_thread([this] { run(); });
    else wake();
    return {this, id};
}
void Loop::Watch::resume() {
    if (!loop_) return;
    {
        std::lock_guard lock(loop_->mutex_);
        if (const auto it = loop_->entries_.find(id_); it != loop_->entries_.end()) it->second.armed = true;
    }
    loop_->wake();
}
void Loop::Watch::stop() {
    Loop* const loop = std::exchange(loop_, nullptr);
    if (!loop) return;
    std::unique_lock lock(loop->mutex_);
    loop->entries_.erase(id_);
    loop->wake();
    if (std::this_thread::get_id() == loop->thread_) return;
    loop->changed_.wait(lock, [&, round = loop->round_] { return loop->running_ != id_ && (!loop->polling_ || loop->round_ != round); });
}

void Loop::run() {
    std::vector<pollfd> sockets;
    std::vector<uint32_t> ids;
    std::unique_lock lock(mutex_);
    thread_ = std::this_thread::get_id();
    while (!stopping_ && !hooks_.ended()) {
        sockets.assign(1, {wake_, POLLIN, 0});
        ids.assign(1, 0);
        for (const auto& [id, entry] : entries_)
            if (entry.armed) { sockets.push_back({entry.socket, entry.events, 0}); ids.push_back(id); }
        ++round_;
        polling_ = true;
        lock.unlock();
        const int found = poll(sockets.data(), nfds_t(sockets.size()), kLookAround);
        if (sockets[0].revents) { uint64_t n; [[maybe_unused]] const ssize_t r = ::read(wake_, &n, sizeof n); }
        lock.lock();
        polling_ = false;
        changed_.notify_all();
        if (found <= 0) continue;
        for (size_t i = 1; i < sockets.size(); ++i) {
            const auto it = sockets[i].revents ? entries_.find(ids[i]) : entries_.end();
            if (it == entries_.end()) continue;
            it->second.armed = false;             // before the call: resume() may come from another thread while it runs
            running_ = ids[i];
            auto ready = it->second.ready;        // the entry may go away meanwhile
            lock.unlock();
            const bool go_on = (*ready)();
            ready.reset();
            lock.lock();
            running_ = 0;
            if (const auto after = entries_.find(ids[i]); go_on && after != entries_.end()) after->second.armed = true;
            changed_.notify_all();
        }
    }
    thread_ = {};
    started_ = false;
    changed_.notify_all();
}
} // namespace hgn::net
