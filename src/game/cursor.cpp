// See docs/input-analysis.md, "Pointer".
#include "game/cursor.h"
#include "game/patch_set.h"
#include "platform/pixels.h"
#include "platform/pointer.h"
#include "play/popup.h"
#include <cmath>
#include <mutex>
#include <utility>

namespace hgn::game {
using namespace guest;
namespace {
constexpr addr kSelected = 0x10047d94, kEnabled = 0x10047da0;
// Offsets in the engine's pointer object: surface, key colour, hot spot.
constexpr addr kKey = 0x10, kHotX = 0x24, kHotY = 0x28;
// In a mission the engine's pointer is off and a sprite of the program follows the mouse instead (class HGMouse).
constexpr addr kMissionPointer = 0x5451c8;            // the sprite, 0 outside missions
constexpr addr kNode = 0x48, kInvisible = 0xb8;       // sprite: current animation step, "do not draw"
constexpr addr kNodeData = 0x1c, kNodeX = 0x2c, kNodeY = 0x30; // step: picture, position relative to the mouse
constexpr addr kPictureX = 0x28, kPictureY = 0x2c, kPictureKey = 0x34, kPictureSurface = 0x1c;
// Offsets in what LockGraphic returns: a surface description follows the surface pointer.
constexpr addr kHeight = 0x0c, kWidth = 0x10, kPitch = 0x14, kPixels = 0x28, kBits = 0x58;

std::mutex g_mutex;
enum class Source { None, Engine, Mission };
Pointer g_engine, g_mission;                          // the last shapes, also while they are hidden
Source g_shown = Source::None;
bool g_visible = false, g_installed = false;          // g_visible: the engine's pointer is on
bool g_original = false;                              // the pointer functions are those of XIIIGame.dll
uint64_t g_serial = 0;
addr g_lock = 0, g_unlock = 0, g_selected = 0, g_enabled = 0, g_follow_mouse = 0;
addr g_node = 0;                                      // step whose picture g_mission holds; game thread only

uint32_t rgb565(uint32_t v) {
    const uint32_t r = v >> 11 & 31, g = v >> 5 & 63, b = v & 31;
    return (r << 3 | r >> 2) | (g << 2 | g >> 4) << 8 | (b << 3 | b >> 2) << 16;
}
Pointer read_shape(addr surface, const uint8_t* key, int hot_x, int hot_y) {
    Pointer p;
    const addr l = !surface ? 0 : g_original ? call(g_lock, {surface}) : to_guest(platform::lock_graphic(ptr<platform::Graphic>(surface)));
    if (!l) return p;
    const int w = ref<int>(l + kWidth), h = ref<int>(l + kHeight), bits = ref<int>(l + kBits);
    if (w > 0 && h > 0 && w <= 256 && h <= 256 && (bits == 16 || bits == 32)) {
        const uint32_t clear = bits == 32 ? uint32_t(key[0] | key[1] << 8 | key[2] << 16) : rgb565(uint32_t(key[0] >> 3 << 11 | key[1] >> 2 << 5 | key[2] >> 3));
        p.width = w; p.height = h; p.hot_x = hot_x; p.hot_y = hot_y;
        p.rgba.resize(size_t(w) * size_t(h));
        for (int y = 0; y < h; ++y) {
            const addr row = ref<addr>(l + kPixels) + addr(y * ref<int>(l + kPitch));
            for (int x = 0; x < w; ++x) {
                const uint32_t v = bits == 16 ? ref<uint16_t>(row + addr(x) * 2) : ref<uint32_t>(row + addr(x) * 4);
                const uint32_t c = bits == 16 ? rgb565(v) : (v >> 16 & 0xff) | (v & 0xff00) | (v & 0xff) << 16;
                p.rgba[size_t(y) * size_t(w) + size_t(x)] = c == clear ? 0 : c | 0xff000000u;
            }
        }
    }
    if (g_original) call(g_unlock, {l});
    else platform::unlock_graphic(ptr<platform::Pixels>(l));
    return p;
}
void changed(auto&& update) { std::lock_guard k(g_mutex); update(); ++g_serial; }

// All of this runs on the game's main thread.
void engine_pointer(const platform::Pointer* p, bool visible) {
    Pointer shape;
    if (p) shape = read_shape(p->graphic.value, reinterpret_cast<const uint8_t*>(&p->blit.key.first), p->hot_x, p->hot_y);
    if (visible) g_node = 0;
    changed([&] { g_engine = std::move(shape); g_visible = visible && p; });
}
// The same for the original library: replacements of four small functions.
void select_cursor(Call& c) {
    const addr cursor = c.args[0];
    if (!cursor) return;
    ref<addr>(g_selected) = cursor;
    Pointer p = read_shape(ref<addr>(cursor), ptr<uint8_t>(cursor + kKey), ref<int>(cursor + kHotX), ref<int>(cursor + kHotY));
    changed([&] { g_engine = std::move(p); });
}
void set_offset(Call& c) {
    const addr cursor = ref<addr>(g_selected);
    if (!cursor) return;
    ref<uint32_t>(cursor + kHotX) = c.args[0];
    ref<uint32_t>(cursor + kHotY) = c.args[1];
    changed([&] { g_engine.hot_x = int(c.args[0]); g_engine.hot_y = int(c.args[1]); });
}
void show(bool on) { ref<uint8_t>(g_enabled) = on; changed([&] { g_visible = on; }); }
void enable_cursor(Call&) { if (ref<addr>(g_selected)) { g_node = 0; show(true); } }
void disable_cursor(Call&) { show(false); }
// Once per tick in a mission: the sprite has moved to the mouse. Take its picture and keep it from being drawn; the text
// beside it is a sprite of its own and stays.
void take_mission_picture(addr sprite) {
    const addr node = ref<addr>(sprite + kNode), picture = node ? ref<addr>(node + kNodeData) : 0;
    ref<uint8_t>(sprite + kInvisible) = 1;
    if (!picture) return;
    if (node == std::exchange(g_node, node)) return;  // a step never changes its picture
    Pointer p = read_shape(ref<addr>(picture + kPictureSurface), ptr<uint8_t>(picture + kPictureKey), -(ref<int>(node + kNodeX) + ref<int>(picture + kPictureX)),
                           -(ref<int>(node + kNodeY) + ref<int>(picture + kPictureY)));
    changed([&] { g_mission = std::move(p); });
}
void follow_mouse(Call& c) {                      // as long as the function of the original runs
    thiscall(g_follow_mouse, c.r.ecx);
    take_mission_picture(c.r.ecx);
}
} // namespace

bool install_cursor(const Settings& s) {
    if (s.cursor != Cursor::Native) return true;
    if (g_installed) return true;
    g_original = guest::find_module("xiiigame") != nullptr;
    play::pointer::moved = [](play::MousePointer* s) { take_mission_picture(to_guest(s)); };
    if (!g_original) {
        if (!apply("the pointer", {
                {"hooligans", 0x41ae60, {0x83, 0xec, 0x08, 0x8d, 0x44, 0x24, 0x00, 0x56}, {}},
                {"hooligans", 0x46418c, {0x8a, 0x86, 0xb8, 0x00, 0x00, 0x00, 0x84, 0xc0, 0x75, 0x18}, {}},
            })) return false;
        platform::watch_pointer(&engine_pointer);
        g_follow_mouse = hook(mapped("hooligans", 0x41ae60), "mission pointer", &follow_mouse, 0, 7);
        return g_installed = g_follow_mouse != 0;
    }
    if (!apply("the pointer", {
            {"xiiigame", 0x100105f0, {0x53, 0x8b, 0x5c, 0x24, 0x08, 0x56, 0x57, 0x85, 0xdb}, {}},
            {"xiiigame", 0x100106f0, {0x56, 0x8b, 0x74, 0x24, 0x08, 0x57, 0x6a, 0x00}, {}},
            {"xiiigame", 0x10014d90, {0x8b, 0x44, 0x24, 0x04, 0x85, 0xc0, 0x74, 0x06, 0xa3}, {}},
            {"xiiigame", 0x10014db5, {0x85, 0xc0, 0x74, 0x08, 0xc6, 0x05}, {}},
            {"xiiigame", 0x10014dd6, {0x00, 0xc3}, {}},
            {"xiiigame", 0x10015015, {0x85, 0xc0, 0x74, 0x14, 0x8b, 0x4c, 0x24, 0x04}, {}},
            {"hooligans", 0x41ae60, {0x83, 0xec, 0x08, 0x8d, 0x44, 0x24, 0x00, 0x56}, {}},
            {"hooligans", 0x46418c, {0x8a, 0x86, 0xb8, 0x00, 0x00, 0x00, 0x84, 0xc0, 0x75, 0x18}, {}},
            // The end of a screen update draws the pointer when one is selected: never do.
            {"xiiigame", 0x1000dd1d, {0x85, 0xc0, 0x74, 0x5f, 0xa0}, {0x85, 0xc0, 0xeb, 0x5f}},
        })) return false;
    const auto at = [](addr a) { return mapped("xiiigame", a); };
    g_lock = at(0x100105f0); g_unlock = at(0x100106f0); g_selected = at(kSelected); g_enabled = at(kEnabled);
    g_follow_mouse = hook(mapped("hooligans", 0x41ae60), "mission pointer", &follow_mouse, 0, 7);
    g_installed = g_follow_mouse && hook(at(0x10014d90), "SelectCursor", &select_cursor, 0, 6) && hook(at(0x10014db0), "EnableCursor", &enable_cursor, 0, 5) &&
                  hook(at(0x10014dd0), "DisableCursor", &disable_cursor, 0, 7) && hook(at(0x10015010), "SetCursorOffset", &set_offset, 0, 5);
    return g_installed;
}

bool take_pointer(uint64_t& serial, Pointer& out) {
    std::lock_guard k(g_mutex);
    if (!g_installed) return false;
    const Source now = g_visible ? Source::Engine : ref<addr>(kMissionPointer) ? Source::Mission : Source::None;
    if (now != g_shown) { g_shown = now; ++g_serial; }
    if (serial == g_serial) return false;
    serial = g_serial;
    out = now == Source::Engine ? g_engine : now == Source::Mission ? g_mission : Pointer{};
    return true;
}

Pointer enlarge(const Pointer& p, double scale) {
    if (p.rgba.empty() || !(scale > 0)) return p;
    Pointer o;
    o.width = std::max(1, int(std::lround(p.width * scale))); o.height = std::max(1, int(std::lround(p.height * scale)));
    o.hot_x = std::clamp(int((p.hot_x + 0.5) * scale), 0, o.width - 1); o.hot_y = std::clamp(int((p.hot_y + 0.5) * scale), 0, o.height - 1);
    o.rgba.resize(size_t(o.width) * size_t(o.height));
    for (int y = 0; y < o.height; ++y) {
        const uint32_t* row = &p.rgba[size_t(y * p.height / o.height) * size_t(p.width)];
        for (int x = 0; x < o.width; ++x) o.rgba[size_t(y) * size_t(o.width) + size_t(x)] = row[x * p.width / o.width];
    }
    return o;
}
} // namespace hgn::game
