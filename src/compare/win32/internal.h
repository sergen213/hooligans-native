#pragma once
#include "core/log.h"
#include "compare/machine.h"
#include "runtime/guest.h"
#include "runtime/sync.h"
#include "compare/win32/host.h"

namespace hgn::win32 {
using namespace hgn::guest;
using log::Cat;
extern Options g_options;
extern Host* g_host;

constexpr uint32_t kInvalidHandle = 0xffffffff;
constexpr const char* kGuestDir = "C:\\Hooligans";      // the merged view of installation and save folder
constexpr const char* kExeName = "Hooligans.exe";

void register_kernel32();
void register_files();
void register_locale();
void register_user32();
void register_gdi32();
void register_misc();        // ole32, version, mpr, shell32
void register_winmm();
void register_mixer();       // the volume controls in winmm
void register_winsock();
void register_ddraw();
addr create_direct_draw();
addr create_multimedia_stream(); // DirectShow's IAMMultiMediaStream, amstream.cpp
addr create_direct_sound();
void register_dsound();
struct Pixels;
Pixels surface_pixels(addr surface);
std::span<const uint8_t> find_resource(uint32_t module, const char* name, const char* type);

uint32_t now_ms();           // timeGetTime
void post_message(uint32_t hwnd, uint32_t m, uint32_t w, uint32_t l); // any thread

#define HGN_EXPORT(dll, fn) export_symbol(dll, #fn, stdcall_thunk<fn>(#fn))
} // namespace hgn::win32
