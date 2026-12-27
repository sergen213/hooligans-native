#include "base/animator.h"
#include "base/engine.h"

namespace hgn::base {
namespace {
void tell(XIIIAnimator* a, uint32_t slot) { port::virtual_call<void>(a, slot); }
bool ask(XIIIAnimator* a, uint32_t slot) { return port::virtual_call<bool>(a, slot); }
bool is_at_rest(const XIIIAnimator* a) { return XIIIAnimator::rests && XIIIAnimator::rests(a); }
} // namespace

void XIIIAnimator::each(void (XIIIAnimator::*function)()) {
    for (XIIINode* node = first.get(); node; node = node->next.get()) (static_cast<XIIIAnimator*>(node)->*function)();
}
void XIIIAnimator::timer() {
    if (!animating || is_at_rest(this)) return;
    tell(this, kDoTimer);
    tell(this, kOnTimer);
    tell(this, kUpdateTimer);
}
void XIIIAnimator::select_frame() {
    if (!animating || is_at_rest(this) || !ask(this, kCanSelectFrame)) return;
    tell(this, kOnSelectFrame);
    if (animating) tell(this, kDoSelectFrame);
    if (animating) tell(this, kDoPrepareFrame);
}
void XIIIAnimator::animate_frame() {
    if (!animating) return;
    if (is_at_rest(this)) {
        if (pass == Pass::Advance) return;
        const Pass whole = pass;
        pass = Pass::Draw;
        tell(this, kDoAnimateFrame);
        pass = whole;
        return;
    }
    tell(this, kDoAnimateFrame);
    if (pass != Pass::Draw && ask(this, kCanSelectFrame)) tell(this, kDoNextFrame);
}
void XIIIAnimator::start_animation() {
    if (prevented) return;
    stop_animation();
    if (animating) return;
    tell(this, kBeforeStart);
    if (!ask(this, kCanStart)) return;
    frame_counter = frame = 0;
    animating = true;
    tell(this, kDoStart);
    tell(this, kOnStart);
    tell(this, kAfterStart);
}
void XIIIAnimator::stop_animation() {
    if (!animating) return;
    tell(this, kBeforeStop);
    if (!ask(this, kCanStop)) return;
    animating = false;
    tell(this, kDoStop);
    tell(this, kOnStop);
    tell(this, kAfterStop);
}
void XIIIAnimator::pause_animation() {
    if (!animating) return;
    animating = false;
    tell(this, kDoPause);
}
void XIIIAnimator::resume_animation() {
    if (animating) return;
    animating = !prevented;
    tell(this, kDoResume);
}
void XIIIAnimator::prevent_animation() {
    if (!ask(this, kCanPrevent)) return;
    prevented = true;
    tell(this, kDoPrevent);
    tell(this, kOnPrevent);
    stop_animation();
}
void XIIIAnimator::force_animation() {
    if (!ask(this, kCanForce)) return;
    prevented = false;
    tell(this, kDoForce);
    tell(this, kOnForce);
    start_animation();
}

bool XIIIAnimator::Own::do_assign(XIIIAnimator* a, XIIIObject* other) {
    if (!XIIIList::Own::do_assign(a, other)) return false; // the original calls itself again and again here
    const auto* const source = object_cast<XIIIAnimator>(other);
    if (!source) return false;
    a->frame_counter = source->frame_counter;
    a->frame = source->frame;
    a->animating = source->animating;
    a->prevented = source->prevented;
    return true;
}
void XIIIAnimator::Own::do_free(XIIIAnimator* a) {
    a->animating = false;
    a->prevented = true;
    XIIINode::Own::do_free(a);
}
void XIIIAnimator::Own::do_clear(XIIIAnimator* a) {
    a->frame_counter = a->frame = 0;
    a->animating = a->prevented = false;
}
void XIIIAnimator::Own::update_timer(XIIIAnimator* a) {
    ++a->frame_counter;
    a->frame = (a->frame + 1) % the_engine()->frames_per_pulse;
}

XIIIAnimator* construct_animator(const Library& library, XIIIAnimator* a) {
    construct_xiii_list(library, a);
    a->table = library.at(library.animator);
    a->frame_counter = a->frame = 0;
    a->animating = a->prevented = false;
    a->unused[0] = a->unused[1] = 0;
    return a;
}
XIIIAnimator* create_animator(const Library& library) {
    const auto a = guest::ptr<XIIIAnimator>(allocate(sizeof(XIIIAnimator)));
    return a ? construct_animator(library, a) : nullptr;
}
} // namespace hgn::base
