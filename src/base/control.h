#pragma once
// XIIISprite and XIIIControl, as far as the cells and the engine need them. Both classes are not rewritten yet.
#include "base/animator.h"

namespace hgn::base {
struct XIIIGraphicNode;
#pragma pack(push, 1)
struct Frame : XIIINode {                         // XIIIFrame: one picture of a sequence; the data is a XIIIGraphicNode
    uint32_t unknown;
    int32_t left, top;                            // place of the picture in the sprite

    XIIIGraphicNode* graphic() const { return guest::ptr<XIIIGraphicNode>(data); }
};
struct XIIISprite : XIIIAnimator {
    static constexpr std::string_view kType = ".?AVXIIISprite@@";
    enum Slot : uint32_t { kOnKeyDown = 167, kInvalidate = 193, kCanUseInput = 217, kSelectSequence, kSetLocation = 222, kSetFramesPerPulse = 232, kSetMotion = 233, kSetMotionDuration };

    uint32_t unknown1;
    port::Ptr<XIIIList> sequences;
    port::Ptr<Frame> frame;
    uint8_t unknown2[12];
    uint32_t default_frames_per_pulse;
    uint8_t unknown7[8];
    int32_t left, top;
    uint8_t unknown3[72];
    bool mouse_inside, uses_mouse, uses_keyboard, uses_joystick;
    bool invisible, redraw, modal, default_input_result;

    int32_t x_on_screen(int32_t x) { return port::Original<int32_t(void*, int32_t)>{"hooligans", 0x4633a0, port::Convention::Thiscall}(this, x); }
    int32_t y_on_screen(int32_t y) { return port::Original<int32_t(void*, int32_t)>{"hooligans", 0x4633c0, port::Convention::Thiscall}(this, y); }
    void find_part(int32_t x, int32_t y) { port::Original<void(void*, int32_t, int32_t)>{"hooligans", 0x463490, port::Convention::Thiscall}(this, x, y); }
    addr add_sequence(int32_t repeats, int32_t pulse) { return port::Original<addr(void*, int32_t, int32_t)>{"hooligans", 0x463d00, port::Convention::Thiscall}(this, repeats, pulse); }
    void start_motion() { port::Original<void(void*)>{"hooligans", 0x464650, port::Convention::Thiscall}(this); }
};
static_assert(sizeof(XIIISprite) == 0xbc && offsetof(XIIISprite, mouse_inside) == 0xb4);

struct XIIIControl : XIIISprite {
    static constexpr std::string_view kType = ".?AVXIIIControl@@";

    uint8_t unknown5[84];
    bool enabled, unknown6, can_focus, focused;
    uint32_t unknown8;

    void complete() { call(0x45eab0); }
    void enable() { call(0x45ebb0); }
    void disable() { call(0x45ed60); }
    void focus() { call(0x45f2b0); }
    void leave(XIIIControl* next) { port::Original<void(void*, XIIIControl*)>{"hooligans", 0x45f150, port::Convention::Thiscall}(this, next); }

private:
    void call(addr function) { port::Original<void(void*)>{"hooligans", function, port::Convention::Thiscall}(this); }
};
static_assert(sizeof(XIIIControl) == 0x118 && offsetof(XIIIControl, enabled) == 0x110);
struct XIIIOption : XIIIControl { static constexpr std::string_view kType = ".?AVXIIIOption@@"; }; // one of several, like a radio button
#pragma pack(pop)
} // namespace hgn::base
