// See docs/rendering-analysis.md, "Picture size".
#include "game/viewport.h"
#include "game/patch_set.h"
#include "platform/graphic.h"
#include <cmath>

namespace hgn::game {
namespace {
using guest::addr;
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
} // namespace

Size picture_size(const Settings& s, int window_width, int window_height) {
    const int height = std::clamp(s.game_height, kSmallestPicture.height, kLargestPicture.height) & ~1;
    double shape = 4.0 / 3.0;
    if (s.aspect == Aspect::Wide && window_width > 0 && window_height > 0) shape = std::max(shape, double(window_width) / window_height);
    // Whole groups of eight pixels keep the rows aligned for the engine's 16-bit copy loops.
    const int width = int(std::lround(height * shape / 8)) * 8;
    return {std::clamp(width, kSmallestPicture.width, kLargestPicture.width), height};
}

bool install_viewport(const Settings& s) {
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
} // namespace hgn::game
