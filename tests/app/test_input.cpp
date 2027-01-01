// Exercise the window's input path without opening a window or drawing a frame.
#include "app/display.h"
#include <SDL3/SDL.h>
#include <gtest/gtest.h>

namespace hgn::app {
using platform::Button;
using platform::Event;
using platform::kWithControl;
using platform::kWithShift;

class DisplayInput : public testing::Test {
    Display display_{Settings{}, Paths{}};

    static void drain() { for (Event e; platform::next_event(e);) {} }
    void SetUp() override {
        display_.win_w_ = display_.picture_.width = 800;
        display_.win_h_ = display_.picture_.height = 600;
    }
    void TearDown() override {
        platform::post_focus(false);
        drain();
    }

protected:
    void open_edge_menu() {
        display_.picture_.layers.valid = true;
        display_.city_.toggle();
        display_.city_.glide(CityView::kGlide, 0.5, 0.5);
        display_.pointer(21, 301);
        display_.button(Button::Right, true);
        auto& menu = display_.picture_.layers.cutouts.emplace_back();
        menu.kind = game::Cutout::Kind::Menu;
        menu.from = {210, 300}; // at 2x, the centre slides from window x=21 to x=94
        display_.place_menu();
        display_.tell_pointer();
        drain();
    }
    void move(double x, double y) { display_.pointer(x, y); }
    void stick(double x, double y) { display_.set_pointer(x, y); display_.tell_pointer(); }
    void release() { display_.button(Button::Right, false); }
    void expect_city(Event::Type type, int x, int y) {
        Event e;
        ASSERT_TRUE(platform::next_event(e));
        EXPECT_EQ(e.type, type);
        EXPECT_EQ(e.place.part, platform::MousePlace::kCity);
        EXPECT_EQ(e.x, x);
        EXPECT_EQ(e.y, y);
    }
    void key(SDL_Scancode scan, bool down, bool repeat = false) {
        SDL_Event e{};
        e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.scancode = scan;
        e.key.repeat = repeat;
        display_.handle(e);
    }
    void shoulder(SDL_GamepadButton button, bool down) { display_.pad_button(button, down); }
    void unplug() { display_.pad_release(); }
    void focus(bool on) {
        SDL_Event e{};
        e.type = on ? SDL_EVENT_WINDOW_FOCUS_GAINED : SDL_EVENT_WINDOW_FOCUS_LOST;
        display_.handle(e);
    }
    void expect_click(uint32_t modifiers) {
        EXPECT_EQ(platform::key_down(platform::kShiftKey), bool(modifiers & kWithShift));
        EXPECT_EQ(platform::key_down(platform::kControlKey), bool(modifiers & kWithControl));
        drain();
        display_.button(Button::Left, true);
        display_.button(Button::Left, false);
        Event e;
        ASSERT_TRUE(platform::next_event(e));
        EXPECT_EQ(e.type, Event::Type::ButtonDown);
        EXPECT_EQ(e.flags, modifiers | platform::kWithLeft);
        ASSERT_TRUE(platform::next_event(e));
        EXPECT_EQ(e.type, Event::Type::ButtonUp);
        EXPECT_EQ(e.flags, modifiers);
    }
};

TEST_F(DisplayInput, ShiftedMenuTracksIconOnMotionAndReleaseBeforeRedraw) {
    open_edge_menu();
    move(158, 333); // the icon at +32,+16 in the game's picture
    release();
    expect_city(Event::Type::MouseMove, 242, 316);
    expect_city(Event::Type::ButtonUp, 242, 316);
}

TEST_F(DisplayInput, RestingHandKeepsDefaultCommandOnShiftedMenu) {
    open_edge_menu();
    move(27, 295);
    release();
    expect_city(Event::Type::ButtonUp, 210, 300);
}

TEST_F(DisplayInput, ReturningToPressAfterStickMotionDoesNotRepinMenu) {
    open_edge_menu();
    stick(21, 307.5);
    expect_city(Event::Type::MouseMove, 174, 303);
    stick(21, 301);
    release();
    expect_city(Event::Type::MouseMove, 174, 300);
    expect_city(Event::Type::ButtonUp, 174, 300);
}

TEST_F(DisplayInput, OppositeSidesOfShiftAndControlStayHeldIndependently) {
    key(SDL_SCANCODE_LSHIFT, true);
    key(SDL_SCANCODE_RSHIFT, true);
    key(SDL_SCANCODE_RSHIFT, true, true);
    key(SDL_SCANCODE_RCTRL, true);
    key(SDL_SCANCODE_LCTRL, true);
    key(SDL_SCANCODE_LSHIFT, false);
    key(SDL_SCANCODE_RCTRL, false);
    expect_click(kWithShift | kWithControl);
    key(SDL_SCANCODE_RSHIFT, false);
    expect_click(kWithControl);
    key(SDL_SCANCODE_LCTRL, false);
    expect_click(0);
}

TEST_F(DisplayInput, UnplugReleasesOnlyControllerContributions) {
    shoulder(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true);
    key(SDL_SCANCODE_LSHIFT, true);
    key(SDL_SCANCODE_LCTRL, true);
    shoulder(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true);
    key(SDL_SCANCODE_LCTRL, false);
    expect_click(kWithShift | kWithControl);
    unplug();
    expect_click(kWithShift);
    key(SDL_SCANCODE_LSHIFT, false);
    expect_click(0);
}

TEST_F(DisplayInput, SharedModifierHasOnlyOnePressAndOneRelease) {
    key(SDL_SCANCODE_LCTRL, true);
    shoulder(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true);
    key(SDL_SCANCODE_RCTRL, true);
    key(SDL_SCANCODE_LCTRL, false);
    shoulder(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, false);
    Event e;
    ASSERT_TRUE(platform::next_event(e));
    EXPECT_EQ(e.type, Event::Type::KeyDown);
    EXPECT_EQ(e.key, platform::kControlKey);
    EXPECT_FALSE(platform::next_event(e));
    key(SDL_SCANCODE_RCTRL, false);
    ASSERT_TRUE(platform::next_event(e));
    EXPECT_EQ(e.type, Event::Type::KeyUp);
    EXPECT_EQ(e.key, platform::kControlKey);
    EXPECT_TRUE(e.extended);
    EXPECT_FALSE(platform::next_event(e));
}

TEST_F(DisplayInput, FocusLossClearsAllSourcesAndIgnoresBackgroundPresses) {
    key(SDL_SCANCODE_RSHIFT, true);
    key(SDL_SCANCODE_LCTRL, true);
    shoulder(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, true);
    shoulder(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true);
    focus(false);
    key(SDL_SCANCODE_LSHIFT, true);
    shoulder(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true);
    focus(true);
    expect_click(0);
    shoulder(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, true);
    key(SDL_SCANCODE_LCTRL, false); // late release from before the switch
    expect_click(kWithControl);
    shoulder(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, false);
    expect_click(0);
}
} // namespace hgn::app
