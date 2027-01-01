#include "audio/mixer.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <gtest/gtest.h>
#include <vector>

using namespace hgn::audio;
namespace {
struct Sound {
    std::vector<int16_t> pcm;
    Voice voice;
    explicit Sound(std::vector<int16_t> samples, int rate = Mixer::kRate) : pcm(std::move(samples)) {
        voice.data = reinterpret_cast<const uint8_t*>(pcm.data()); voice.bytes = uint32_t(pcm.size() * 2);
        voice.format = {rate, 1, 16}; voice.rate = rate;
    }
};
std::vector<float> mix(Mixer& m, int frames) { std::vector<float> out(size_t(frames) * 2); m.mix(out.data(), frames); return out; }
float peak(const std::vector<float>& v) { float p = 0; for (const float x : v) p = std::max(p, std::abs(x)); return p; }
const std::vector<int16_t> kLoud(4800, 16384); // half of full scale

class SilentMixer : public testing::Test {
protected:
    static inline Mixer::Clock::time_point now;
    Mixer mixer{[] { return now; }};
    void SetUp() override {
        now = {};
        ASSERT_TRUE(SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "unavailable-audio-driver", SDL_HINT_OVERRIDE));
        std::string error;
        const bool opened = mixer.open("", error);
        SDL_ResetHint(SDL_HINT_AUDIO_DRIVER);
        ASSERT_FALSE(opened);
    }
};
} // namespace

TEST_F(SilentMixer, ClickAndSpeechFinishAtTheirOwnRatesWithoutMixing) {
    using namespace std::chrono_literals;
    Sound click(kLoud), speech(std::vector<int16_t>(22050), 22050);
    mixer.add(&click.voice);
    mixer.add(&speech.voice);
    now += 5s;
    { auto l = mixer.lock(click.voice); mixer.start(click.voice); }
    { auto l = mixer.lock(speech.voice); mixer.start(speech.voice); }
    now += 50ms;
    {
        auto l = mixer.lock(click.voice);
        EXPECT_TRUE(click.voice.playing);
        EXPECT_DOUBLE_EQ(click.voice.position, 2400);
    }
    now += 50ms;
    {
        auto l = mixer.lock(click.voice);
        EXPECT_FALSE(click.voice.playing);
        EXPECT_DOUBLE_EQ(click.voice.position, 0);
    }
    {
        auto l = mixer.lock(speech.voice);
        EXPECT_TRUE(speech.voice.playing);
        EXPECT_DOUBLE_EQ(speech.voice.position, 2205);
    }
    now += 900ms;
    { auto l = mixer.lock(speech.voice); EXPECT_FALSE(speech.voice.playing); }
    mixer.remove(&click.voice);
    mixer.remove(&speech.voice);
}

TEST_F(SilentMixer, LoopsWrapAndBothKindsOfPauseExcludeElapsedTime) {
    using namespace std::chrono_literals;
    Sound loop(kLoud);
    loop.voice.playing = loop.voice.looping = true;
    now += 25ms;
    mixer.add(&loop.voice);
    now += 325ms;
    mixer.set_paused(true);
    now += 2s;
    {
        auto l = mixer.lock(loop.voice);
        EXPECT_TRUE(loop.voice.playing);
        EXPECT_DOUBLE_EQ(loop.voice.position, 1200);
    }
    now += 25ms;
    mixer.set_paused(false);
    now += 25ms;
    {
        auto l = mixer.lock(loop.voice);
        EXPECT_DOUBLE_EQ(loop.voice.position, 2400);
        loop.voice.playing = false;
    }
    now += 75ms;
    { auto l = mixer.lock(loop.voice); mixer.start(loop.voice); }
    now += 25ms;
    { auto l = mixer.lock(loop.voice); EXPECT_DOUBLE_EQ(loop.voice.position, 3600); }
    mixer.remove(&loop.voice);
}

TEST_F(SilentMixer, ManualMixingDoesNotConsumeWallTime) {
    using namespace std::chrono_literals;
    Sound sound(kLoud);
    mixer.add(&sound.voice);
    { auto l = mixer.lock(); mixer.start(sound.voice); }
    now += 1s;
    mix(mixer, 480);
    {
        auto l = mixer.lock();
        EXPECT_TRUE(sound.voice.playing);
        EXPECT_DOUBLE_EQ(sound.voice.position, 480);
    }
    mixer.remove(&sound.voice);
}

TEST(Mixer, ASoundStartsAtTheUsersVolumeFromItsFirstSample) {
    for (const auto& [effects, level] : {std::pair{100, 0.5f}, {50, 0.25f}, {0, 0.f}}) {
        Mixer m;
        Sound s(kLoud);
        m.set_volumes(100, 100, effects);
        m.add(&s.voice);
        { auto l = m.lock(); m.start(s.voice); }
        const auto out = mix(m, 480);
        EXPECT_NEAR(peak(out), level, 1e-4) << effects;
        EXPECT_NEAR(out[0], level, 1e-4) << effects;
        m.remove(&s.voice);
    }
}

TEST(Mixer, GroupsHaveTheirOwnVolume) {
    Mixer m;
    Sound music(kLoud);
    music.voice.group = Group::Music;
    m.set_volumes(50, 40, 0);
    m.add(&music.voice);
    { auto l = m.lock(); m.start(music.voice); }
    EXPECT_NEAR(peak(mix(m, 480)), 0.1f, 1e-4);
    m.remove(&music.voice);
}

TEST(Mixer, TheGamesOwnVolumeMultipliesTheUsers) {
    Mixer m;
    Sound music(kLoud);
    music.voice.group = Group::Music;
    m.set_volumes(100, 50, 100);
    m.set_device_volume(0.5f);
    m.add(&music.voice);
    { auto l = m.lock(); m.start(music.voice); }
    EXPECT_NEAR(peak(mix(m, 480)), 0.125f, 1e-4);
    m.remove(&music.voice);
}

TEST(Mixer, ASoundEndsAndALoopGoesOn) {
    Mixer m;
    Sound once(std::vector<int16_t>(100, 16384)), loop(std::vector<int16_t>(100, 8192));
    loop.voice.looping = true;
    m.add(&once.voice); m.add(&loop.voice);
    { auto l = m.lock(); m.start(once.voice); m.start(loop.voice); }
    mix(m, 480);
    EXPECT_FALSE(once.voice.playing);
    EXPECT_TRUE(loop.voice.playing);
    EXPECT_NEAR(peak(mix(m, 480)), 0.25f, 1e-4);
    m.remove(&once.voice); m.remove(&loop.voice);
}

TEST(Mixer, TooManyLoudSoundsStayInRange) {
    Mixer m;
    Sound a(std::vector<int16_t>(480, 32767)), b = a;
    b.voice.data = reinterpret_cast<const uint8_t*>(b.pcm.data());
    m.add(&a.voice); m.add(&b.voice);
    { auto l = m.lock(); m.start(a.voice); m.start(b.voice); }
    EXPECT_LE(peak(mix(m, 480)), 1.f);
    m.remove(&a.voice); m.remove(&b.voice);
}
