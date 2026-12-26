#include "original.h"
#include "audio/mixer.h"
#include "platform/archive.h"
#include "platform/sound.h"
#include "platform/text.h"
#include "compare/win32/sound.h"
#include <algorithm>
#include <random>
#include <vector>

using namespace hgn;
using namespace hgn::platform;
using namespace hgn::platform::test;

namespace {
// Like the archives of the RIP version: the entry is there, but filled with zeros.
TEST_F(Original, RemovedSoundsAreSilent) {
    play([] {
        static audio::Mixer mixer;
        set_mixer(&mixer);
        const Text file("C:\\Hooligans\\removed.x13"), removed("removed.wav"), damaged("damaged.wav"), data("", 3000), out;
        Archive* const written = create_compound(file);
        ASSERT_TRUE(written);
        for (const auto& [name, fill] : {std::pair<const char*, int>{removed, 0}, {damaged, 'x'}}) {
            std::memset(static_cast<char*>(data), fill, 3000);
            const addr entry = append_compound(written, name, &out.as<int32_t>());
            ASSERT_TRUE(entry);
            write_file(entry, static_cast<char*>(data), 3000, &out.as<uint32_t>());
            ASSERT_TRUE(update_compound(written, 3000));
        }
        close_compound(written);
        ASSERT_TRUE(set_compound(open_compound(file, false)));
        Sound* const s = load_sound(removed);
        ASSERT_TRUE(s);
        EXPECT_EQ(get_sound_size(s), 3000u);
        EXPECT_TRUE(play_sound(s, 1));
        EXPECT_TRUE(playing_sound(s));
        std::vector<float> heard(960);
        mixer.mix(heard.data(), 480);
        EXPECT_TRUE(std::ranges::all_of(heard, [](float v) { return v == 0; }));
        destroy_sound(s);
        EXPECT_EQ(load_sound(damaged), nullptr) << "as in the original";
    });
}
// Both play into a mixer without a device, and the mixed sound must be equal.
TEST_F(Original, Sounds) {
    play([] {
        static audio::Mixer mixer;
        set_mixer(&mixer);
        audio::Mixer& theirs = win32::sound_mixer();
        const Text archive("resource"), name, out;
        const addr x = original<addr(const char*, bool)>(0x1001a5e0)(archive, false);
        original<addr(addr)>(0x1001a590)(x);
        Archive* const y = set_compound(open_compound(archive, false));
        ASSERT_TRUE(x && y);

        std::vector<std::string> names;
        for (const auto& e : y->list()) if (std::string_view(e.name).ends_with(".wav")) names.push_back(e.name);
        ASSERT_GT(names.size(), 50u);
        std::mt19937 random(3);
        std::ranges::shuffle(names, random);
        names.resize(50);
        names.insert(names.begin(), {"missing", "a", "x.bmp"});
        const auto load = original<Sound*(const char*)>(0x10015830);
        const auto duplicate = original<Sound*(Sound*)>(0x10015bf0);
        std::vector<std::pair<Sound*, Sound*>> sounds;
        for (const std::string& n : names) {
            put(name, random() % 2 ? n.substr(0, n.rfind('.')) : n);
            Sound *const p = load(name), *const q = load_sound(name);
            ASSERT_EQ(p != nullptr, q != nullptr) << n;
            if (p) sounds.emplace_back(p, q);
        }
        ASSERT_EQ(sounds.size(), 50u);
        const auto both = [&]<class R, class... A>(R (*ours)(Sound*, A...), addr at, std::pair<Sound*, Sound*> s, A... args) {
            EXPECT_EQ(original<R(Sound*, A...)>(at)(s.first, args...), ours(s.second, args...)) << std::hex << at;
        };
        const auto get = [&]<class R>(R (*ours)(const Sound*), addr at, std::pair<Sound*, Sound*> s) { EXPECT_EQ(original<R(const Sound*)>(at)(s.first), ours(s.second)) << std::hex << at; };
        std::vector<float> a(960), b(960);
        size_t heard = 0;
        for (int step = 0; step < 4000; ++step) {
            const auto s = random() % 50 ? sounds[random() % sounds.size()] : std::pair<Sound*, Sound*>{};
            const int32_t value = int32_t(random() % 260) - 130;
            switch (random() % 11) {
            case 0: case 1: both(&play_sound, 0x10015ec0, s, int32_t(random() % 3) - 1); break;
            case 2: both(&stop_sound, 0x10015f40, s); break;
            case 3: both(&pause_sound, 0x10016030, s); break;
            case 4: both(&resume_sound, 0x10016080, s); break;
            case 5: both(&set_sound_volume, 0x10016170, s, value / (value < 0 ? 5 : 1)); break;
            case 6: both(&set_sound_pan, 0x10016240, s, value); break;
            case 7: both(&set_sound_position, 0x10015e60, s, int32_t(random() % 100'000)); break;
            case 8:
                if (Sound* const p = duplicate(s.first)) sounds.emplace_back(p, duplicate_sound(s.second));
                else EXPECT_EQ(duplicate_sound(s.second), nullptr);
                break;
            case 9:
                if (!s.first || sounds.size() < 30) break;
                std::erase(sounds, s);
                original<void(Sound*)>(0x10015dc0)(s.first);
                destroy_sound(s.second);
                break;
            default:
                get(&playing_sound, 0x10015fe0, s); get(&get_sound_size, 0x100160f0, s); get(&get_sound_position, 0x10015e00, s); get(&get_sound_volume, 0x10016110, s); get(&get_sound_pan, 0x100161e0, s);
            }
            theirs.mix(a.data(), 480);
            mixer.mix(b.data(), 480);
            ASSERT_EQ(a, b) << "step " << step;
            heard += std::ranges::any_of(a, [](float v) { return v != 0; });
        }
        EXPECT_GT(heard, 3000u);
    });
}
} // namespace
