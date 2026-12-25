#include "original.h"
#include "platform/program.h"
#include "platform/sound.h"
#include "runtime/internal.h"
#include "runtime/sync.h"
#include "win32/host.h"
#include <cstdlib>
#include <fstream>
#include <unistd.h>

namespace fs = std::filesystem;
namespace hgn::platform::test {
namespace {
std::vector<uint16_t> g_shown;
class NoHost final : public win32::Host {
    void present(const win32::Frame& f) override {
        g_shown.resize(size_t(f.width) * size_t(f.height));
        std::memcpy(g_shown.data(), f.pixels, g_shown.size() * sizeof(uint16_t));
    }
    void set_cursor(uint32_t) override {}
    void warp_mouse(int, int) override {}
    int message_box(std::string_view text, std::string_view, uint32_t) override { ADD_FAILURE() << text; return 1; }
} g_host;
bool g_loaded = false;
addr g_entry = 0, g_base = 0;
std::function<void()> g_body;
uint32_t body(uint32_t) { g_body(); return 0; }
struct Folder {
    fs::path path = fs::temp_directory_path() / ("hgn-platform-" + std::to_string(::getpid()));
    ~Folder() { std::error_code ec; fs::remove_all(path, ec); }
} g_folder;
} // namespace

Text::Text(std::string_view s, uint32_t room) : at(guest::alloc(room)) {
    std::memset(guest::ptr(at), 0x5a, room);
    std::memcpy(guest::ptr(at), s.data(), s.size());
    guest::ref<char>(at + addr(s.size())) = 0;
}
const std::vector<uint16_t>& shown_by_original() { return g_shown; }
fs::path Original::saves() { return g_folder.path; }

void Original::SetUpTestSuite() {
    const char* const dir = std::getenv("HGN_GAME_DIR");
    if (!dir || !*dir) return;
    setenv("SDL_AUDIODRIVER", "none of them", 1);  // no device: the tests take the sound out of the mixers themselves
    fs::create_directories(saves() / "save");
    write_settings("[DirectDraw]\r\nScreenWidth=800\r\nScreenHeight=600\r\nBitsPerPixel=16\r\n[Source]\r\nMovie=Program\r\nName=Hooligans\r\n[Extensions]\r\nMovie=m13\r\n");
    ASSERT_TRUE(guest::init_memory());
    guest::install_signal_handlers();
    win32::Options options;
    options.game_dir = dir;
    options.overlay_dir = saves();
    win32::install(options, g_host);
    std::string error;
    const auto module = guest::load_module(fs::path(dir) / "XIIIGame.dll", true, error);
    ASSERT_TRUE(module) << error;
    g_entry = module->entry;
    g_base = module->base;
    g_loaded = true;
}
void Original::SetUp() { if (!g_loaded) GTEST_SKIP() << "HGN_GAME_DIR is not set"; }
void Original::play(std::function<void()> f) {
    g_body = [f = std::move(f)] {
        guest::call(g_entry, {g_base, 1, 1});
        auto* const program = make<Program>();
        program->window_class.value = program->title.value = copy_of("test");
        program->settings.value = copy_of("XIIIHooligans");
        program->show = 1;
        const Text information;                   // as the program describes itself: size, "XIII", a version that is new enough
        information.as<std::array<uint32_t, 8>>() = {32, 0x58494949, 0x1070000};
        original<void(addr)>(0x1000cf40)(information.at);
        ASSERT_EQ(original<int(Program*, addr, addr)>(0x1000ce30)(program, 0, 0), 0) << "InitializeRTS";
        ASSERT_EQ(initialize(program, 0, 0), Result::Success);
        f();
    };
    static const addr entry = guest::stdcall_thunk<body>("test body");
    const uint32_t threads[] = {guest::create_thread(entry, 0, 0, false, nullptr)};
    ASSERT_EQ(guest::wait_objects(threads, false, 600'000), 0u);
}
void write_settings(const std::string& text) { std::ofstream(g_folder.path / "XIIIHooligans.ini") << text; }
} // namespace hgn::platform::test
