#pragma once
#include <algorithm>
#include <chrono>
#include <optional>
#include "renderer/canvas.h"

namespace hgn::render {
// Lives with the display, not the device. A new canvas has not proved it can present yet.
class Presentation {
    using Time = std::chrono::steady_clock::time_point;
public:
    std::optional<Time> next_draw(bool requested, Time frame_limit) const {
        if (!retry_) return requested ? std::optional{frame_limit} : std::nullopt;
        return std::max(frame_limit, *retry_);
    }

    void finish(PresentResult result, Time now) {
        if (result == PresentResult::Presented) {
            *this = {};
            return;
        }
        // An unavailable window can stay that way indefinitely. A visible window that
        // repeatedly fails to acquire or swap must eventually get a new device.
        restart_ = result == PresentResult::Lost || (result == PresentResult::Retry && ++drops_ >= 32);
        retry_ = now + std::chrono::milliseconds(restart_ || result == PresentResult::Unavailable ? 250 : 50);
    }

    bool needs_restart() const { return restart_; }
    int attempts() const { return attempts_; }

    std::optional<Backend> restart_backend(Backend preferred, Time now) {
        if (!attempts_) deadline_ = now + std::chrono::seconds(60);
        if (now >= deadline_ || attempts_ == 6) return std::nullopt;
        restart_ = false;
        drops_ = 0;
        if (++attempts_ <= 3) return preferred;
        // Auto would keep choosing Vulkan if only its first presentation fails.
        return preferred == Backend::OpenGL ? Backend::Auto : Backend::OpenGL;
    }

private:
    std::optional<Time> retry_;
    Time deadline_{};
    int drops_ = 0, attempts_ = 0;
    bool restart_ = false;
};
} // namespace hgn::render
