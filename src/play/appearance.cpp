// HGAppearance: the sprite of a thing. It has a part for each further sequence of the thing and, for a unit, a sprite with signs above it.
#include "play/effects.h"
#include "play/resources.h"
#include "play/sounds.h"
#include "play/world.h"
#include "ui/body.h"
#include "ui/control.h"
#include "ui/sprite.h"

namespace hgn::play::appearance {
void on_populate(Appearance* s) {
    s->exact_x = float(s->left);
    s->exact_y = float(s->top);
    const auto add = [s](auto* part) {
        s->cell()->append(part);
        body::attach(s->body.get(), part);
        part->populate();
    };
    for (int32_t i = 1; i < s->resource->part_count(); ++i) {
        XIIISprite* const part = guest::ptr<XIIISprite>(allocate(sizeof(XIIISprite)));
        if (part) {
            sprite::construct(part);
            use_table(part, tables::kAppearancePart);
        }
        add(part);
        part->prevent_animation();
        part->set_location(0, 0);
    }
    call(s, XIIISprite::kSetInput, true);
    if (s->thing->is_unit()) {
        Emoticon* const signs = guest::ptr<Emoticon>(allocate(sizeof(Emoticon)));
        if (signs) emoticon::construct(signs, s->thing.get());
        add(signs);
        signs->set_location(0, -40);
    }
    s->prevent_animation();
    order_parts(s);
    s->flags = s->flags | sprite_flag::kAppearance;
}
void on_free(Appearance* s) {
    if (s->resource && resources::of_mission()) resources::stop_using(resources::of_mission(), s->resource.get());
}

// ---- mouse ---------------------------------------------------------------------------------------------
namespace {
uint32_t click_flags(const Input* input) { // as MissionLevel::kClickThing and kClickGround want them, without the way of clicking
    return (input->key & key::kRightButton ? 2 : 1) | (input->flags & 12) << 1 | (input->flags & 32);
}
bool click(Appearance* s, uint32_t flags) { return s->hovered && call<bool>(the_mission(), MissionLevel::kClickThing, s->thing.get(), flags); }
void hover(const Appearance* s, bool on) { call(the_mission(), MissionLevel::kHover, s->thing.get(), on); }
} // namespace
bool on_click(Appearance* s, Input* input) { return click(s, click_flags(input)); }
bool on_double_click(Appearance* s, Input* input) { return click(s, click_flags(input) | 64); }
bool on_mouse_down(Appearance* s, Input* input) { return click(s, click_flags(input) | 4); }
bool on_mouse_move(Appearance* s, Input* input) {
    if (!s->mouse_inside) return false;
    const XIIICell* const c = s->cell();
    const bool on = !is_transparent(s, uint32_t(c->offset_x + input->x - c->left), c->offset_y + input->y - c->top);
    if (on != s->hovered) {
        s->hovered = on;
        hover(s, on);
    }
    return false;
}
bool on_mouse_enter(Appearance* s, Input*) {
    if (s->resource->kind == 1) {                 // people are small: the whole rectangle counts
        s->hovered = true;
        hover(s, true);
    } else {
        s->mouse_inside = true;
        s->hovered = false;
    }
    return false;
}
bool on_mouse_leave(Appearance* s, Input*) {
    if (s->resource->kind == 1) {
        s->hovered = true;                        // stays true in the original
        hover(s, false);
        return false;
    }
    s->mouse_inside = false;
    if (s->hovered) hover(s, false);
    s->hovered = false;
    return false;
}
bool is_transparent(Appearance* s, uint32_t x, int32_t y) {
    const auto lies_in = [&](const XIIISprite* p) {
        return int32_t(x) >= p->actual_left && int32_t(x) < p->actual_width + p->actual_left && y >= p->actual_top && y < p->actual_height + p->actual_top;
    };
    XIIISprite* found = lies_in(s) ? s : nullptr;
    if (!found) sprite::for_each_part(s, [&](XIIISprite* part) { if (lies_in(part)) found = part; });
    if (!found) return true;
    return sprite::is_transparent(found, int32_t(s->resource->color_mode == 2 ? x & ~1u : x), y);
}

// ---- place and motion ----------------------------------------------------------------------------------
void place(Appearance* s, int32_t x, int32_t y) {
    s->exact_x = float(x);
    s->exact_y = float(y);
    s->set_location(x, y);
    if (s->mark) s->mark->set_location(x, y);
    if (s->shadow) s->shadow->set_location(x, y);
}
void begin_motion(Appearance* s, int32_t steps, float x, float y) {
    s->step_x = float(double(x) / steps);
    s->exact_x = float(s->left);
    s->exact_y = float(s->top);
    s->step_y = float(double(y) / steps);
    call(s, XIIISprite::kSetMotionDuration, steps);
    call(s, XIIISprite::kSetMotion, 0, 0);
    s->start_motion();
}
void on_stop_motion(Appearance* s) { s->step_x = s->step_y = 0; }
void on_move(Appearance* s) {
    const auto is_zero = [](float v) { return !(v < 0) && !(v > 0); };
    if (is_zero(s->step_x) && is_zero(s->step_y)) return;
    const double x = double(s->step_x) + s->exact_x;
    const float y = float(double(s->step_y) + s->exact_y);
    s->exact_x = float(x);
    s->exact_y = y;
    sprite::set_location(s, truncate(x), truncate(y));
    for (XIIISprite* const other : {s->mark.get(), s->shadow.get()}) if (other) other->set_location(truncate(s->exact_x), truncate(s->exact_y));
}
Appearance* order_parts(Appearance* s) {
    XIIIList* const cell = s->list.get();
    if (!cell) {
        sprite::for_each_part(s, [](XIIISprite* part) { if (part->list) part->list->remove(part); });
        return s;
    }
    for (XIIISprite* const other : {s->shadow.get(), s->mark.get()}) if (other) call(other, XIIINode::kMoveBefore, s);
    sprite::for_each_part(s, [&](XIIISprite* part) {
        s->list->append(part);
        call(part, XIIINode::kMoveBefore, s);
    });
    return s;
}

// ---- pictures ------------------------------------------------------------------------------------------
void set_mark(Appearance* s, XIIISprite* mark) {
    XIIISprite* const old = s->mark.get();
    if (old && mark) return;
    if (mark) {
        mark->set_location(s->left, s->top);
        layers::add_sprite(thing_layer().get(), mark);
    } else if (old) {
        layers::remove_sprite(thing_layer().get(), old);
    }
    s->mark.value = guest::to_guest(mark);
}
namespace {
void create_shadow(Appearance* s) {
    if (!s->thing->is_unit() || s->thing->is_out_of_play()) return;
    auto* const shadow = guest::ptr<Shadow>(allocate(sizeof(Shadow)));
    if (shadow) {
        sprite::construct(shadow);
        use_table(shadow, tables::kShadow);
        shadow->number = 1;
    }
    s->shadow.value = guest::to_guest(shadow);
    layers::add_sprite(thing_layer().get(), shadow);
    shadow->populate();
    shadow->set_location(s->left, s->top);
    shadow->start_animation();
}
} // namespace
void show_shadow(Appearance* s, bool on) {
    if (on) {
        if (!s->shadow) create_shadow(s);
    } else if (s->shadow) {
        layers::remove_sprite(thing_layer().get(), s->shadow.get());
        the_engine()->retire(s->shadow.get());
        s->shadow.value = 0;
    }
}
void show(Appearance* s, bool on) {
    if (!on) {
        if (s->mark) s->mark->stop_animation();
        if (s->shadow) {
            layers::remove_sprite(thing_layer().get(), s->shadow.get());
            destroy(s->shadow);
        }
        sprite::for_body<&XIIIAnimator::prevent_animation>(s);
        s->prevent_animation();
        return;
    }
    if (s->mark) s->mark->start_animation();
    if (call<bool>(the_mission(), MissionLevel::kShowsShadows) && !s->shadow) create_shadow(s);
    else s->shadow.value = 0;
    if (s->sequence) {
        sprite::for_body<&XIIIAnimator::force_animation>(s);
        s->force_animation();
    }
    const ThingInfo& i = *s->thing->info;
    show_action(s, i.step, i.x, i.y, i.direction, guest::ptr<Move>(i.action.value));
}
void select_picture(Appearance* s, int32_t action, uint32_t direction, int32_t color) {
    if (s->sequence)
        if (auto* const cached = object_cast<CachedSequence>(guest::ptr<XIIIObject>(uint32_t(s->sequence->id)))) { // the id of such a sequence is the address of its node in the cache
            s->select_sequence(nullptr);
            cached->release();
        }
    const ThingResource* const r = s->resource.get();
    const auto select = [&](XIIISprite* part, int32_t second, int32_t third) {
        const addr sequence = r->animation(action, second, third);
        if (sequence) part->select_sequence(guest::ptr<Sequence>(sequence));
        return sequence != 0;
    };
    if (!r->parts) {
        if (select(s, uint8_t(direction), color) || !repairs_scenery || s->sequence) return;
        action = 0;
        select(s, uint8_t(direction), color);
        return;
    }
    const XIIINode* node = s->body->first.get();
    if (!select(s, 0, r->color_mode == 2 ? 0 : color)) return;
    for (int32_t number = 1; node; node = node->next.get(), ++number) {
        auto* const part = guest::ptr<XIIISprite>(node->data);
        if (!select(part, number, color)) return;
        part->force_animation();
    }
}
void show_action(Appearance* s, int32_t step, int32_t x, int32_t y, uint32_t direction, Move* action) {
    constexpr int32_t kObjectDuration = 9;        // the kind of thing for which moves have the duration of actions of objects
    const Thing* const t = s->thing.get();
    const bool is_object = t->is_object() && action->number >= 2 && action->number <= 9;
    const int32_t steps = uint8_t(action->duration(is_object ? kObjectDuration : int32_t(t->info->picture), t->info->direction));
    const auto* const move = static_cast<const ResourceMove*>(s->resource->at(action->number));
    const bool moves = move && move->moves;
    const float dx = float(action->step_x(int32_t(direction)) * kCellWidth), dy = float(action->step_y(int32_t(direction)) * kCellHeight);
    const Point end = middle_of_cell(x, y);
    place(s, end.x, end.y);
    if (!steps) return select_picture(s, 0, direction, int32_t(thing::color(t)));
    select_picture(s, action->number, direction, int32_t(thing::color(t)));
    const int32_t done = std::max(step, 0) % steps;
    if (!done) return begin_motion(s, steps, moves ? dx : 0, moves ? dy : 0);
    if (!moves) {
        begin_motion(s, steps - done, 0, 0);
    } else if (dx != 0 || dy != 0) {
        const uint32_t before = uint8_t((int32_t(direction & 0xff) - action->turn) % 8);
        const int32_t from_x = x - action->step_x(int32_t(before)), from_y = y - action->step_y(int32_t(before));
        const Point from = middle_of_cell(from_x, from_y);
        const float done_x = float(double(dx) * done / float(steps)), done_y = float(double(dy) * done / float(steps));
        place(s, truncate(double(from.x) + done_x), truncate(double(from.y) + done_y));
        begin_motion(s, steps - done, float(double(dx) - done_x), float(double(dy) - done_y));
    }
    // The picture that belongs to this moment.
    const Frame* frame = s->frame.get();
    const Sequence* const sequence = s->sequence.get();
    int32_t repeats = s->sequence_counter, shown = 0;
    for (int32_t rest = done; rest > 0 && frame;) {
        const int32_t duration = int32_t(frame->duration);
        if (rest < duration) {
            shown += rest;
            break;
        }
        rest -= duration;
        frame = static_cast<const Frame*>(frame->next.get());
        if (frame || (repeats != -1 && repeats < 2)) continue;
        frame = sequence->first_frame();
        if (repeats != -1) --repeats;
    }
    call(s, XIIISprite::kSetCounters, repeats, shown);
    call(s, XIIISprite::kSelectFrame, frame);
}

// ---- sounds --------------------------------------------------------------------------------------------
void move_sound(Appearance* s, int32_t x, int32_t y) { if (auto* const sound = object_cast<Sound2D>(s->sound.get())) sound->move(x, y); }
void stop_sound(Appearance* s) { if (s->sound) s->sound->stop(); }
void on_stop_sound(Appearance* s, XIIIMediaNode* sound) { if (s->sound.get() == sound) s->sound.value = 0; }
void play_action_sound(Appearance* s, int32_t action) {
    enum : int32_t { kFirstFight = 11, kLastFight = 13, kChanting = 16, kSilent = 20, kHum = 29 };
    auto* sound = object_cast<Sound2D>(guest::ptr<XIIINode>(uint32_t(s->resource->frames_of(action))));
    if (!sound) return;
    if (XIIIMediaNode* const old = s->sound.get()) {
        if (auto* const last = object_cast<Sound2D>(old)) if ((last == sound || last->original.get() == sound) && last->repeats == -1 && last->is_playing()) return;
        old->stop();
    }
    if (s->resource->kind == 1 && action == kChanting) return;
    if (sound->is_playing()) {
        const int32_t repeats = sound->repeats;
        sound = static_cast<Sound2D*>(sound_list::add_copy(files()->sounds.get(), sound));
        call(sound, XIIIMediaNode::kSetRepeats, repeats);
    }
    if (s->thing->is_unit()) {
        if (action >= kFirstFight && action <= kLastFight) return sounds::add_fight(sounds::crowds(), s->thing.get(), action);
        if (action == kSilent) return;
        if (action != kHum) s->sound.value = guest::to_guest(sound);
    } else {
        s->sound.value = guest::to_guest(sound);
    }
    sound->play_at(s->left, s->top, 1, s);
}
} // namespace hgn::play::appearance
