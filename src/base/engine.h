#pragma once
// XIIIEngine, the root of everything on the screen: it has the levels, the clock, the input and what all levels share.
#include "base/level.h"

namespace hgn::base {
#pragma pack(push, 1)
struct XIIIEngine : XIIIAnimator {
    static constexpr std::string_view kType = ".?AVXIIIEngine@@";
    using Color = platform::Color;
    static constexpr uint32_t kSelecting = 0x8000; // flag: another level comes next
    enum Slot : uint32_t {
        kSelect = kXIIIAnimatorSlots, kAnimate, kSetGenerating, kSetLoading, kSetPostPopulate, kSelectLevel, kSetFramesPerPulse, kSetPulseDuration, kSetTransparentColor,
        kLoadFileIcons = 122, kCanTerminate = 134, kSetMouse, kSetFont, kSetSystemFont, kCreateSystemFont, kSetPrinting, kOnKeyDown, kXIIIEngineSlots = 153
    };
    enum Event : uint32_t { kKeyDown, kKeyUp, kKeyPress, kMouseClick, kMouseDoubleClick, kMouseDown, kMouseUp, kMouseMove, kMouseEnter, kMouseLeave, kJoyDown, kJoyUp, kJoyMove, kEvents };
    struct Input {
        port::Ptr<XIIIObject> sprite;             // for which the event is
        uint32_t key, flags;
        int32_t x, y, z;
    };

    port::Ptr<XIIILevel> level, next_level;
    port::Ptr<XIIIList> retired;                  // is destroyed after the next picture
    addr viewport;                                // the whole screen
    port::Ptr<XIIIGraphicList> graphics;
    port::Ptr<XIIIList> mice;
    port::Ptr<XIIINode> mouse;                    // the cursor
    int32_t cursor_count;                         // the cursor can be seen when this is more than 0
    port::Ptr<XIIIList> fonts;
    port::Ptr<XIIINode> font, system_font;
    port::Ptr<XIIIList> joysticks;
    addr input_handlers[kEvents];
    addr clock;                                   // timer of the platform layer
    int32_t screen_width, screen_height, bits_per_pixel;
    uint32_t frames_per_pulse, pulse_duration;    // steps of the clock, and the milliseconds that they take
    uint32_t legacy_defaults[2];                  // initialized by the engine; no known reader in the game
    int32_t nonnegative_option;                   // only the original setter constrains this value
    int32_t label_distance, bevel_width, bevel_style; // of new controls
    Color transparent_color, colors[8];
    bool generating;                              // developers: levels write a file with their pictures and sounds
    bool loading, post_populate, printing;
    port::Ptr<char> picture_names[74];            // standard pictures of buttons
    port::Ptr<char> file_picture_names[14];       // and of disks and files

    void debug_system();
    void debug_and_exit();                        // without a level the program ends
    XIIIGraphicNode* show_picture(const char* name); // in the middle of the screen, only while loading
    XIIINode* add_mouse(const char* name);
    XIIINode* first_mouse() const { return mice ? mice->first.get() : nullptr; }
    void show_cursor(bool show);                  // every call to show it needs one to hide it
    void hide_cursor() { show_cursor(false); }
    int32_t set_cursor_count(int32_t count);
    void finish_populate();
    void retire(XIIIObject* node);

    struct Own {
        static void do_free(XIIIEngine*);
        static void do_abort_reference_to(XIIIEngine*, XIIIObject*);
        static void do_populate(XIIIEngine*);
        static void debug_dump(XIIIEngine*, bool only_missing);
        static void do_timer(XIIIEngine*);
        static void do_select_frame(XIIIEngine* e) { if (e->level) e->level->select_frame(); }
        static void do_animate_frame(XIIIEngine* e) { if (e->level) e->level->animate_frame(); }
        static void do_start(XIIIEngine*);
        static void do_stop(XIIIEngine*);
        static void do_pause(XIIIEngine*);
        static void do_resume(XIIIEngine*);
        static void select(XIIIEngine*);
        static void animate(XIIIEngine*);
        static void set_generating(XIIIEngine* e, bool on) { e->generating = on; }
        static void set_loading(XIIIEngine* e, bool on) { e->loading = on; }
        static void set_post_populate(XIIIEngine* e, bool on) { e->post_populate = on; }
        static XIIILevel* select_level(XIIIEngine*, XIIILevel*); // null when it runs already
        static uint32_t set_frames_per_pulse(XIIIEngine*, uint32_t); // 0: the usual number. The number can only become larger otherwise
        static uint32_t set_pulse_duration(XIIIEngine*, uint32_t);
        static void set_transparent_color(XIIIEngine* e, const Color* c) { e->transparent_color = *c; }
        template <int I> static void set_color(XIIIEngine* e, const Color* c) { e->colors[I] = *c; }
        static void load_file_icons(XIIIEngine*, bool again);
        static int32_t set_nonnegative_option(XIIIEngine* engine, int32_t value) {
            return engine->nonnegative_option = value < 0 ? 0 : value;
        }
        static int32_t set_bevel_width(XIIIEngine*, int32_t);
        static int32_t set_bevel_style(XIIIEngine* e, int32_t v) { return e->bevel_style = v; }
        static void set_printing(XIIIEngine* e, bool v) { e->printing = v; }
        static bool can_terminate(XIIIEngine*);
        static XIIINode* set_mouse(XIIIEngine*, XIIINode*); // null when it is no other loaded cursor of the engine
        static XIIINode* set_font(XIIIEngine*, XIIINode*); // null: the first one
        static XIIINode* set_system_font(XIIIEngine*, XIIINode*);
        static XIIINode* create_system_font(XIIIEngine*);
        template <Event E> static bool on_event(XIIIEngine*, Input* input) { return pass_on(E, input); }
        static bool pass_on(Event, Input*);       // to the sprite; true when it used the event
    };
};
static_assert(sizeof(XIIIEngine) == 0x253 && offsetof(XIIIEngine, transparent_color) == 0xd4 && offsetof(XIIIEngine, picture_names) == 0xf3);
#pragma pack(pop)

// Ours: more pictures between two steps, while something moves evenly. Without them each step has one picture, as in the original.
struct BetweenSteps {
    bool (*wanted)() = nullptr;                   // before the first picture of every step
    void (*show)() = nullptr;                     // the picture that has been drawn
    bool (*next)() = nullptr;                     // waits until it is time for one more; false: the next step comes first
    void (*finish)() = nullptr;                   // tells the sprites where the mouse is now
};
inline BetweenSteps between_steps;

XIIIEngine* the_engine();
XIIIEngine* construct_engine(const Library&, XIIIEngine*);

// What the platform layer calls.
void destroy_engine();
template <XIIIEngine::Event E> bool engine_event(XIIIEngine::Input* input) { return the_engine() && port::virtual_call<bool>(the_engine(), XIIIEngine::kOnKeyDown + uint32_t(E), input); }
void engine_timer();
bool engine_can_terminate();
void engine_store_memory();
void engine_restore_memory();
void fill_application_data();
bool populate_list(XIIIList* list);
void get_mouse_position(void*, int32_t* x, int32_t* y);
} // namespace hgn::base
