#include <gtest/gtest.h>
#include "renderer/presentation.h"

namespace hgn::render {
namespace {
using namespace std::chrono_literals;
constexpr auto start = std::chrono::steady_clock::time_point{1s};

TEST(Presentation, RetriesDroppedStaticPictureWithoutSpinning) {
    Presentation p;
    p.finish(PresentResult::Retry, start); // no further requests: the guest keeps sending the same pixels
    const auto retry = p.next_draw(false, start);
    ASSERT_TRUE(retry);
    EXPECT_GT(*retry, start);
    EXPECT_LT(*retry, start + 1s);
    EXPECT_EQ(p.next_draw(true, start), retry); // an event or an uncapped benchmark must not busy-loop either
    EXPECT_EQ(p.next_draw(false, start + 1s), start + 1s); // respect a slower frame limiter
    p.finish(PresentResult::Retry, *retry);
    const auto second = p.next_draw(false, start);
    ASSERT_TRUE(second);
    EXPECT_GT(*second, *retry);
    EXPECT_FALSE(p.needs_restart());
    p.finish(PresentResult::Presented, *second);
    EXPECT_FALSE(p.next_draw(false, start));
    EXPECT_EQ(p.next_draw(true, *second), second);
}

TEST(Presentation, HiddenWindowDoesNotExhaustRecoveryButRepeatedVisibleDropsDo) {
    Presentation p;
    auto now = start;
    for (int i = 0; i < 100; ++i) {
        p.finish(PresentResult::Unavailable, now);
        ASSERT_FALSE(p.needs_restart());
        const auto next = p.next_draw(false, now);
        ASSERT_TRUE(next);
        ASSERT_GT(*next, now);
        now = *next;
    }
    for (int i = 0; i < 100 && !p.needs_restart(); ++i) {
        p.finish(PresentResult::Retry, now);
        now += 150ms;
    }
    EXPECT_TRUE(p.needs_restart());
    EXPECT_TRUE(p.next_draw(false, now));
}

TEST(Presentation, RecreatedVulkanThatNeverPresentsFallsBackThenStops) {
    for (Backend preferred : {Backend::Auto, Backend::Vulkan}) {
        Presentation p;
        auto now = start;
        bool tried_gl = false, stopped = false;
        for (int i = 0; i < 10; ++i) {
            // Every construction succeeds. Only the first swap on each new canvas fails.
            p.finish(PresentResult::Lost, now);
            ASSERT_TRUE(p.needs_restart());
            const auto next = p.next_draw(false, now);
            ASSERT_TRUE(next);
            ASSERT_GT(*next, now);
            now = *next;
            const auto backend = p.restart_backend(preferred, now);
            if (!backend) { stopped = true; break; }
            if (tried_gl) { EXPECT_EQ(*backend, Backend::OpenGL); }
            tried_gl |= *backend == Backend::OpenGL;
        }
        EXPECT_TRUE(tried_gl);
        EXPECT_TRUE(stopped);
    }
}

TEST(Presentation, OnlyAPresentResetsTheRecoveryDeadline) {
    Presentation p;
    p.finish(PresentResult::Lost, start);
    ASSERT_TRUE(p.restart_backend(Backend::Vulkan, start + 1s));
    p.finish(PresentResult::Retry, start + 2s);
    p.finish(PresentResult::Lost, start + 62s);
    EXPECT_FALSE(p.restart_backend(Backend::Vulkan, start + 63s));

    Presentation recovered;
    recovered.finish(PresentResult::Lost, start);
    ASSERT_TRUE(recovered.restart_backend(Backend::Vulkan, start + 1s));
    recovered.finish(PresentResult::Presented, start + 2s);
    recovered.finish(PresentResult::Lost, start + 62s);
    EXPECT_EQ(recovered.restart_backend(Backend::Vulkan, start + 63s), Backend::Vulkan);
}
} // namespace
} // namespace hgn::render
