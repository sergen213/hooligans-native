#pragma once
// Functions of XIIIGame.dll, the layer between the game and Windows. They keep the names that the library exports. When the layer is
// rewritten, these become ordinary functions.
#include "port/port.h"

namespace hgn::base::platform {
using port::addr;

struct Color { uint8_t blue, green, red; };
struct ColorKey {                                 // colours that are left out
    enum Mode : int32_t { None, One, Range };
    int32_t mode;
    Color first;
    uint8_t unused1;
    Color last;
    uint8_t unused2;
};
struct ColorKeys { ColorKey source, target; };
struct Blit { int32_t left, top; ColorKeys keys; };
struct Copy { int32_t from_left, from_top, to_left, to_top, width, height; };
static_assert(sizeof(ColorKeys) == 24 && sizeof(Blit) == 32);

inline constexpr port::Original<uint32_t()> get_system_up_time{"xiiigame", 0x1001b850, port::Convention::Cdecl};
inline constexpr port::Original<int()> get_debug_mode{"xiiigame", 0x10002b80, port::Convention::Cdecl};
inline constexpr port::Original<int()> get_debug_level{"xiiigame", 0x10002c30, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> debug_message{"xiiigame", 0x10002c50, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> warning_message{"xiiigame", 0x10003060, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> error_message{"xiiigame", 0x10002ec0, port::Convention::Cdecl};

// files
inline constexpr port::Original<addr(const char*, uint32_t, uint32_t, uint32_t)> open_file{"xiiigame", 0x1001c990, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> close_file{"xiiigame", 0x1001ca90, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> flush_file{"xiiigame", 0x1001cb40, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr, void*, uint32_t, uint32_t*)> read_file{"xiiigame", 0x1001cab0, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr, const void*, uint32_t, uint32_t*)> write_file{"xiiigame", 0x1001caf0, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(addr, int32_t, uint32_t)> seek_file{"xiiigame", 0x1001cb20, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t()> get_file_error{"xiiigame", 0x1001cb60, port::Convention::Cdecl};
inline constexpr port::Original<addr()> get_compound{"xiiigame", 0x1001a580, port::Convention::Cdecl}; // the open archive
inline constexpr port::Original<addr(addr)> get_compound_file{"xiiigame", 0x1001c790, port::Convention::Cdecl};
inline constexpr port::Original<addr(addr, const char*, int32_t*, uint32_t*)> lookup_compound{"xiiigame", 0x1001b170, port::Convention::Cdecl};
inline constexpr port::Original<bool(const char*, uint32_t, char*)> relative_file_name{"xiiigame", 0x10017d20, port::Convention::Cdecl};
inline constexpr port::Original<bool(uint32_t, const char*, uint32_t, char*)> absolute_file_name{"xiiigame", 0x10017bf0, port::Convention::Cdecl};

// pictures: a graphic is a DirectDraw surface, an alpha a table with one byte for each pixel
inline constexpr port::Original<addr(const char*)> load_graphic{"xiiigame", 0x1000fae0, port::Convention::Cdecl};
inline constexpr port::Original<addr(int32_t, int32_t, const Color*)> create_graphic{"xiiigame", 0x1000e610, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> destroy_graphic{"xiiigame", 0x1000e710, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, int32_t*, int32_t*)> get_graphic_size{"xiiigame", 0x1000fb00, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, const Color*)> fill_graphic{"xiiigame", 0x10010280, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, addr, const Blit*)> graphic_to_graphic{"xiiigame", 0x10013370, port::Convention::Cdecl}; // from, to
inline constexpr port::Original<void(addr, addr, const Copy*, const ColorKeys*, bool)> partial_graphic_to_graphic{"xiiigame", 0x10014830, port::Convention::Cdecl}; // from, to
inline constexpr port::Original<void(addr, addr, const Blit*)> graphic_to_viewport{"xiiigame", 0x10013d20, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, addr, const ColorKeys*)> stretch_graphic_to_viewport{"xiiigame", 0x10013fe0, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr, int32_t*, int32_t*, int32_t*, int32_t*)> get_viewport_bounds{"xiiigame", 0x10012b20, port::Convention::Cdecl}; // left, top, width, height
inline constexpr port::Original<addr()> get_background{"xiiigame", 0x1001a540, port::Convention::Cdecl};
inline constexpr port::Original<addr(addr)> select_graphic{"xiiigame", 0x1000e730, port::Convention::Cdecl}; // a GDI device context for it
inline constexpr port::Original<void(addr)> unselect_graphic{"xiiigame", 0x1000e780, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> safe_to_lock_graphic{"xiiigame", 0x10010690, port::Convention::Cdecl};
inline constexpr port::Original<addr(const char*)> load_alpha{"xiiigame", 0x100119c0, port::Convention::Cdecl};
inline constexpr port::Original<addr(uint32_t, uint32_t, const uint8_t*, uint32_t, uint32_t, uint32_t)> create_alpha{"xiiigame", 0x10011940, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> destroy_alpha{"xiiigame", 0x10011970, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, int32_t*, int32_t*)> get_alpha_size{"xiiigame", 0x10012100, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr, uint8_t*)> extract_alpha{"xiiigame", 0x10011700, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t(const Color*)> convert_rgb{"xiiigame", 0x1000e3a0, port::Convention::Cdecl}; // the value of a pixel

// pixels of a locked graphic, which remembers a selected pixel
inline constexpr port::Original<addr(addr)> lock_graphic{"xiiigame", 0x100105f0, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> unlock_graphic{"xiiigame", 0x100106f0, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, uint32_t*, uint32_t*, uint32_t*, uint32_t*, uint32_t*, uint32_t*, uint32_t*)> get_pixel_format{"xiiigame", 0x1001c2f0, port::Convention::Cdecl}; // red, green, blue, alpha, bits, origin, pitch
inline constexpr port::Original<uint8_t*(addr, int32_t, int32_t)> get_pixel_address{"xiiigame", 0x1001c380, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, int32_t, int32_t)> select_pixel_at{"xiiigame", 0x10010730, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(addr)> get_pixel_x{"xiiigame", 0x100107d0, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(addr)> get_pixel_y{"xiiigame", 0x10010840, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t(addr)> get_pixel_color{"xiiigame", 0x10010980, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t(uint32_t)> get_red{"xiiigame", 0x1000e320, port::Convention::Cdecl}; // of the value of a pixel, 0 to 255
inline constexpr port::Original<uint32_t(uint32_t)> get_green{"xiiigame", 0x1000e340, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t(uint32_t)> get_blue{"xiiigame", 0x1000e360, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t(uint32_t, uint32_t, uint32_t)> get_color{"xiiigame", 0x1000e300, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, int32_t)> move_pixel_x{"xiiigame", 0x10010810, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t(addr, uint32_t)> set_pixel_color{"xiiigame", 0x10010990, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t(addr, int32_t, int32_t)> get_pixel_color_at{"xiiigame", 0x10010a70, port::Convention::Cdecl}; // and selects it
inline constexpr port::Original<uint32_t(addr, int32_t, int32_t, uint32_t)> set_pixel_color_at{"xiiigame", 0x10010ac0, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, int32_t, int32_t, uint32_t)> next_line{"xiiigame", 0x10010b10, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, int32_t, int32_t, uint32_t)> fill_next_rectangle{"xiiigame", 0x10010d00, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, uint32_t, uint32_t, uint32_t, uint32_t, int32_t, int32_t)> replace_ink_and_paper{"xiiigame", 0x1001bc90, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, uint32_t, uint32_t, uint32_t, int32_t, int32_t)> replace_paper{"xiiigame", 0x1001bd90, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, addr, addr, int32_t, int32_t)> blend_alpha{"xiiigame", 0x10012750, port::Convention::Cdecl}; // to, from, alpha
inline constexpr port::Original<void(addr, addr, uint8_t, uint32_t, int32_t, int32_t)> blend_transparent{"xiiigame", 0x10011100, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, addr, uint8_t, int32_t, int32_t)> blend_plain{"xiiigame", 0x10010f50, port::Convention::Cdecl};
inline constexpr port::Original<int32_t(int32_t, int32_t, int32_t)> matrix_int{"xiiigame", 0x10019430, port::Convention::Cdecl}; // a * b / c
inline constexpr port::Original<uint32_t(addr, int32_t, int32_t)> get_graphic_pixel{"xiiigame", 0x10010330, port::Convention::Cdecl};
// screen
inline constexpr port::Original<int32_t()> screen_width{"xiiigame", 0x1000d9f0, port::Convention::Cdecl};
inline constexpr port::Original<int32_t()> screen_height{"xiiigame", 0x1000da00, port::Convention::Cdecl};
inline constexpr port::Original<int32_t()> bits_per_pixel{"xiiigame", 0x1000da10, port::Convention::Cdecl};
inline constexpr port::Original<addr(int32_t, int32_t, int32_t, int32_t)> create_viewport{"xiiigame", 0x1000dfe0, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> destroy_viewport{"xiiigame", 0x1000e110, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, int32_t, int32_t)> move_viewport{"xiiigame", 0x1000e160, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> print_viewport{"xiiigame", 0x10013210, port::Convention::Cdecl};
inline constexpr port::Original<void()> begin_screen_update{"xiiigame", 0x1000da20, port::Convention::Cdecl};
inline constexpr port::Original<void()> end_screen_update{"xiiigame", 0x1000daa0, port::Convention::Cdecl};
inline constexpr port::Original<void()> stop_background{"xiiigame", 0x1001a530, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t()> get_graphic_memory{"xiiigame", 0x1001a570, port::Convention::Cdecl}; // where new graphics go: video memory or main memory
inline constexpr port::Original<uint32_t(uint32_t)> set_graphic_memory{"xiiigame", 0x1001a550, port::Convention::Cdecl};
inline constexpr port::Original<void()> reset_graphic_memory{"xiiigame", 0x1001a560, port::Convention::Cdecl};
inline constexpr port::Original<bool(addr)> volatile_graphic{"xiiigame", 0x1001c6f0, port::Convention::Cdecl}; // its pixels get lost when another program uses the screen
inline constexpr port::Original<bool(addr)> lost_graphic{"xiiigame", 0x1001c760, port::Convention::Cdecl};

// input, time and the program itself
inline constexpr port::Original<addr(addr, uint32_t, uint32_t)> create_timer{"xiiigame", 0x100165c0, port::Convention::Cdecl}; // function, times in each period, period in milliseconds
inline constexpr port::Original<void(addr)> destroy_timer{"xiiigame", 0x10016650, port::Convention::Cdecl};
inline constexpr port::Original<void(addr, uint32_t, uint32_t)> set_timer{"xiiigame", 0x100166b0, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> start_timer{"xiiigame", 0x100166e0, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> stop_timer{"xiiigame", 0x10016720, port::Convention::Cdecl};
inline constexpr port::Original<void(addr)> set_input_handlers{"xiiigame", 0x10014860, port::Convention::Cdecl};
inline constexpr port::Original<void()> start_input{"xiiigame", 0x10014890, port::Convention::Cdecl};
inline constexpr port::Original<void()> stop_input{"xiiigame", 0x100148a0, port::Convention::Cdecl};
inline constexpr port::Original<void()> enable_cursor{"xiiigame", 0x10014db0, port::Convention::Cdecl};
inline constexpr port::Original<void()> disable_cursor{"xiiigame", 0x10014dd0, port::Convention::Cdecl};
inline constexpr port::Original<void(int32_t*, int32_t*)> get_cursor_position{"xiiigame", 0x10014de0, port::Convention::Cdecl};
inline constexpr port::Original<void()> handle_messages{"xiiigame", 0x1000d340, port::Convention::Cdecl};
inline constexpr port::Original<void()> exit_program{"xiiigame", 0x10004a10, port::Convention::Cdecl};

// icons of file types
inline constexpr port::Original<uint32_t()> get_first_standard_file_info{"xiiigame", 0x100250a0, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t()> get_last_standard_file_info{"xiiigame", 0x10017300, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t()> get_first_custom_file_info{"xiiigame", 0x10017320, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t()> get_last_custom_file_info{"xiiigame", 0x10017340, port::Convention::Cdecl};
inline constexpr port::Original<addr(uint32_t)> get_icon_data{"xiiigame", 0x10017560, port::Convention::Cdecl};
inline constexpr port::Original<addr(uint32_t, addr)> set_icon_data{"xiiigame", 0x10017580, port::Convention::Cdecl};
inline constexpr port::Original<bool(uint32_t, char*)> get_icon_name{"xiiigame", 0x10017510, port::Convention::Cdecl};

// sound
inline constexpr port::Original<uint32_t()> playing_cd_audio{"xiiigame", 0x10018f60, port::Convention::Cdecl}; // the track, 0 = none
inline constexpr port::Original<bool(uint32_t, uint32_t)> play_cd_audio{"xiiigame", 0x10018bb0, port::Convention::Cdecl};
inline constexpr port::Original<bool()> stop_cd_audio{"xiiigame", 0x10018ec0, port::Convention::Cdecl};
inline constexpr port::Original<bool()> pause_cd_audio{"xiiigame", 0x10018f00, port::Convention::Cdecl};
inline constexpr port::Original<bool()> resume_cd_audio{"xiiigame", 0x10018f20, port::Convention::Cdecl};
inline constexpr port::Original<uint32_t(addr)> get_sound_size{"xiiigame", 0x100160f0, port::Convention::Cdecl};
} // namespace hgn::base::platform
