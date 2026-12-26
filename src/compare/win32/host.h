#pragma once
// The services of Windows for the original program, on top of src/platform.
#include "platform/events.h"
#include "platform/host.h"
#include "platform/text.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>

namespace hgn::win32 {
using platform::Frame, platform::Host;
using Options = platform::HostOptions;

void install(const Options&, Host&);   // registers every export; call before loading the executable

// Input from the application, in game coordinates. Safe from any thread.
using platform::Button;
using platform::post_mouse_move, platform::post_mouse_button, platform::post_mouse_wheel, platform::post_key, platform::post_text, platform::post_control_char;
using platform::post_focus, platform::post_close, platform::post_task, platform::key_down;
void receive_event(platform::Event&&);                       // for the original XIIIGame.dll: becomes a message of its window
bool window_ready();

// Text conversion between the game's code page 1252 and UTF-8.
using platform::to_utf8;
using platform::to_cp1252;

// Guest path ("save\\save0.x13", "C:\\Hooligans\\...") to a host path; empty when outside the game drive.
std::filesystem::path host_path(std::string_view guest_path, bool for_write);
} // namespace hgn::win32
