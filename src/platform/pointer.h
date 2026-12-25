#pragma once
// The pointer of the mouse. The game draws it into its picture, unless somebody else shows it (watch_pointer).
#include "platform/graphic.h"
#include <functional>

namespace hgn::platform {
struct Pointer {
    Ptr<Graphic> graphic;
    Blit blit;                                    // for the last picture; the colour key is magenta
    int32_t hot_x, hot_y;                         // the point of the graphic that is at the mouse
};
static_assert(sizeof(Pointer) == 0x2c);

inline Ptr<Pointer> g_pointer{};
inline bool g_pointer_visible{};
inline int32_t g_mouse_x{}, g_mouse_y{};

// From now on the pointer is not drawn; instead this is called with every change. visible: whether the program wants to have it.
void watch_pointer(std::function<void(const Pointer*, bool visible)>);

Pointer* load_pointer(const char* name);          // LoadCursor
void destroy_pointer(Pointer*);
void select_pointer(Pointer*);
void enable_pointer();
void disable_pointer();
void set_pointer_offset(int32_t hot_x, int32_t hot_y); // of the selected one
void get_pointer_position(int32_t* x, int32_t* y);
void draw_pointer(Graphic& screen);
} // namespace hgn::platform
