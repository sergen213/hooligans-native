#pragma once
// Setting speed_keys, not in the original: a pause that leaves the city in view, and keys for the speed. Only for a player who is alone; in a
// network match all computers keep the same pace.
#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <optional>

namespace hgn::play::pace_keys {
void install();
inline bool is_installed = false;

// The stages on the scale of the slider on the page OPTIONS: from one of its ends to the other, the usual speed in the middle.
// The steps then take 158, 115, 83, 44 and 23 ms.
inline constexpr std::array<int32_t, 5> kStages{5, 31, 50, 84, 100};
constexpr int32_t faster(int32_t speed) {         // the next stage; at the end the last one
    const auto next = std::ranges::upper_bound(kStages, speed);
    return next == kStages.end() ? kStages.back() : *next;
}
constexpr int32_t slower(int32_t speed) {
    const auto next = std::ranges::lower_bound(kStages, speed);
    return next == kStages.begin() ? kStages.front() : *std::prev(next);
}
constexpr int32_t stage_number(int32_t stage) { return int32_t(std::ranges::find(kStages, stage) - kStages.begin()) + 1; }

// What the player has chosen with the keys. It holds until he goes back, or moves the slider.
class Choice {
    std::optional<int32_t> speed_;
    int32_t slider_ = 0;
public:
    constexpr int32_t speed(int32_t slider) {
        if (slider != slider_) speed_.reset();
        slider_ = slider;
        return speed_.value_or(slider);
    }
    constexpr void choose(int32_t speed) { speed_ = speed; }
    constexpr void go_back() { speed_.reset(); }
};
} // namespace hgn::play::pace_keys
