#pragma once
// Functions of XIIIGame.dll for folders, archives, clocks and volumes that the menu uses. See base/platform.h.
#include "base/platform.h"

namespace hgn::screens::files {
using port::addr;
enum Folder : int32_t { kGame = 1, kArt = 3 };
inline constexpr uint32_t kRoom = 260;            // of a path
using Path = std::array<char, kRoom>;
struct Clock { uint16_t fields[5]; };             // of the platform layer
static_assert(sizeof(Clock) == 10);
template <class F> using Function = port::Original<F>;
constexpr auto kPlain = port::Convention::Cdecl;

inline constexpr Function<addr(int32_t, const char*, char*)> open_folder{"xiiigame", 0x10016770, kPlain}; // and the first name
inline constexpr Function<bool(addr, char*)> read_folder{"xiiigame", 0x10016ba0, kPlain}; // the next name; false: that was all
inline constexpr Function<bool(int32_t, char*)> get_folder_name{"xiiigame", 0x10016db0, kPlain};
inline constexpr Function<bool(int32_t, const char*)> set_folder_name{"xiiigame", 0x10016f50, kPlain};
inline constexpr Function<bool(int32_t, bool, const char*, char*)> validate_file_name{"xiiigame", 0x100175a0, kPlain}; // finds the file and its extension
inline constexpr Function<bool(const char*, const char*, char*)> append_to_path{"xiiigame", 0x10018450, kPlain};
inline constexpr Function<bool(const char*)> remove_file{"xiiigame", 0x10018530, kPlain};
inline constexpr Function<bool(const char*, const char*)> rename_file{"xiiigame", 0x10018550, kPlain};
inline constexpr Function<addr(const char*, bool)> open_compound{"xiiigame", 0x1001a5e0, kPlain};
inline constexpr Function<bool(addr)> close_compound{"xiiigame", 0x1001aa00, kPlain};
inline constexpr Function<addr(addr, const char*, int32_t*, uint32_t*)> lookup_compound{"xiiigame", 0x1001b170, kPlain};
inline constexpr Function<bool(addr, char*)> get_compound_name{"xiiigame", 0x1001b7b0, kPlain};
inline constexpr Function<bool(Clock*)> get_local_clock{"xiiigame", 0x1001b8c0, kPlain};
inline constexpr Function<void(const Clock*, int32_t*, int32_t*)> clock_to_stamp{"xiiigame", 0x1001bbb0, kPlain}; // milliseconds, date
inline constexpr Function<int32_t()> get_master_volume{"xiiigame", 0x100192a0, kPlain}, get_music_volume{"xiiigame", 0x10019110, kPlain};
inline constexpr Function<int32_t(int32_t)> set_master_volume{"xiiigame", 0x10019370, kPlain}, set_music_volume{"xiiigame", 0x100191e0, kPlain};
} // namespace hgn::screens::files
