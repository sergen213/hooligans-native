#pragma once
// XIIISprite, XIIIControl and the classes on top of them, as far as this module needs them: their members, the numbers of their virtual
// functions, and what the cells and the engine call. src/ui has the functions of these classes.
#include "base/animator.h"
#include "base/platform.h"

namespace hgn::base {
struct XIIICell;
struct XIIIGraphicList;
struct XIIIGraphicNode;
struct XIIIMediaNode;
struct XIIISprite;
#pragma pack(push, 1)
struct Frame : XIIINode {                         // XIIISequenceNode: one picture of a sequence; the data is a XIIIGraphicNode
    static constexpr std::string_view kType = ".?AVXIIISequenceNode@@";
    enum Slot : uint32_t { kLoadGraphic = kXIIINodeSlots, kSaveGraphic, kSetDuration = 64, kSetLeft, kSetTop, kSetLocation, kFrameSlots };

    uint32_t duration;                            // in steps of the sequence
    int32_t left, top;                            // place of the picture in the sprite
    addr turtle;                                  // the graphic, when it is a XIIITurtle

    XIIIGraphicNode* graphic() const { return guest::ptr<XIIIGraphicNode>(data); }
};
static_assert(sizeof(Frame) == 0x38);

struct Sequence : XIIIList {                      // XIIISequenceList: the frames of an animation; the data is the sound that belongs to it
    static constexpr std::string_view kType = ".?AVXIIISequenceList@@";
    enum Slot : uint32_t { kLoadSound = kXIIIListSlots, kSaveSound, kSetFramesPerPulse = 81, kSetRepeats, kGetMaximumSize, kGetMaximumBounds, kSequenceSlots };

    port::Ptr<XIIIGraphicList> graphics;          // where the pictures come from: those of the level
    uint32_t frames_per_pulse;
    int32_t repeats;                              // -1: without end

    XIIIMediaNode* sound() const { return guest::ptr<XIIIMediaNode>(data); }
    Frame* first_frame() const { return static_cast<Frame*>(first.get()); }
};
static_assert(sizeof(Sequence) == 0x40);

struct Body : XIIIList {                          // XIIIBody: nodes with the sprites that move together with another one
    static constexpr std::string_view kType = ".?AVXIIIBody@@";
    port::Ptr<XIIISprite> owner;
};
static_assert(sizeof(Body) == 0x38);

struct XIIISprite : XIIIAnimator {                // a list of sequences
    static constexpr std::string_view kType = ".?AVXIIISprite@@";
    enum Slot : uint32_t {
        kLoadSequence = kXIIIAnimatorSlots, kSaveSequence, kLoadFrame, kSaveFrame, kLoadBody, kSaveBody, kLoadMovie, kSaveMovie,
        kLoadInput = 151, kSaveInput,
        // What the engine calls for an input event, in the order of XIIIEngine::Event. Each calls its kDo... and its kOn... function.
        kKeyDown = 167, kKeyUp, kKeyPress, kMouseClick, kMouseDoubleClick, kMouseDown, kMouseUp, kMouseMove, kMouseEnter, kMouseLeave, kJoyDown, kJoyUp, kJoyMove,
        kDoKeyDown, kDoKeyUp, kDoKeyPress, kDoMouseClick, kDoMouseDoubleClick, kDoMouseDown, kDoMouseUp, kDoMouseMove, kDoMouseEnter, kDoMouseLeave, kDoJoyDown, kDoJoyUp, kDoJoyMove,
        kSetActualBounds, kDoMove, kDoMoved, kDoStartMotion, kDoStopMotion,
        kDoDragging, kDoDrag, kCanDrag, kAfterDrag, kFindReceiver, kDoAbortDrop, kDoDrop, kAfterDrop, kSetDragging, kDoReceive,
        kDoPlaySound, kDoStopSound, kDoPauseSound, kDoResumeSound, kDoPlayMovie, kDoStopMovie, kDoPauseMovie, kDoResumeMovie,
        kSetModal, kCanUseInput, kSelectSequence, kRewind, kSelectFrame, kSetCounters, kSetLocation, kGetMaximumSize, kGetMaximumBounds,
        kSetTransparencyCheck, kSetInput, kSetKeyboardInput, kSetMouseInput, kSetJoystickInput, kSetReceiver, kCanReceive,
        kSetFramesPerPulse, kSetMotion, kSetMotionDuration, kSetMotionDelay, kSetInvisible, kSetMovie, kSetDefaultInputResult,
        kOnKeyDown, kOnKeyUp, kOnKeyPress, kOnMouseClick, kOnMouseDoubleClick, kOnMouseDown, kOnMouseUp, kOnMouseMove, kOnMouseEnter, kOnMouseLeave, kOnJoyDown, kOnJoyUp, kOnJoyMove,
        kOnStartMotion, kOnStopMotion, kOnMove, kOnDrag, kOnDragging, kOnAbortDrop, kOnDrop, kOnReceive,
        kOnPlaySound, kOnStopSound, kOnPauseSound, kOnResumeSound, kOnPlayMovie, kOnStopMovie, kOnPauseMovie, kOnResumeMovie, kXIIISpriteSlots
    };

    addr sounds;                                  // those of the level
    port::Ptr<Sequence> sequence;                 // the one that is shown
    port::Ptr<Frame> frame;
    port::Ptr<Body> body;                         // sprites that belong to this one
    port::Ptr<Body> member_of;                    // the body that this one belongs to
    port::Ptr<XIIINode> movie;
    uint32_t default_frames_per_pulse;
    int32_t sequence_counter;                     // repeats that are left
    int32_t duration_counter;                     // steps that the frame is still shown
    int32_t left, top;
    int32_t actual_left, actual_top, actual_width, actual_height; // of the picture that was drawn
    int32_t motion_x, motion_y, motion_duration, motion_counter, motion_delay, motion_delay_counter;
    int32_t drag_x, drag_y;                       // from the sprite to the mouse
    int32_t old_left, old_top;                    // before it was dragged, with its next node and its cell
    port::Ptr<XIIINode> old_next;
    port::Ptr<XIIISprite> receiver;               // takes what is dragged, wherever it is dropped
    port::Ptr<XIIICell> old_cell;
    bool moving, uses_input, dragging, transparency_check;
    bool mouse_inside, uses_mouse, uses_keyboard, uses_joystick;
    bool invisible, redraw, modal, default_input_result;

    XIIICell* cell() const { return guest::ptr<XIIICell>(list.value); }
    void select_sequence(Sequence* wanted) { port::virtual_call<void>(this, kSelectSequence, wanted); }
    void set_location(int32_t x, int32_t y) { port::virtual_call<void>(this, kSetLocation, x, y); }

    // Between a place on the screen and one in the cell, which can be scrolled.
    int32_t x_in_cell(int32_t x) { return port::Original<int32_t(void*, int32_t)>{"hooligans", 0x4633a0, port::Convention::Thiscall}(this, x); }
    int32_t y_in_cell(int32_t y) { return port::Original<int32_t(void*, int32_t)>{"hooligans", 0x4633c0, port::Convention::Thiscall}(this, y); }
    bool find_mouse(int32_t x, int32_t y) { return port::Original<bool(void*, int32_t, int32_t)>{"hooligans", 0x463490, port::Convention::Thiscall}(this, x, y); } // in the cell
    addr add_sequence(int32_t frames_per_pulse, int32_t repeats) { return port::Original<addr(void*, int32_t, int32_t)>{"hooligans", 0x463d00, port::Convention::Thiscall}(this, frames_per_pulse, repeats); }
    void start_motion() { port::Original<void(void*)>{"hooligans", 0x464650, port::Convention::Thiscall}(this); }
};
static_assert(sizeof(XIIISprite) == 0xbc && offsetof(XIIISprite, left) == 0x64 && offsetof(XIIISprite, mouse_inside) == 0xb4);

struct XIIIControl : XIIISprite {
    static constexpr std::string_view kType = ".?AVXIIIControl@@";
    enum Slot : uint32_t {
        kDoComplete = kXIIISpriteSlots, kDoEnableBodyParts, kDoDisableBodyParts, kCanEnable, kDoEnable, kCanDisable, kDoDisable, kDoEnter, kDoLeave, kSetFocusable, kSetChanged, kDoChange,
        kBeforeExecute, kDoValidate, kDoExecute, kAfterExecute, kDoPopUp, kDoAccept, kDoReject, kDoSkipDraggingRequest, kDoRegister, kDoUnregister, kInitializeLabel,
        kSetLabel, kCreateLabel, kShowCaption, kPlacePart, kCalculateBounds, kSetSide, kSetThickness, kPlaceAtSide, kSetDialogRole, kSetPopUp, kSetShortcut, kSetHotMouse, kCanLeave,
        kSetSize, kSetBevelWidth, kSetBevelStyle, kSetBevelSides, kSetBevel, kCreateBevel, kSetLabelSide, kAttachLabel, kAttachLabelOfWidth, kAttachLabelAt, kAddLabel, kSetCaption,
        kOnComplete, kOnEnable, kOnDisable, kOnEnter, kOnLeave, kOnChange, kOnValidate, kOnExecute, kOnPopUp, kOnAccept, kOnReject, kOnRegister, kOnUnregister, kXIIIControlSlots
    };
    enum Side : int32_t { kLeft, kTop, kRight, kBottom };
    enum DialogRole : int32_t { kNoRole, kAcceptsDialog, kRejectsDialog };
    enum DragState : int32_t { kFixed, kCanBeDragged, kDragRequested, kIsDragged };

    int32_t side_of_cell;                         // 0: none, otherwise Side + 1; the control takes the whole side
    int32_t thickness;                            // of what is at that side
    int32_t dialog_role;
    int32_t size;
    int32_t label_distance;                       // twice the width of the bevel
    int32_t bevel_width;
    uint32_t bevel_style, bevel_sides;
    int32_t label_side;
    port::Ptr<XIIISprite> label, bevel;
    port::Ptr<XIIIObject> popup;
    uint32_t shortcut_key, shortcut_modifiers;
    port::Ptr<XIIINode> hot_mouse;                // cursor while the mouse is over the control
    int32_t drag_state;
    uint32_t draggable;                           // again after it was dropped
    int32_t press_x, press_y;                     // place of the mouse
    uint32_t receives, receives_many;             // what is dropped on it: something, more than one
    bool enabled, changed, can_focus, focused;
    port::Ptr<XIIIList> organization;             // nodes with the registered objects

    void complete() { call(0x45eab0); }
    void enable() { call(0x45ebb0); }
    void disable() { call(0x45ed60); }
    void focus() { call(0x45f2b0); }
    void leave(XIIIControl* next) { port::Original<void(void*, XIIIControl*)>{"hooligans", 0x45f150, port::Convention::Thiscall}(this, next); }

private:
    void call(addr function) { port::Original<void(void*)>{"hooligans", function, port::Convention::Thiscall}(this); }
};
static_assert(sizeof(XIIIControl) == 0x118 && offsetof(XIIIControl, label) == 0xe0 && offsetof(XIIIControl, enabled) == 0x110);
struct XIIIOption : XIIIControl { static constexpr std::string_view kType = ".?AVXIIIOption@@"; }; // one of several, like a radio button

struct XIIIButton : XIIIControl {
    static constexpr std::string_view kType = ".?AVXIIIButton@@";
    enum Slot : uint32_t { kShowState = kXIIIControlSlots, kSetDown, kSetUp, kSetHilited, kSetDimmed, kSetClickSound, kSetHiliteSound, kSetPressed, kXIIIButtonSlots };

    port::Ptr<Sequence> down, up, hilited, dimmed; // dimmed: not enabled; hilited: the mouse is over it
    port::Ptr<XIIIMediaNode> click_sound, hilite_sound;
    int32_t click_delay;                          // steps until the button without a sound does what it is for
    int32_t width, height;                        // of a button without a picture
    bool click_sound_plays;                       // the button does its work when the sound ends
    bool hilite_sound_played, pressed;
    bool with_sound;                              // false while the button itself is executed
};
static_assert(sizeof(XIIIButton) == 0x140);

struct XIIIScrollBar : XIIIButton {
    static constexpr std::string_view kType = ".?AVXIIIScrollBar@@";
    enum Slot : uint32_t {
        kScrollToMouse = kXIIIButtonSlots, kStepBack, kStepForward, kFollowThumb, kDoSetLocation, kShowLocation, kSetHorizontal, kCreateScrollButton, kCreateHomeButton, kGetHomePlace, kSetHomeButton,
        kSetMaximum, kSetStep, kSetPageStep, kLocationOfThumb, kXIIIScrollBarSlots
    };

    port::Ptr<XIIIControl> scrolled;              // a XIIIComplexControl
    port::Ptr<XIIIButton> back_button, forward_button, thumb, home_button;
    int32_t location, maximum;
    int32_t step, page_step;
    bool horizontal;
};
static_assert(sizeof(XIIIScrollBar) == 0x165);
#pragma pack(pop)
} // namespace hgn::base
