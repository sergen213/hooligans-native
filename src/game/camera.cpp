// See docs/input-analysis.md, "Camera".
#include "game/camera.h"
#include "game/patch_set.h"
#include "base/resources.h"
#include "play/running.h"

namespace hgn::game {
namespace {
int g_percent = 100;
guest::addr g_original_speed = 0;
// Scroll speed of the running level, read up to four times per tick.
void scroll_speed(guest::Call& c) { c.r.eax = uint32_t(scaled_scroll(int(guest::thiscall(g_original_speed, c.r.ecx)), g_percent)); }
} // namespace

bool install_camera(const Settings& s) {
    bool ok = true;
    // Pointer entering one of the four strips: answer "not handled", as the original does, without starting to scroll.
    base::ScrollField::is_used = s.edge_scroll;
    if (!s.edge_scroll) // the same for the original function
        ok = apply("edge scrolling", {{"hooligans", 0x447310, {0x8b, 0xc1, 0x8b, 0x0d, 0xa8, 0x60, 0x54, 0x00}, {0x32, 0xc0, 0xc2, 0x04, 0x00}}});
    g_percent = std::clamp(s.scroll_speed, 10, 1000);
    if (g_percent != 100) {
        play::running::scaled_scroll = [](int32_t speed) { return int32_t(scaled_scroll(speed, g_percent)); };
        if (!apply("the scroll speed", {{"hooligans", 0x409910, {0x8b, 0x0d, 0xb4, 0x5f, 0x54, 0x00, 0xe9}, {}}})) return false;
        if (!g_original_speed) g_original_speed = guest::hook(mapped("hooligans", 0x409910), "scroll speed", &scroll_speed, 0, 6);
        ok = ok && g_original_speed;
    }
    return ok;
}
} // namespace hgn::game
