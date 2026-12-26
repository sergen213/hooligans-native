// The Windows mixer device as a program sees it: every call goes through the guest's entry points on a guest thread.
#include "compare/win32/sound.h"
#include "compare/win32/internal.h"
#include <SDL3/SDL.h>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <gtest/gtest.h>
#include <unistd.h>
using namespace hgn::win32;
namespace fs = std::filesystem;

namespace {
constexpr uint32_t kFull = 0xffff, kVolume = 0x50030001;
const std::function<void()>* g_body = nullptr;
void enter(Call&) { (*g_body)(); }

class MixerDevice : public testing::Test {
protected:
    static inline fs::path folder_;
    static void SetUpTestSuite() {
        setenv("SDL_AUDIODRIVER", "dummy", 1); // the first volume opens the sound output
        folder_ = fs::temp_directory_path() / ("hgn-mixer-" + std::to_string(getpid()));
        fs::create_directories(folder_);
        use_machine_code();
        g_options.overlay_dir = folder_;
        register_mixer();
        sound_mixer(); // here, because SDL keeps data for each thread that it does not know to have ended
    }
    static void TearDownTestSuite() { hgn::platform::close_sound_output(); SDL_Quit(); fs::remove_all(folder_); }
    fs::path file_ = folder_ / "volume.txt";
    addr block_ = alloc(256); // in guest memory: what the program passes
    ~MixerDevice() override { hgn::guest::free(block_); fs::remove(file_); }

    static void on_guest_thread(const std::function<void()>& body) {
        g_body = &body;
        const uint32_t h = create_thread(make_thunk("test", &enter, 4), 0, 0, false, nullptr);
        const uint32_t hs[] = {h};
        ASSERT_EQ(wait_objects(hs, false, 5000), 0u);
        handles().close(h);
    }
    static uint32_t winmm(const char* name, std::initializer_list<uint32_t> args) { return call(find_export("winmm", name), args); }
    uint32_t& word(uint32_t offset) const { return ref<uint32_t>(block_ + offset); }
    uint32_t open() const { EXPECT_EQ(winmm("mixerOpen", {block_, 0, 0, 0, 0}), 0u); return word(0); }
    // MIXERCONTROLDETAILS for one control, with its values behind it.
    uint32_t details(const char* name, uint32_t mixer, uint32_t control, uint32_t channels) const {
        word(0) = 24; word(4) = control; word(8) = channels; word(12) = 0; word(16) = 4; word(20) = block_ + 64;
        return winmm(name, {mixer, block_, 0x80000000});
    }
    void set(uint32_t mixer, uint32_t control, uint32_t value) const { word(64) = value; EXPECT_EQ(details("mixerSetControlDetails", mixer, control, 1), 0u); }
    uint32_t get(uint32_t mixer, uint32_t control) const { word(64) = 0xdead; EXPECT_EQ(details("mixerGetControlDetailsA", mixer, control, 1), 0u); return word(64); }
};
} // namespace

TEST_F(MixerDevice, VolumesSurviveCloseAndOpen) {
    on_guest_thread([&] {
        uint32_t mixer = open();
        EXPECT_EQ(get(mixer, 0), kFull); EXPECT_EQ(get(mixer, 1), kFull);
        set(mixer, 0, 0x8000); set(mixer, 1, 0x1234);
        EXPECT_EQ(winmm("mixerClose", {mixer}), 0u);
        mixer = open();
        EXPECT_EQ(get(mixer, 0), 0x8000u); EXPECT_EQ(get(mixer, 1), 0x1234u);
        set(mixer, 0, 0x12345);                                   // more than full
        EXPECT_EQ(get(mixer, 0), kFull);
        set(mixer, 1, kFull);
        winmm("mixerClose", {mixer});
    });
}
TEST_F(MixerDevice, NothingIsWrittenWithoutAChange) {
    on_guest_thread([&] { const uint32_t mixer = open(); get(mixer, 0); winmm("mixerClose", {mixer}); });
    EXPECT_FALSE(fs::exists(file_));
}
TEST_F(MixerDevice, DamagedFileIsIgnored) {
    std::ofstream(file_) << "loud";
    on_guest_thread([&] { const uint32_t mixer = open(); EXPECT_EQ(get(mixer, 0), kFull); EXPECT_EQ(get(mixer, 1), kFull); winmm("mixerClose", {mixer}); });
}
TEST_F(MixerDevice, FindsTheCdLineAndItsControl) { // the way a program looks for a volume control
    on_guest_thread([&] {
        const uint32_t mixer = open();
        std::memset(ptr(block_), 0, 256);
        word(0) = 168; word(0x18) = 0x1005;                        // MIXERLINE for the component "compact disc"
        ASSERT_EQ(winmm("mixerGetLineInfoA", {mixer, block_, 3}), 0u);
        const uint32_t line = word(0x0c);
        EXPECT_EQ(line, 1u); EXPECT_EQ(word(0x24), 1u);
        const addr control = alloc(148);
        word(0) = 24; word(4) = line; word(8) = kVolume; word(12) = 1; word(16) = 148; word(20) = control;
        ASSERT_EQ(winmm("mixerGetLineControlsA", {mixer, block_, 2}), 0u);
        EXPECT_EQ(ref<uint32_t>(control + 4), line);
        EXPECT_EQ(ref<uint32_t>(control + 0x64), 0u); EXPECT_EQ(ref<uint32_t>(control + 0x68), kFull);
        hgn::guest::free(control);
        winmm("mixerClose", {mixer});
    });
}
TEST_F(MixerDevice, WrongArgumentsAreRefused) {
    on_guest_thread([&] {
        EXPECT_NE(winmm("mixerOpen", {block_, 5, 0, 0, 0}), 0u);
        const uint32_t mixer = open();
        EXPECT_NE(details("mixerGetControlDetailsA", mixer, 2, 1), 0u);
        EXPECT_NE(details("mixerSetControlDetails", mixer, 7, 1), 0u);
        word(0) = 168; word(0x0c) = 9;
        EXPECT_NE(winmm("mixerGetLineInfoA", {mixer, block_, 2}), 0u);
        EXPECT_NE(winmm("mixerClose", {mixer + 1}), 0u);
        winmm("mixerClose", {mixer});
    });
}
TEST_F(MixerDevice, ManyChannelsStayInsideTheProgramsMemory) {
    on_guest_thread([&] {
        const uint32_t mixer = open();
        word(64) = word(68) = word(72) = 0xabcdef;
        EXPECT_EQ(details("mixerGetControlDetailsA", mixer, 0, 1000), 0u);
        EXPECT_EQ(word(64), kFull); EXPECT_EQ(word(68), kFull); EXPECT_EQ(word(72), 0xabcdefu);
        winmm("mixerClose", {mixer});
    });
}
