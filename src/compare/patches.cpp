#include "compare/patches.h"
#include "compare/crash_guards.h"
#include "compare/patch_set.h"
#include "game/camera.h"
#include "game/game.h"
#include "game/viewport.h"
#include "platform/graphic.h"
#include <algorithm>
#include <cmath>

namespace hgn::game {
namespace {
using guest::addr;
// ---- size of the picture. See docs/rendering-analysis.md, "Picture size".
addr g_scratch = 0, g_graphic_size = 0;
bool g_original = false;                              // graphics are those of XIIIGame.dll

Size graphic_size(addr graphic) {
    if (!g_original) {
        const auto* const g = guest::ptr<const platform::Graphic>(graphic);
        return g ? Size{g->width, g->height} : Size{};
    }
    guest::call(g_graphic_size, {graphic, g_scratch, g_scratch + 4});
    return {guest::ref<int>(g_scratch), guest::ref<int>(g_scratch + 4)};
}
// Stands in for GraphicToGraphic(source, target, position) where the map picture goes behind the menus. The original
// copies a picture made for this very size; here the largest one is enlarged until it covers the target, its shape kept.
void cover(guest::Call& c) {
    const addr source = c.args[0], target = c.args[1];
    const Size from = graphic_size(source), to = graphic_size(target);
    if (from.width <= 0 || from.height <= 0 || to.width <= 0 || to.height <= 0) return;
    const double scale = std::max(double(to.width) / from.width, double(to.height) / from.height);
    const int w = std::min(from.width, int(std::lround(to.width / scale))), h = std::min(from.height, int(std::lround(to.height / scale)));
    if (!g_original) {
        const platform::Rect part = platform::Rect{0, 0, w, h}.moved((from.width - w) / 2, (from.height - h) / 2);
        platform::copy_pixels(*guest::ptr<const platform::Graphic>(source), part, *guest::ptr<platform::Graphic>(target), {0, 0, to.width, to.height});
        return;
    }
    int* rect = guest::ptr<int>(g_scratch);          // two RECTs: target, source
    rect[0] = rect[1] = 0; rect[2] = to.width; rect[3] = to.height;
    rect[4] = (from.width - w) / 2; rect[5] = (from.height - h) / 2; rect[6] = rect[4] + w; rect[7] = rect[5] + h;
    constexpr uint32_t kBlt = 0x14, kWait = 0x01000000;
    guest::call(guest::ref<addr>(guest::ref<addr>(target) + kBlt), {target, g_scratch, source, g_scratch + 16, kWait, 0});
}

// ---- camera and pointer
int g_percent = 100;
addr g_original_speed = 0, g_follow_mouse = 0;
// Scroll speed of the running level, read up to four times per tick.
void scroll_speed(guest::Call& c) { c.r.eax = uint32_t(scaled_scroll(int(guest::thiscall(g_original_speed, c.r.ecx)), g_percent)); }
void follow_mouse(guest::Call& c) {               // in a mission a sprite follows the mouse (class HGMouse)
    constexpr addr kInvisible = 0xb8;
    guest::thiscall(g_follow_mouse, c.r.ecx);
    guest::ref<uint8_t>(c.r.ecx + kInvisible) = 1;
}
} // namespace

bool patch_viewport(const Settings& s) {
    // The three sizes the original offers already work without any change.
    if (s.aspect == Aspect::Original && (s.game_height == 480 || s.game_height == 600 || s.game_height == 768)) return true;
    g_original = guest::find_module("xiiigame") != nullptr;
    constexpr addr kCover = 0x423ca5;
    const addr graphic_to_graphic = guest::make_thunk("menu background", &cover, 0);
    if (!g_scratch) g_scratch = guest::alloc(32);
    if (!graphic_to_graphic || !g_scratch) return false;
    if (g_original) g_graphic_size = mapped("xiiigame", 0x1000fb00);
    const uint32_t r = graphic_to_graphic - (kCover + 5);
    return apply("the picture size", {
        // The engine rounds the size from the configuration file down to its own table: jump over the table.
        {"xiiigame", 0x100055bc, {0x81, 0xf9, 0x40, 0x06, 0x00, 0x00, 0x0f, 0x8d, 0x02, 0x01, 0x00, 0x00},
                                 {0xe9, 0x1d, 0x01, 0x00, 0x00, 0x90}},
        {"xiiigame", 0x100056de, {0xa0}, {}},
        {"xiiigame", 0x1000fb00, {0x83, 0xec, 0x7c, 0x53, 0x8b, 0x9c, 0x24, 0x88, 0x00, 0x00, 0x00}, {}},
        // The menus are 640x480 and get their offset only for widths 800 and 1024: compute (size - 640x480) / 2.
        {"hooligans", 0x4244ee, {0x8b, 0x81, 0xa8, 0, 0, 0, 0x3d, 0x20, 0x03, 0, 0, 0x75, 0x16, 0xc7, 0x05, 0xb8, 0x5f, 0x54, 0, 0x50, 0, 0, 0,
                                 0xc7, 0x05, 0xbc, 0x5f, 0x54, 0, 0x3c, 0, 0, 0, 0xeb, 0x1b, 0x3d, 0, 0x04, 0, 0, 0x75, 0x14},
                                {0x8b, 0x81, 0xa8, 0, 0, 0,         // mov eax, [ecx + width]
                                 0x2d, 0x80, 0x02, 0, 0,            // sub eax, 640
                                 0xd1, 0xf8,                        // sar eax, 1
                                 0xa3, 0xb8, 0x5f, 0x54, 0,         // mov [menu x], eax
                                 0x8b, 0x81, 0xac, 0, 0, 0,         // mov eax, [ecx + height]
                                 0x2d, 0xe0, 0x01, 0, 0,            // sub eax, 480
                                 0xd1, 0xf8,                        // sar eax, 1
                                 0xa3, 0xbc, 0x5f, 0x54, 0,         // mov [menu y], eax
                                 0xeb, 0x18}},                      // jmp 0x42452c
        {"hooligans", 0x42452c, {0x8b, 0x16, 0x6a, 0x03}, {}},
        // Behind the menus: always the map picture made for 1024x768, enlarged by cover().
        {"hooligans", 0x424b3a, {0xa1, 0xb8, 0x5f, 0x54, 0, 0x83, 0xe8, 0x50, 0x74, 0x13, 0x83, 0xe8, 0x70, 0x74, 0x07}, {0xeb, 0x14}},
        {"hooligans", 0x424b50, {0x68, 0x30, 0xf8, 0x52, 0}, {}},
        {"hooligans", kCover, {0xff, 0x15, 0x44, 0xb8, 0x54, 0, 0x8b, 0x4c, 0x24, 0x50}, {0xe8, uint8_t(r), uint8_t(r >> 8), uint8_t(r >> 16), uint8_t(r >> 24), 0x90}},
        // The black sheet behind the menus knows the same three sizes: take the size of the picture.
        {"hooligans", 0x424d4d, {0xa1, 0xb8, 0x5f, 0x54, 0, 0x83, 0xe8, 0x50, 0x74, 0x45, 0x83, 0xe8, 0x70, 0x74, 0x20, 0x6a, 0x01, 0x8d, 0x4d, 0xec,
                                 0x6a, 0, 0x51, 0x68, 0xe0, 0x01, 0, 0, 0xc6, 0x45, 0xee, 0, 0xc6, 0x45, 0xed, 0, 0xc6, 0x45, 0xec, 0},
                                {0x8b, 0x0d, 0x18, 0x6b, 0x54, 0,   // mov ecx, [application]
                                 0x6a, 0x01,                        // push 1
                                 0x6a, 0,                           // push 0
                                 0xc7, 0x45, 0xec, 0, 0, 0, 0,      // mov dword [ebp - 20], 0 (black)
                                 0x8d, 0x45, 0xec,                  // lea eax, [ebp - 20]
                                 0x50,                              // push eax
                                 0xff, 0xb1, 0xac, 0, 0, 0,         // push [ecx + height]
                                 0xff, 0xb1, 0xa8, 0, 0, 0,         // push [ecx + width]
                                 0xeb, 0x4a}},                      // jmp 0x424dba
        {"hooligans", 0x424dba, {0x8b, 0x8e, 0xe6, 0, 0, 0, 0x6a, 0, 0x6a, 0}, {}},
    });
}
bool patch_camera(const Settings& s) {
    bool ok = true;
    if (!s.edge_scroll) ok = apply("edge scrolling", {{"hooligans", 0x447310, {0x8b, 0xc1, 0x8b, 0x0d, 0xa8, 0x60, 0x54, 0x00}, {0x32, 0xc0, 0xc2, 0x04, 0x00}}});
    g_percent = std::clamp(s.scroll_speed, 10, 1000);
    if (g_percent != 100) {
        if (!apply("the scroll speed", {{"hooligans", 0x409910, {0x8b, 0x0d, 0xb4, 0x5f, 0x54, 0x00, 0xe9}, {}}})) return false;
        if (!g_original_speed) g_original_speed = guest::hook(mapped("hooligans", 0x409910), "scroll speed", &scroll_speed, 0, 6);
        ok = ok && g_original_speed;
    }
    return ok;
}
bool patch_cursor(const Settings& s) {
    if (s.cursor != Cursor::Native || g_follow_mouse) return true;
    if (!apply("the pointer", {
            {"hooligans", 0x41ae60, {0x83, 0xec, 0x08, 0x8d, 0x44, 0x24, 0x00, 0x56}, {}},
            {"hooligans", 0x46418c, {0x8a, 0x86, 0xb8, 0x00, 0x00, 0x00, 0x84, 0xc0, 0x75, 0x18}, {}},
            // The end of a screen update draws the pointer when one is selected: never do.
            {"xiiigame", 0x1000dd1d, {0x85, 0xc0, 0x74, 0x5f, 0xa0}, {0x85, 0xc0, 0xeb, 0x5f}},
        })) return false;
    g_follow_mouse = guest::hook(mapped("hooligans", 0x41ae60), "mission pointer", &follow_mouse, 0, 7);
    return g_follow_mouse;
}
// See src/game/scenery.cpp.
bool patch_scenery(const Settings& s) {
    if (!s.repair_scenery) return true;
    return apply("the repair of missing scenery", {
        {"hooligans", 0x43fcfe,
            {0x8b, 0x44, 0x24, 0x1c, 0x8b, 0x54, 0x24, 0x18, 0x50, 0x8b, 0x44, 0x24, 0x18, 0x81, 0xe2, 0xff, 0x00, 0x00,
             0x00, 0x52, 0x50, 0xe8, 0x08, 0x68, 0x00, 0x00, 0x85, 0xc0, 0x0f, 0x84, 0x8d, 0x00, 0x00, 0x00, 0x8b, 0x55,
             0x00, 0x50, 0x8b, 0xcd, 0xff, 0x92, 0x68, 0x03, 0x00, 0x00, 0x5f, 0x5e, 0x5d, 0x5b, 0xc2, 0x0c, 0x00},
            {0xff, 0x74, 0x24, 0x1c, 0x0f, 0xb6, 0x54, 0x24, 0x1c, 0x52, 0xff, 0x74, 0x24, 0x1c, 0xe8, 0x0f, 0x68, 0x00,
             0x00, 0x85, 0xc0, 0x75, 0x0f, 0x39, 0x45, 0x44, 0x75, 0x16, 0x87, 0x44, 0x24, 0x14, 0x85, 0xc0, 0x75, 0xcf,
             0xeb, 0x0c, 0x50, 0x89, 0xe9, 0x8b, 0x55, 0x00, 0xff, 0x92, 0x68, 0x03, 0x00, 0x00, 0xeb, 0x7b, 0x90}}});
}
bool patch_all(const Settings& s) {
    const bool sizes = patch_viewport(s), camera = patch_camera(s), cursor = patch_cursor(s), scenery = patch_scenery(s), guards = install_crash_guards();
    return sizes && camera && cursor && scenery && guards;
}

// The main loop of the original asks for the time without a pause. Called for every timeGetTime.
uint32_t pace_original(uint32_t now) {
    using namespace guest;
    constexpr addr kTimer = 0x10047de4;           // tTimer*: function, frequency, period, step, last, next due, running
    const addr from = caller_address();
    const Module* m = module_at(from);
    static const Module* engine = find_module("xiiigame");
    if (m != engine || !engine) return now;
    const addr at = from - engine->base + engine->preferred;
    if (at < 0x1000d4a0 || at > 0x1000d79c) return now;
    const addr timer = ref<addr>(engine->base + (kTimer - engine->preferred));
    return timer ? pace(now, ref<uint32_t>(timer + 20), ref<uint32_t>(timer + 12)) : now;
}
} // namespace hgn::game
