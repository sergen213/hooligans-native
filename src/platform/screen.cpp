#include "platform/screen.h"
#include "platform/film.h"
#include "platform/input.h"
#include "platform/pointer.h"
#include "platform/report.h"
#include <algorithm>
#include <utility>

namespace hgn::platform {
namespace {
Graphic *g_background = nullptr, *g_shown = nullptr;
std::function<void(const Shown&)> g_show;

} // namespace
bool make_screens() {
    if (g_screen_width < 1 || g_screen_height < 1) return false;
    constexpr Color black{};
    for (Graphic** g : {&g_shown, &g_background}) {
        if (*g) continue;
        *g = create_graphic(g_screen_width, g_screen_height, &black);
        if (!*g) return false;
        (*g)->memory = 2;
    }
    return true;
}

void set_show(std::function<void(const Shown&)> show) { g_show = std::move(show); }
int32_t screen_width() { return g_screen_width; }
int32_t screen_height() { return g_screen_height; }
int32_t bits_per_pixel() { return g_bits_per_pixel; }
Graphic* get_background() { return g_background; }
void stop_background() {}

void begin_screen_update() { update_films(); }
void end_screen_update() {
    tell_new_regions();
    show_screen();
}
void show_screen() {
    Graphic* const g = get_background();
    if (!g) return;
    draw_pointer(*g);
    std::swap(g->pixels.value, g_shown->pixels.value); // the background now has the picture before this one
    if (g_show) g_show({g_shown->pixels.get(), g_shown->width, g_shown->height});
}

namespace {
bool outside(const Rect& r) { return r.left >= g_screen_width || r.top >= g_screen_height || r.right < 1 || r.bottom < 1; }
Rect cut(const Rect& r) { return r.in({0, 0, g_screen_width, g_screen_height}); }
} // namespace
Viewport* create_viewport(int32_t left, int32_t top, int32_t width, int32_t height) {
    const Rect r{left, top, left + width, top + height};
    if (width < 1 || height < 1 || outside(r)) { report("CreateViewport: {}x{} at {}, {} is not possible", width, height, left, top); return nullptr; }
    auto* const v = make<Viewport>();
    if (v) *v = cut(r);
    return v;
}
void destroy_viewport(Viewport* v) {
    if (!v) { report("DestroyViewport: no viewport"); return; }
    addr block = guest::to_guest(v);
    release(block);
}
void move_viewport(Viewport* v, int32_t left, int32_t top) {
    if (!v) { report("MoveViewport: no viewport"); return; }
    const Rect r = v->moved(left - v->left, top - v->top);
    if (outside(r)) report("MoveViewport: {}, {} is not possible", left, top);
    else *v = cut(r);
}
bool get_viewport_bounds(const Viewport* v, int32_t* left, int32_t* top, int32_t* width, int32_t* height) {
    if (!v) { report("GetViewportBounds: no viewport"); return false; }
    *left = v->left;
    *top = v->top;
    *width = v->width();
    *height = v->height();
    return true;
}
bool print_viewport(const Viewport*) { report("PrintViewport: there is no printer"); return false; }
void graphic_to_viewport(const Graphic* from, const Viewport* v, const Blit* blit) {
    Graphic* const to = get_background();
    if (!from || !v || !blit || !to) { report("GraphicToViewport: the graphic, the viewport or the place is missing"); return; }
    copy_at(*from, *to, *v, v->left + blit->left, v->top + blit->top, blit->key);
}
void stretch_graphic_to_viewport(const Graphic* from, const Viewport* v, const ColorKey* key) {
    Graphic* const to = get_background();
    if (!from || !v || !key || !to) { report("StretchGraphicToViewport: the graphic, the viewport or the colour key is missing"); return; }
    copy_pixels(*from, from->area(), *to, *v, key);
}
} // namespace hgn::platform
