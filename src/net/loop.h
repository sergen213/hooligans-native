#pragma once
// The one thread that waits for the network. The original has a thread for each search and for the host's answers, and lets Windows
// report the state of its connections; here all of them wait together.
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <thread>
#include <utility>

namespace hgn::net {
class Loop {
public:
    using Task = std::function<void()>;
    struct Hooks {
        std::function<void(Task)> start_thread;   // runs the task on a new thread
        std::function<void(Task)> post;           // runs the task on the game's own thread, in the order of its input
        std::function<bool()> ended;              // the game is over: nothing waits any longer
    };
    // Waits for one socket until it is destroyed. Then the function is not running and will not run again, and nobody holds the socket:
    // closing it frees its port at once.
    class Watch {
    public:
        Watch() = default;
        Watch(Watch&& other) noexcept : loop_(std::exchange(other.loop_, nullptr)), id_(other.id_) {}
        Watch& operator=(Watch&& other) noexcept { stop(); loop_ = std::exchange(other.loop_, nullptr); id_ = other.id_; return *this; }
        ~Watch() { stop(); }
        void stop();
        void resume();                            // after the function returned false
    private:
        friend Loop;
        Watch(Loop* loop, uint32_t id) : loop_(loop), id_(id) {}
        Loop* loop_ = nullptr;
        uint32_t id_ = 0;
    };

    explicit Loop(Hooks hooks);
    ~Loop();
    Loop(const Loop&) = delete;
    // `ready` runs on the network thread, without a lock. It returns whether to go on waiting.
    Watch watch(int socket, short events, std::function<bool()> ready);
    void post(Task task) const { hooks_.post(std::move(task)); }
    // Waits on the calling thread, `limit` in milliseconds, negative: until the game ends.
    bool wait(int socket, short events, int limit) const;

private:
    struct Entry { int socket; short events; bool armed; std::shared_ptr<std::function<bool()>> ready; };
    void run();
    void wake() const;

    const Hooks hooks_;
    const int wake_;                              // eventfd
    std::mutex mutex_;                            // guards everything below
    std::condition_variable changed_;
    std::map<uint32_t, Entry> entries_;
    std::thread::id thread_;
    uint32_t next_ = 1, running_ = 0;             // running_: the entry whose function is being called
    uint32_t round_ = 0;                          // counts the calls of poll
    bool started_ = false, stopping_ = false, polling_ = false;
};
} // namespace hgn::net
