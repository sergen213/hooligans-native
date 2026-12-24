#pragma once
// XIIILevel: one screen of the program, a list of cells with the pictures, sounds and films that they need.
#include "base/animator.h"
#include "base/graphic.h"
#include "base/list.h"

namespace hgn::base {
struct XIIICell;
#pragma pack(push, 1)
struct SavedGraphic : Node {                      // tGraphicNode: a graphic that can get lost, and its copy in main memory
    addr graphic, copy;

    struct Own { static void free(SavedGraphic*); };
};
static_assert(sizeof(SavedGraphic) == 24);
SavedGraphic* create_saved_graphic(const Library&, List*);
List* construct_saved_graphics(const Library&, List*); // tGraphicList

struct XIIILevel : XIIIAnimator {
    static constexpr std::string_view kType = ".?AVXIIILevel@@";
    enum Slot : uint32_t {
        kDoPopulateLoader = kXIIIAnimatorSlots, kDoPreLoadSource, kDoPostPopulate, kDoUpdateAudio, kCreateGraphicSource, kCreateSoundSource, kCreateMovieSource,
        kCreateCell, kCreateLoaderButton, kCreateGauge, kDoStoreMemory, kDoRestoreMemory, kCanTerminate, kHasControls, kUnloadSources, kClearSources,
        kMarkSources, kUnmarkSources, kDestroyMarkedSources, kLoadSources, kPreLoadWithPicture, kPreLoadAt, kPreLoadWithButton, kPreLoadSource, kGenerateSource,
        kCanLeave, kSetCanLeave, kSetLeaveMode, kPlayAudio, kStopAudio, kPauseAudio, kResumeAudio, kOnPopulateLoader, kOnPreLoadSource, kOnPostPopulate,
        kOnDestroy, kOnEmpty, kOnFreeze, kOnPause, kOnResume, kOnStart, kOnPlayAudio, kOnStopAudio, kOnPauseAudio, kOnResumeAudio, kOnStoreMemory, kOnRestoreMemory, kXIIILevelSlots
    };
    enum LeaveMode : int32_t { kDestroy, kEmpty, kFreeze, kPause }; // what the engine does with a level when it goes to another one
    // Everything is optional. A place of -1 is the middle of the screen.
    struct Loader {
        const char* background;
        int32_t picture_left, picture_top;
        const char* picture;
        int32_t gauge_left, gauge_top;
        const char *gauge, *gauge_back;           // without a gauge nothing is loaded
        const char* sound;
        int32_t button_left, button_top;
        const char* button[5];                    // its pictures
    };

    // State of the engine while another level runs.
    addr mouse;
    int32_t cursor_count;
    addr font;
    uint32_t frames_per_pulse, pulse_duration, engine_frame_counter, engine_frame;
    port::Ptr<XIIICell> loader_cell;
    port::Ptr<XIIIAnimator> loader_gauge, loader_button; // only while the loader is on the screen
    port::Ptr<XIIIGraphicList> graphics;
    port::Ptr<XIIISortedList> sounds, movies;
    uint32_t first_track, last_track;             // music from the CD
    int32_t audio_repeat, audio_repeats_left;     // less than 0: without end
    int32_t leave_mode;
    uint32_t unknown;
    bool can_leave, playing_audio;
    uint8_t unused[2];
    port::Ptr<List> saved_graphics;

    void store_memory();                          // when the player goes to another program
    void restore_memory();
    void preload(const Loader& loader);

    struct Own {
        static void do_free(XIIILevel*);
        static void do_clear(XIIILevel*);
        static void do_populate(XIIILevel*);
        static void debug_dump(XIIILevel*, bool only_missing);
        static void do_timer(XIIILevel*);
        static void do_animate_frame(XIIILevel*);
        static bool can_start(XIIILevel*);
        static void do_update_audio(XIIILevel*);
        static addr create_sound_source(const Library&, XIIILevel*);
        static addr create_movie_source(const Library&, XIIILevel*);
        static addr create_loader_button(const Library&, XIIILevel*);
        static addr create_gauge(const Library&, XIIILevel*);
        static void do_store_memory(XIIILevel*);
        static void do_restore_memory(XIIILevel*);
        static bool has_controls(XIIILevel*);
        static void unload_sources(XIIILevel*);
        static void clear_sources(XIIILevel*);
        static void mark_sources(XIIILevel*);     // as no longer needed
        static void unmark_sources(XIIILevel*);
        static void destroy_marked_sources(XIIILevel*);
        static void load_sources(XIIILevel*);
        static void preload_with_picture(XIIILevel*, const char* background, const char* picture, int32_t gauge_left, int32_t gauge_top, const char* gauge, const char* gauge_back, const char* sound);
        static void preload_at(XIIILevel*, const char* background, int32_t picture_left, int32_t picture_top, const char* picture, int32_t gauge_left, int32_t gauge_top,
            const char* gauge, const char* gauge_back, const char* sound);
        static void preload_with_button(XIIILevel*, const char* background, const char* picture, int32_t gauge_left, int32_t gauge_top, const char* gauge, const char* gauge_back, const char* sound,
            int32_t button_left, int32_t button_top, const char* a, const char* b, const char* c, const char* d, const char* e);
        static void preload(XIIILevel*, const Loader&);
        static void generate_source(XIIILevel*, const char* file);
        static bool can_leave(XIIILevel* l, int32_t*) { return l->can_leave; }
        static void set_can_leave(XIIILevel* l, bool can) { l->can_leave = can; }
        static void set_leave_mode(XIIILevel* l, int32_t mode) { l->leave_mode = mode; }
        static bool play_audio(XIIILevel*, uint32_t first, uint32_t last, int32_t repeat);
        static bool stop_audio(XIIILevel*);
        static bool pause_audio(XIIILevel*);
        static bool resume_audio(XIIILevel*);
        static void on_freeze(XIIILevel* l) { port::virtual_call<void>(l, kOnPause); }
        static void on_pause(XIIILevel*);
        static void on_resume(XIIILevel*);
        static void on_start(XIIILevel*);
    };

private:
    void add_loader_picture(XIIIGraphicNode* picture, int32_t left, int32_t top);
};
static_assert(sizeof(XIIILevel) == 148 && offsetof(XIIILevel, graphics) == 0x68 && offsetof(XIIILevel, can_leave) == 0x8c);
#pragma pack(pop)

XIIILevel* construct_level(const Library&, XIIILevel*);
XIIILevel* create_level(const Library&);
} // namespace hgn::base
