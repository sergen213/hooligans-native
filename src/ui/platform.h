#pragma once
// Functions of XIIIGame.dll that only the interface classes use. See base/platform.h.
#include "base/platform.h"

namespace hgn::ui::platform {
using namespace hgn::base::platform;

// Regions: rectangles of the screen that get mouse events. The context is the sprite.
inline constexpr port::Original<addr(void*, int32_t, int32_t, int32_t, int32_t)> create_region{"xiiigame", 0x100148b0, port::Convention::Cdecl}; // left, top, width, height
inline constexpr port::Original<void(addr)> destroy_region{"xiiigame", 0x100149c0, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, int32_t, int32_t, int32_t, int32_t)> move_region{"xiiigame", 0x10014a30, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> order_region{"xiiigame", 0x10014c60, port::Convention::Cdecl}; // in front of all others
inline constexpr port::Original<addr()> last_region{"xiiigame", 0x10014bd0, port::Convention::Cdecl};
inline constexpr port::Original<addr(addr)> previous_region{"xiiigame", 0x10014be0, port::Convention::Cdecl};
inline constexpr port::Original<addr(addr, addr)> compare_region{"xiiigame", 0x10014b60, port::Convention::Cdecl}; // context of the first one when both overlap

inline constexpr port::Original<bool(uint32_t, uint32_t, uint32_t*, uint32_t*)> map_control_keys{"xiiigame", 0x1001a330, port::Convention::Cdecl}; // another key for this one
inline constexpr port::Original<addr(const char*)> load_cursor{"xiiigame", 0x10014c90, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> destroy_cursor{"xiiigame", 0x10014d50, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> select_cursor{"xiiigame", 0x10014d90, port::Convention::Cdecl};
inline constexpr port::Original<void(int32_t, int32_t)> set_cursor_offset{"xiiigame", 0x10015010, port::Convention::Cdecl};

inline constexpr port::Original<uint32_t()> supported_joysticks{"xiiigame", 0x10015040, port::Convention::Cdecl};
inline constexpr port::Original<bool(uint32_t)> valid_joystick{"xiiigame", 0x10015050, port::Convention::Cdecl};
inline constexpr port::Original<addr(uint32_t)> create_joystick{"xiiigame", 0x10015070, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> destroy_joystick{"xiiigame", 0x10015100, port::Convention::Cdecl};

inline constexpr port::Original<int32_t(addr, int32_t)> set_joystick_emulation{"xiiigame", 0x10015200, port::Convention::Cdecl};

inline constexpr port::Original<addr(const char*)> load_sound{"xiiigame", 0x10015830, port::Convention::Cdecl};
inline constexpr port::Original<addr(addr)> duplicate_sound{"xiiigame", 0x10015bf0, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> destroy_sound{"xiiigame", 0x10015dc0, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr, int32_t)> play_sound{"xiiigame", 0x10015ec0, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> stop_sound{"xiiigame", 0x10015f40, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> playing_sound{"xiiigame", 0x10015fe0, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> pause_sound{"xiiigame", 0x10016030, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> resume_sound{"xiiigame", 0x10016080, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(addr)> get_sound_position{"xiiigame", 0x10015e00, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(addr, int32_t)> set_sound_position{"xiiigame", 0x10015e60, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(addr)> get_sound_volume{"xiiigame", 0x10016110, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(addr, int32_t)> set_sound_volume{"xiiigame", 0x10016170, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(addr)> get_sound_pan{"xiiigame", 0x100161e0, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(addr, int32_t)> set_sound_pan{"xiiigame", 0x10016240, port::Convention::Cdecl};

inline constexpr port::Original<addr(const char*, int32_t*, int32_t*, uint32_t*)> open_movie{"xiiigame", 0x100162b0, port::Convention::Cdecl}; // width, height, duration of a frame
inline constexpr port::Original<void(addr)> close_movie{"xiiigame", 0x100163c0, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr, addr)> set_movie_display{"xiiigame", 0x10016410, port::Convention::Cdecl}; // the graphic that shows it
inline constexpr port::Original<int32_t(addr)> get_movie_position{"xiiigame", 0x10016440, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(addr, int32_t)> set_movie_position{"xiiigame", 0x10016470, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t(addr)> get_movie_duration{"xiiigame", 0x100164a0, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> playing_movie{"xiiigame", 0x100164d0, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, addr, const ColorKey*)> stretch_graphic{"xiiigame", 0x10013990, port::Convention::Cdecl}; // from, to: fills it
inline constexpr port::Original<bool(addr, int32_t)> play_movie{"xiiigame", 0x10016500, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> stop_movie{"xiiigame", 0x10016530, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> pause_movie{"xiiigame", 0x10016560, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> resume_movie{"xiiigame", 0x10016590, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> next_pixel{"xiiigame", 0x100108d0, port::Convention::Cdecl}; // in a locked graphic
inline constexpr port::Original<void(addr, int32_t)> next_pixel_line{"xiiigame", 0x10010940, port::Convention::Cdecl};
} // namespace hgn::ui::platform
