#include "platform/program.h"
#include "platform/archive.h"
#include "platform/cd_audio.h"
#include "platform/drive.h"
#include "platform/events.h"
#include "platform/film.h"
#include "platform/input.h"
#include "platform/names.h"
#include "platform/pointer.h"
#include "platform/report.h"
#include "platform/screen.h"
#include "platform/sound.h"
#include "platform/text.h"
#include <algorithm>
#include <utility>

namespace hgn::platform {
namespace {
Information g_information{};
addr g_end = 0;
bool g_running = false;                           // until the program is told to end
bool g_focused = false, g_shown = false;          // both are needed for a step. Not shown: the player just came back
Pace g_pace = [](uint32_t, uint32_t due, uint32_t) { sleep_until(due); return get_system_up_time(); };

template <class R = void> R call(addr function) { return port::Original<R()>::call(function, port::Convention::Cdecl); }

void read_screen_settings(const Settings& settings) {
    constexpr const char* kSection = "DirectDraw";
    // The original only knew some sizes. The settings are written by our launcher, and every size works.
    g_screen_width = settings.number(kSection, "ScreenWidth").value_or(640);
    g_screen_height = settings.number(kSection, "ScreenHeight").value_or(480);
    g_bits_per_pixel = 16;
    g_draw_in_video_memory = settings.truth(kSection, "VideoDrawing").value_or(false);
    g_blend_directly = settings.truth(kSection, "DirectBlending").value_or(false);
    g_sound_enabled = settings.truth("DirectSound", "Enabled").value_or(true);
}
void close_all() {
    g_running = false;
    if (const addr end = std::exchange(g_end, 0)) call(end);
    close_films();
    close_sounds();
    save_volumes();
    destroy_regions();
    close_compound(g_archive.get());
    release_file_types();
    stop_input();
}
Result finish(Result result) {
    report("The program ends with result {}.", int32_t(result));
    close_debug_file();
    return result;
}
[[noreturn]] void end_process(Result result) {
    guest::request_exit(uint32_t(result));
    guest::exit_thread(uint32_t(result));
}
bool may_exit() { return !g_information.may_exit || call<bool>(g_information.may_exit); }
bool ready_for_steps() { return g_timer && g_timer->running && g_focused && g_shown && g_running; }

// While the city is enlarged. The buttons act where the player saw the mouse, although the map may have been scrolled since.
void send_placed_button(const Event& e, int32_t x, int32_t y) {
    const bool down = e.type == Event::Type::ButtonDown;
    int32_t now_x = x, now_y = y;
    if (mouse_hooks.follow) mouse_hooks.follow(e.place, now_x, now_y);
    const uint32_t before = e.key != kLeftButton && e.key != kRightButton ? e.flags : down ? e.flags & ~e.key : e.flags | e.key; // both have the same number as key and as flag
    if (now_x != g_mouse_x || now_y != g_mouse_y || g_mouse_part != e.place.part) {
        g_mouse_part = e.place.part;
        send_mouse_move(before, now_x, now_y);
    }
    send_button(e.key, e.flags, down, now_x, now_y);
    if (now_x != x || now_y != y) send_mouse_move(e.flags, x, y);
}
void handle(const Event& e) {
    const bool wanted = g_shown && input_started();
    const int32_t x = uint16_t(e.x), y = uint16_t(e.y);
    switch (e.type) {
    case Event::Type::MouseMove:
        g_mouse_part = e.place.part;
        if (wanted) { send_mouse_move(e.flags, x, y); break; }
        g_mouse_x = x;
        g_mouse_y = y;
        break;
    case Event::Type::ButtonDown: case Event::Type::ButtonUp:
        if (!wanted) break;
        if (e.place.part) send_placed_button(e, x, y);
        else send_button(e.key, e.flags, e.type == Event::Type::ButtonDown, x, y);
        break;
    case Event::Type::KeyDown: case Event::Type::KeyUp: {
        const bool down = e.type == Event::Type::KeyDown, used = wanted && send_key(e.key, down);
        if (down && !used && e.alt && e.key == kF4Key) post_close();
        break;
    }
    case Event::Type::Character: if (wanted) send_character(e.key); break;
    case Event::Type::Focus:
        g_focused = true;
        g_shown = false;
        break;
    case Event::Type::Close: if (g_running) g_running = !may_exit(); break;
    case Event::Type::Task: e.task(); break;
    case Event::Type::Wheel: break;
    }
}
void do_step(Timer& t) {
    const uint32_t now = g_pace(get_system_up_time(), t.due, t.step);
    if (now < t.due && now >= t.last) return;
    const bool due = now >= t.due;                // else the clock was set back
    t.last = now;
    t.due = now + t.step;
    if (due) call(t.function);
}
} // namespace

void set_pace(Pace pace) { g_pace = pace; }

void inform(Information* information) {
    g_information = {};
    information->bytes = std::min<uint32_t>(information->bytes, sizeof g_information);
    std::memcpy(&g_information, information, information->bytes);
}
Result initialize(Program* program, addr start, addr end) {
    g_program.value = guest::to_guest(program);
    g_end = 0;
    open_debug_file(DebugMode(program->debug_mode));
    const Settings settings;
    read_screen_settings(settings);
    read_folder_names(settings);
    if (!make_screens()) { close_all(); return finish(Result::NoWindow); }
    if (const auto name = settings.text("Source", "Name")) {
        const port::Temporary<Path> file;
        put(file->data(), name->substr(0, file->size() - 1));
        g_archive.value = guest::to_guest(open_compound(file->data(), false));
        if (!g_archive) {
            tell_player("The archive " + to_utf8(*name) + " of the game cannot be opened.");
            close_all();
            return finish(Result::NoWindow);
        }
    }
    read_file_types(settings);
    load_volumes();
    g_focused = g_shown = true;
    if (start) {
        if (!call<bool>(start)) { close_all(); return finish(Result::NoStart); }
        g_end = end;
    }
    return Result::Success;
}
Result run() {
    g_running = true;
    while (!guest::has_exited()) {
        if (!g_running) {
            stop_input();
            for (Event e; next_event(e);) handle(e); // what came before the end
            close_all();
            break;
        }
        if (g_focused && !g_shown) {
            if (g_information.shown_again) call(g_information.shown_again);
            g_shown = true;
        }
        if (ready_for_steps()) do_step(*g_timer);
        else if (Event e; next_event(e)) handle(e);
        else wait_for_event();
    }
    return finish(Result::Success);
}
void handle_messages() {
    check_windows_keys();
    for (Event e; input_started() && ready_for_steps() && next_event(e);) handle(e);
}
void exit_program() {
    if (!may_exit()) return;
    close_all();
    end_process(finish(Result::Success));
}
void error_message(const char* text) {
    write_debug(text);
    tell_player(to_utf8(text) + "\n\nThe game ends now.");
    close_all();
    end_process(finish(Result::Aborted));
}
} // namespace hgn::platform
