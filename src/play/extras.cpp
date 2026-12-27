#include "play/extras.h"
#include "play/action_names.h"
#include "play/health.h"
#include "play/motion.h"
#include "play/picking.h"
#include "play/shadows.h"
#include "play/world.h"
#include "ui/sprite.h"

namespace hgn::play::extras {
namespace {
Wanted g_wanted;
bool g_picks = false;

void before_children(const XIIIAnimator* a) {     // the layers are drawn one after the other: ground, things, projectiles
    if (!a || XIIIAnimator::pass == XIIIAnimator::Pass::Advance) return;
    if (layer_begins) layer_begins(a);
    if (a == thing_layer().get() && (g_wanted.health || g_picks)) picking::begin_picture(g_wanted.health);
    if (a == thing_layer().get() && g_wanted.shadows) shadows::before_things();
    if (a == projectile_layer().get() && g_wanted.health) health::after_things();
}
bool hides(const XIIISprite* s) { return g_wanted.shadows && shadows::is_dark_spot(s); }
void drawn(const XIIISprite* s, int32_t left, int32_t top) {
    if (g_wanted.shadows) shadows::darken_person(s, left, top);
    if (g_wanted.health) health::after_sprite(s, left, top);
    if (g_wanted.names) action_names::after_sprite(s);
}
} // namespace

void install(const Wanted& w) {
    g_wanted = w;
    XIIIAnimator::before_children = w.shadows || w.health || layer_begins ? &before_children : nullptr;
    sprite::extras = {w.shadows ? &hides : nullptr, w.shadows || w.health || w.names ? &drawn : nullptr, w.motion ? &motion::shift_of : nullptr};
    if (w.names) action_names::install();
}
void begin_with_picking() {
    g_picks = true;
    XIIIAnimator::before_children = &before_children;
}
void forget() {
    shadows::forget();
    motion::forget();
    picking::forget();
    action_names::forget();
    if (mission_ends) mission_ends();
}
Point shift_of(const XIIISprite* s) { return g_wanted.motion ? motion::shift_of(s) : Point{}; }
} // namespace hgn::play::extras
