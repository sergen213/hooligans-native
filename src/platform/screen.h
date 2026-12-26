#pragma once
// The picture of the game. The program draws into the background; EndScreenUpdate shows it.
#include "platform/graphic.h"
#include <functional>

namespace hgn::platform {
using Viewport = Rect;                            // a part of the background, never outside of it

inline int32_t g_screen_width{}, g_screen_height{}, g_bits_per_pixel{};
inline bool g_draw_in_video_memory{}, g_blend_directly{}; // from the settings file

struct Shown { const Pixel* pixels; int32_t width, height; };
bool make_screens();                              // when the size is known
void set_show(std::function<void(const Shown&)>); // what happens with a finished picture

int32_t screen_width();
int32_t screen_height();
int32_t bits_per_pixel();
Graphic* get_background();                        
void begin_screen_update();                       // draws the pictures of the films
void show_screen();                               // draws the pointer, and shows the picture
void end_screen_update();                         // the same, after telling new regions where the mouse is
void stop_background();                           // stopped the filling of the background, which this game never uses

Viewport* create_viewport(int32_t left, int32_t top, int32_t width, int32_t height); // cut at the edges; nullptr: outside
void destroy_viewport(Viewport*);
void move_viewport(Viewport*, int32_t left, int32_t top); // what was cut off stays away
bool get_viewport_bounds(const Viewport*, int32_t* left, int32_t* top, int32_t* width, int32_t* height);
bool print_viewport(const Viewport*);             // there is no printer
void graphic_to_viewport(const Graphic*, const Viewport*, const Blit*); // the place is in the viewport
void stretch_graphic_to_viewport(const Graphic*, const Viewport*, const ColorKey*);
} // namespace hgn::platform
