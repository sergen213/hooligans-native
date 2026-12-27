#include "app/frame_store.h"
#include <cstring>

namespace hgn::app {
bool FrameStore::store(const platform::Frame& f, const game::Scene& scene, const game::Layers& layers) {
    ++stored_;
    std::lock_guard l(mutex_);
    const size_t row = size_t(f.width) * size_t(f.bpp / 8);
    bool different = latest_.width != f.width || latest_.height != f.height || latest_.bpp != f.bpp;
    if (different) { latest_.pixels.assign(row * size_t(f.height), 0); latest_.width = f.width; latest_.height = f.height; latest_.bpp = f.bpp; }
    for (int y = 0; y < f.height; ++y) {
        uint8_t* to = latest_.pixels.data() + size_t(y) * row;
        const uint8_t* from = f.pixels + ptrdiff_t(y) * f.pitch;
        if (!different && std::memcmp(to, from, row) == 0) continue;
        different = true;
        std::memcpy(to, from, row);
    }
    if (!different && latest_.scene == scene && latest_.layers == layers) return false;
    latest_.scene = scene;
    latest_.layers = layers;
    latest_.sequence = ++changed_;
    cv_.notify_all();
    return true;
}
bool FrameStore::take(Picture& out) {
    std::lock_guard l(mutex_);
    if (latest_.sequence == out.sequence) return false;
    out = latest_; // same size after the first frame, so no allocation
    taken_ = latest_.sequence;
    cv_.notify_all();
    return true;
}
bool FrameStore::wait_taken(std::chrono::microseconds t) {
    std::unique_lock l(mutex_);
    return cv_.wait_for(l, t, [&] { return taken_ == latest_.sequence; });
}
bool FrameStore::wait_change(uint64_t after, std::chrono::milliseconds t) {
    std::unique_lock l(mutex_);
    return cv_.wait_for(l, t, [&] { return latest_.sequence > after; });
}
} // namespace hgn::app
