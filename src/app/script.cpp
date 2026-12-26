#include "app/script.h"
#include "app/keys.h"
#include "core/log.h"
#include "formats/png.h"
#include "platform/clock.h"
#include "platform/input.h"
#include "game/game.h"
#include "game/state.h"
#include "platform/drive.h"
#include "platform/events.h"
#include "runtime/guest.h"
#include "platform/host.h"
#include <cstdlib>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <thread>

namespace fs = std::filesystem;
using namespace std::chrono_literals;
namespace hgn::app {
namespace {
std::atomic<uint64_t> g_pointer{0};
// While a script counts steps of the game, its clicks have times that follow from the script alone. With the real clock two clicks could
// become a double click on a busy computer: the game first hangs behind and then catches up.
struct InputClock {
    static constexpr uint32_t kGap = 1000;        // more than a double click may take
    static inline std::atomic<bool> counted{false};
    static inline std::atomic<uint32_t> at{0}, ahead{0}; // the counted time; how far it is before the real one
    static uint32_t now() { return counted ? at.load() : platform::get_system_up_time() + ahead; }
    static void count() { if (!counted) { at = now() + kGap; counted = true; } }
    static void pass(uint32_t ms) { at += ms; }
    static void go_on() { if (counted) { ahead = at + kGap - platform::get_system_up_time(); counted = false; } }
};
} // namespace

void script_pointer_warped(int x, int y) { g_pointer = uint64_t(uint32_t(x)) << 32 | uint32_t(y); }
bool save_picture(const Picture& p, const fs::path& file) {
    formats::Image image;
    image.width = p.width; image.height = p.height;
    image.rgba.resize(size_t(p.width) * size_t(p.height));
    for (size_t i = 0; i < image.rgba.size(); ++i) {
        uint32_t r, g, b;
        if (p.bpp == 16) {
            uint16_t v;
            std::memcpy(&v, &p.pixels[i * 2], 2);
            r = v >> 11; g = v >> 5 & 63; b = v & 31;
            r = r << 3 | r >> 2; g = g << 2 | g >> 4; b = b << 3 | b >> 2;
        } else { b = p.pixels[i * 4]; g = p.pixels[i * 4 + 1]; r = p.pixels[i * 4 + 2]; }
        image.rgba[i] = r | g << 8 | b << 16 | 0xff000000u;
    }
    std::string error;
    return formats::write_png(file, image, error);
}

ScriptResult run_script(const fs::path& file, const fs::path& out, FrameStore& frames, const std::function<bool(const fs::path&)>& save_window) {
    std::ifstream in(file);
    if (!in) return {false, "cannot read " + file.string()};
    fs::create_directories(out);
    std::string line;
    int number = 0;
    bool stopped = false, late = false;             // stopped: time passes in steps of the game, so that a run can be repeated exactly
    struct Release { ~Release() { game::set_fast(false); InputClock::go_on(); game::run_free(); } } release;
    platform::set_input_clock(&InputClock::now);
    constexpr int kStep = 83;                       // ms, a step of a mission
    const char* const factor = std::getenv("HGN_SCRIPT_PATIENCE"); // for slow runs, such as comparisons of rewritten functions
    const int patience = factor ? std::clamp(std::atoi(factor), 1, 100) : 1;
    const auto sleep = [&](int ms) {
        if (stopped) { // at least ten steps a second even on a busy computer
            const int steps = std::max(1, (ms + kStep / 2) / kStep);
            if (!game::advance(steps, (60 + steps / 10) * patience)) late = true;
            InputClock::pass(uint32_t(steps) * kStep);
            return;
        }
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(ms);
        while (std::chrono::steady_clock::now() < end && !guest::has_exited()) std::this_thread::sleep_for(std::min<std::chrono::nanoseconds>(10ms, end - std::chrono::steady_clock::now()));
    };
    const auto click = [&](int x, int y, platform::Button b) {
        platform::post_mouse_move(x, y); sleep(60);
        platform::post_mouse_button(b, true, x, y); sleep(80);
        platform::post_mouse_button(b, false, x, y); sleep(60);
    };
    while (std::getline(in, line)) {
        ++number;
        if (guest::has_exited()) return {false, std::format("line {}: the game has exited", number)};
        if (late) return {false, std::format("line {}: the stopped game did not go on", number)};
        std::istringstream s(line);
        std::string op, a;
        if (!(s >> op) || op[0] == '#') continue;
        int x = 0, y = 0;
        const auto button = [&] { std::string b; s >> b; return b == "right" ? platform::Button::Right : platform::Button::Left; };
        if (op == "wait") { s >> x; sleep(x); }
        else if (op == "move") { s >> x >> y; platform::post_mouse_move(x, y); sleep(30); }
        else if (op == "down" || op == "up") { s >> x >> y; platform::post_mouse_button(button(), op == "down", x, y); sleep(30); }
        else if (op == "click") { s >> x >> y; click(x, y, button()); }
        else if (op == "dblclick") { s >> x >> y; const auto b = button(); click(x, y, b); click(x, y, b); }
        else if (op == "drag") {
            int x1, y1, ms;
            s >> x >> y >> x1 >> y1 >> ms;
            const auto b = button();
            platform::post_mouse_move(x, y); sleep(60);
            platform::post_mouse_button(b, true, x, y); sleep(60);
            // Relative motion from wherever the game last put the pointer: map scrolling recentres it on every move.
            script_pointer_warped(x, y);
            const auto at = [] { const uint64_t v = g_pointer; return std::pair(int(int32_t(v >> 32)), int(int32_t(v))); };
            for (int i = 1, n = std::max(ms / (stopped ? kStep : 16), 1), px = 0, py = 0; i <= n; ++i) {
                const int tx = (x1 - x) * i / n, ty = (y1 - y) * i / n;
                auto [cx, cy] = at();
                cx += tx - px; cy += ty - py; px = tx; py = ty;
                script_pointer_warped(cx, cy);
                platform::post_mouse_move(cx, cy);
                sleep(16);
            }
            sleep(60);
            const auto [ex, ey] = at();
            platform::post_mouse_button(b, false, ex, ey); sleep(60);
        } else if (op == "key") {
            std::getline(s >> std::ws, a);
            const auto k = from_name(a);
            if (!k) return {false, std::format("line {}: unknown key {}", number, a)};
            platform::post_key(k->vk, k->scan, k->extended, true, false); sleep(60);
            platform::post_key(k->vk, k->scan, k->extended, false, false); sleep(60);
        } else if (op == "hold") {
            s >> a >> x;
            const auto k = from_name(a);
            if (!k) return {false, std::format("line {}: unknown key {}", number, a)};
            platform::post_key(k->vk, k->scan, k->extended, true, false);
            if (a.size() == 1) platform::post_text(a);
            sleep(x);
            platform::post_key(k->vk, k->scan, k->extended, false, false);
        } else if (op == "text") { std::getline(s >> std::ws, a); for (char c : a) { platform::post_text({&c, 1}); sleep(40); } }
        else if (op == "change") { s >> x; if (!frames.wait_change(frames.changed(), std::chrono::milliseconds(x))) return {false, std::format("line {}: the picture did not change", number)}; }
        else if (op == "stable") {
            s >> x >> y;
            const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds(y);
            for (uint64_t seen = frames.changed(); std::chrono::steady_clock::now() < end; seen = frames.changed())
                if (!frames.wait_change(seen, std::chrono::milliseconds(x))) break;
            InputClock::pass(uint32_t(x));
        } else if (op == "shot") {
            s >> a;
            Picture p;
            if (!frames.take(p)) return {false, std::format("line {}: no picture yet", number)};
            if (!save_picture(p, out / a)) return {false, "cannot write " + (out / a).string()};
        } else if (op == "window") { s >> a; if (save_window && !save_window(out / a)) return {false, "cannot save the window picture"}; }
        else if (op == "mark") { std::getline(s >> std::ws, a); log::info(log::Cat::App, "script: {} (presents {}, changed {})", a, frames.stored(), frames.changed()); }
        else if (op == "state") { for (const auto& l : game::describe(game::read_state())) log::info(log::Cat::App, "script: {}", l); }
        else if (op == "stop_at") { // FRAME SECONDS
            int seconds = 0;
            s >> x >> seconds;
            stopped = game::stop_at(x, (seconds ? seconds : 60) * patience);
            if (!stopped) return {false, std::format("line {}: step {} was missed or not reached, now {}", number, x, game::read_state().frame)};
            InputClock::count();
        }
        else if (op == "run") { stopped = false; InputClock::go_on(); game::run_free(); }
        else if (op == "pace") { s >> a; if (a != "fast" && a != "normal") return {false, std::format("line {}: pace fast or normal", number)}; game::set_fast(a == "fast"); }
        else if (op == "wait_page" || op == "wait_mission" || op == "wait_frame") {
            // wait_page NUMBER SECONDS | wait_mission SECONDS (loaded and on the screen) | wait_frame FRAME SECONDS
            int seconds = 0;
            if (op != "wait_mission") s >> x;
            s >> seconds;
            const auto end = std::chrono::steady_clock::now() + std::chrono::seconds((seconds ? seconds : 60) * patience);
            for (;;) {
                const game::GameState g = game::read_state();
                if (g.known && (op == "wait_page" ? int(g.page) == x : op == "wait_mission" ? g.in_mission && g.running : g.in_mission && g.frame >= x)) break;
                if (guest::has_exited() || std::chrono::steady_clock::now() > end) return {false, std::format("line {}: {} {} was not reached, page {} mission {} frame {}", number, op, x, int(g.page), g.mission, g.frame)};
                sleep(20);
            }
        }
        else if (op == "copy") { // a file the game wrote, by its Windows path
            std::string to;
            s >> a >> to;
            const fs::path from = platform::host_path(a, false);
            std::error_code ec;
            if (from.empty() || !fs::copy_file(from, out / to, fs::copy_options::overwrite_existing, ec)) return {false, std::format("line {}: {} does not exist", number, a)};
        } else if (op == "wait_exit") {
            s >> x;
            const auto end = std::chrono::steady_clock::now() + std::chrono::seconds((x ? x : 20) * patience);
            while (!guest::has_exited()) if (std::chrono::steady_clock::now() > end) return {false, std::format("line {}: the game did not exit", number)}; else sleep(20);
            return {true, {}};
        } else if (op == "chord") { // Ctrl+S and the like
            std::string mod;
            s >> mod >> a;
            const auto m = from_name(mod), k = from_name(a);
            if (!m || !k) return {false, std::format("line {}: unknown keys {} {}", number, mod, a)};
            platform::post_key(m->vk, m->scan, m->extended, true, false); sleep(40);
            platform::post_key(k->vk, k->scan, k->extended, true, false);
            if (m->vk == 0x11 && k->vk >= 'A' && k->vk <= 'Z') platform::post_control_char(k->vk - 'A' + 1);
            sleep(60);
            platform::post_key(k->vk, k->scan, k->extended, false, false); sleep(40);
            platform::post_key(m->vk, m->scan, m->extended, false, false); sleep(60);
        }
        else if (op == "quit") { platform::post_close(); return {true, {}}; }
        else return {false, std::format("line {}: unknown command {}", number, op)};
    }
    return {true, {}};
}
} // namespace hgn::app
