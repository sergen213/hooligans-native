#pragma once
// XIIIAnimator: a list whose state changes with every step of the clock. The engine, levels, cells and sprites are animators.
#include "base/node.h"

namespace hgn::base {
#pragma pack(push, 1)
struct XIIIAnimator : XIIIList {
    static constexpr std::string_view kType = ".?AVXIIIAnimator@@";
    enum Slot : uint32_t {
        kAnimatorProperties = kXIIIListSlots, kDoTimer = 83, kUpdateTimer, kCanSelectFrame, kDoSelectFrame, kDoPrepareFrame, kDoAnimateFrame, kDoNextFrame, kSetAnimating,
        kBeforeStart, kCanStart, kDoStart, kAfterStart, kBeforeStop, kCanStop, kDoStop, kAfterStop, kDoPause, kDoResume,
        kCanPrevent, kDoPrevent, kCanForce, kDoForce, kOnStart, kOnStop, kOnPrevent, kOnForce, kOnTimer, kOnSelectFrame, kXIIIAnimatorSlots
    };

    // animate_frame() draws and goes on to the next picture of each animation. Our pictures between two steps need these apart.
    enum class Pass { Whole, Draw, Advance };
    static inline Pass pass = Pass::Whole;
    static inline void (*before_children)(const XIIIAnimator*) = nullptr; // ours: may draw something behind the children of this one
    static inline bool (*rests)(const XIIIAnimator*) = nullptr; // ours: true: it is drawn, but time stands still for it and its children

    uint32_t frame_counter, frame;                // all steps since the start; and within one pulse of the engine
    bool animating, prevented;                    // prevented: cannot be started
    uint8_t unused[2];

    void timer();
    void select_frame();
    void animate_frame();
    void start_animation();
    void stop_animation();
    void pause_animation();
    void resume_animation();
    void prevent_animation();                     // stops it and keeps it stopped
    void force_animation();                       // takes that back and starts it

    struct Own {
        static bool do_assign(XIIIAnimator*, XIIIObject* other);
        static void do_free(XIIIAnimator*);
        static void do_clear(XIIIAnimator*);
        static void do_timer(XIIIAnimator* a) { a->each(&XIIIAnimator::timer); }
        static void update_timer(XIIIAnimator*);
        static void do_select_frame(XIIIAnimator* a) { a->each(&XIIIAnimator::select_frame); }
        static void do_animate_frame(XIIIAnimator* a) {
            if (before_children) before_children(a);
            a->each(&XIIIAnimator::animate_frame);
        }
        static void set_animating(XIIIAnimator* a, bool on) { a->animating = on; }
        static void do_start(XIIIAnimator* a) { a->each(&XIIIAnimator::start_animation); }
        static void do_stop(XIIIAnimator* a) { a->each(&XIIIAnimator::stop_animation); }
        static void do_pause(XIIIAnimator* a) { a->each(&XIIIAnimator::pause_animation); }
        static void do_resume(XIIIAnimator* a) { a->each(&XIIIAnimator::resume_animation); }
    };

private:
    void each(void (XIIIAnimator::*function)());  // for the children, which are animators as well
};
static_assert(sizeof(XIIIAnimator) == 64);
#pragma pack(pop)

XIIIAnimator* construct_animator(const Library&, XIIIAnimator*);
XIIIAnimator* create_animator(const Library&);
} // namespace hgn::base
