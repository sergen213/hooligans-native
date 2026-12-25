#pragma once
// What the player and the desktop do, from any thread. The game takes the events out of a queue on its own thread.
#include <cstdint>
#include <functional>
#include <string_view>

namespace hgn::platform {
enum Key : uint32_t {                             // numbers of Windows
    kLeftButton = 1, kRightButton = 2, kMiddleButton = 4, kShiftKey = 0x10, kControlKey = 0x11, kAltKey = 0x12, kLeftWindowsKey = 0x5b, kRightWindowsKey = 0x5c, kF4Key = 0x73
};
enum InputFlag : uint32_t { kWithLeft = 1, kWithRight = 2, kWithShift = 4, kWithControl = 8, kWithMiddle = 0x10, kWithAlt = 0x20, kWithWindows = 0x40 };

struct Event {
    enum class Type : uint8_t { MouseMove, ButtonDown, ButtonUp, Wheel, KeyDown, KeyUp, Character, Focus, Close, Task };
    Type type;
    bool alt = false, extended = false, repeated = false; // of a key; alt: it was already down
    uint8_t scan_code = 0;
    uint32_t key = 0;                             // or the button, or the character in code page 1252
    uint32_t flags = 0;                           // of the mouse: InputFlag, without Alt and the Windows keys
    int32_t x = 0, y = 0;                         // place of the mouse, or the turn of the wheel
    std::function<void()> task = nullptr;
};

enum class Button { Left, Right, Middle };
void post_mouse_move(int x, int y);               // in pixels of the game
void post_mouse_button(Button, bool down, int x, int y);
void post_mouse_wheel(int delta, int x, int y);   // the game does not use it
void post_key(uint32_t key, uint32_t scan_code, bool extended, bool down, bool repeated);
void post_text(std::string_view utf8);
void post_control_char(uint32_t c);               // Ctrl and a letter, 1 to 26
void post_focus(bool focused);
void post_close();
void post_task(std::function<void()>);            // runs on the thread of the game
bool key_down(uint32_t key);                      // at this moment

// The thread of the game
bool next_event(Event&);                          // false: there is none
void wait_for_event();                            // for a short time

// The original XIIIGame.dll has a queue of its own: then every event goes there.
void set_event_receiver(void (*)(Event&&));
} // namespace hgn::platform
