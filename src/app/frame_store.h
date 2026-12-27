#pragma once
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <vector>
#include "game/scene.h"
#include "game/zoom.h"
#include "platform/host.h"

namespace hgn::app {
// Latest complete guest picture, RGB565 or XRGB8888. The guest thread stores, the main thread takes; neither waits for
// the other longer than one copy.
struct Picture { std::vector<uint8_t> pixels; int width = 0, height = 0, bpp = 16; uint64_t sequence = 0; game::Scene scene; game::Layers layers; int pitch() const { return width * bpp / 8; } };

class FrameStore {
public:
    // Returns false when everything equals the previous picture, so unchanged frames are not counted as content.
    bool store(const platform::Frame&, const game::Scene& = {}, const game::Layers& = {});
    // Swaps the newest picture into out if it is newer than out.sequence.
    bool take(Picture& out);
    uint64_t stored() const { return stored_; }   // presents by the game
    uint64_t changed() const { return changed_; } // presents with different content
    bool wait_change(uint64_t after_changed, std::chrono::milliseconds);
    bool wait_taken(std::chrono::microseconds);   // until the newest picture has been taken
private:
    std::mutex mutex_;
    std::condition_variable cv_;
    Picture latest_;
    uint64_t taken_ = 0;                          // sequence
    std::atomic<uint64_t> stored_{0}, changed_{0};
};
} // namespace hgn::app
