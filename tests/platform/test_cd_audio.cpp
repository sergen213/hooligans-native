// Music: the same requests for the original's MCI device and for ours, with the sound of both compared sample by sample.
#include "audio/mixer.h"
#include "original.h"
#include "platform/cd_audio.h"
#include "platform/pixels.h"
#include "platform/sound.h"
#include "compare/win32/sound.h"
#include <random>

namespace hgn::platform::test {
TEST_F(Original, Music) {
    play([] {
        audio::Mixer ours;
        set_mixer(&ours);
        load_volumes();
        audio::Mixer& theirs = win32::sound_mixer();
        std::mt19937 random(11);
        std::vector<float> a(2 * 4096), b(a.size());
        ASSERT_GT(original<uint32_t()>(0x10018f60)(), 0u) << "no music in this copy of the game";
        ASSERT_EQ(playing_cd_audio(), 1u);
        for (int i = 0; i < 1500; ++i) {
            const std::string step = "step " + std::to_string(i);
            switch (random() % 9) {
            case 0: {
                const uint32_t from = random() % 11, to = random() % 12;
                ASSERT_EQ(original<bool(uint32_t, uint32_t)>(0x10018bb0)(from, to), play_cd_audio(from, to)) << step << " " << from << " " << to;
                break;
            }
            case 1: if (i % 3 == 0) { ASSERT_EQ(original<bool()>(0x10018ec0)(), stop_cd_audio()) << step; } break;
            case 2: ASSERT_EQ(original<bool()>(0x10018f00)(), pause_cd_audio()) << step; break;
            case 3: case 4: ASSERT_EQ(original<bool()>(0x10018f20)(), resume_cd_audio()) << step; break;
            case 5: {
                const int v = int(random() % 140) - 120;
                ASSERT_EQ(original<int(int)>(0x100191e0)(v), set_cd_audio_volume(v)) << v;
                ASSERT_EQ(original<int()>(0x10019110)(), get_cd_audio_volume()) << v;
                break;
            }
            case 6: {
                const int v = int(random() % 140) - 120;
                ASSERT_EQ(original<int(int)>(0x10019370)(v), set_master_volume(v)) << v;
                ASSERT_EQ(original<int()>(0x100192a0)(), get_master_volume()) << v;
                break;
            }
            default:
                // Now and then a jump to shortly before the end of the track, so that the next one follows
                for (int k = random() % 6 ? 1 : 12000; k; --k) { theirs.mix(a.data(), int(a.size() / 2)); ours.mix(b.data(), int(b.size() / 2)); if (a != b) break; }
                ASSERT_TRUE(a == b) << step;
            }
            ASSERT_EQ(original<uint32_t()>(0x10018f60)(), playing_cd_audio()) << step;
        }
        set_master_volume(-50);
        save_volumes();
        EXPECT_TRUE(std::filesystem::exists(saves() / "volume.txt"));
        for (int i = 0; i < 3000; ++i) {
            const auto x = int32_t(random()) >> random() % 31, y = int32_t(random()) >> random() % 31, z = (int32_t(random()) >> random() % 31) | 1;
            if (std::abs(int64_t(x) * y / z) < INT32_MAX) { ASSERT_EQ(original<int(int, int, int)>(0x10019430)(x, y, z), scaled(x, y, z)); }
        }
    });
}
} // namespace hgn::platform::test
