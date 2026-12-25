#include "platform/pointer.h"
#include "platform/report.h"
#include <utility>

namespace hgn::platform {
namespace {
std::function<void(const Pointer*, bool)> g_watcher;
void changed() { if (g_watcher) g_watcher(g_pointer.get(), g_pointer_visible); }
} // namespace

void watch_pointer(std::function<void(const Pointer*, bool)> watcher) { g_watcher = std::move(watcher); }

Pointer* load_pointer(const char* name) {
    Pointer* const p = make<Pointer>();
    if (!p) { report("LoadCursor: no memory"); return nullptr; }
    const uint32_t memory = std::exchange(g_graphic_memory, 0);
    p->graphic.value = guest::to_guest(load_graphic(name));
    g_graphic_memory = memory;
    if (!p->graphic) {
        addr block = guest::to_guest(p);
        release(block);
        return nullptr;
    }
    p->blit.key.mode = ColorKey::One;
    p->blit.key.first = {.blue = 0xff, .green = 0, .red = 0xff};
    return p;
}
void destroy_pointer(Pointer* p) {
    if (!p) { report("DestroyCursor: no pointer"); return; }
    if (g_pointer.get() == p) {                  // the original kept it and drew from memory that was free
        g_pointer.value = 0;
        changed();
    }
    destroy_graphic(p->graphic.get());
    addr block = guest::to_guest(p);
    release(block);
}
void select_pointer(Pointer* p) {
    if (!p) { report("SelectCursor: no pointer"); return; }
    g_pointer.value = guest::to_guest(p);
    changed();
}
void enable_pointer() {
    if (!g_pointer) { report("EnableCursor: no pointer is selected"); return; }
    g_pointer_visible = true;
    changed();
}
void disable_pointer() {
    g_pointer_visible = false;
    changed();
}
void set_pointer_offset(int32_t hot_x, int32_t hot_y) {
    if (!g_pointer) { report("SetCursorOffset: no pointer is selected"); return; }
    g_pointer->hot_x = hot_x;
    g_pointer->hot_y = hot_y;
    changed();
}
void get_pointer_position(int32_t* x, int32_t* y) {
    *x = g_mouse_x;
    *y = g_mouse_y;
}
void draw_pointer(Graphic& screen) {
    if (g_watcher || !g_pointer || !g_pointer_visible || g_mouse_x < 0 || g_mouse_y < 0) return;
    Pointer& p = *g_pointer;
    p.blit.left = g_mouse_x - p.hot_x;
    p.blit.top = g_mouse_y - p.hot_y;
    copy_at(*p.graphic, screen, screen.area(), p.blit.left, p.blit.top, p.blit.key);
}
} // namespace hgn::platform
