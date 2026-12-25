#include "ui/sequence.h"
#include "base/debug.h"
#include "base/stream.h"
#include "ui/tables.h"
#include <algorithm>

namespace hgn::ui {
bool save_named(XIIIStream* stream, const XIIINode* resource) {
    if (!stream->write_byte(resource != nullptr)) return false;
    return !resource || (stream->write_byte(0) && stream->write_text(resource->name.get()));
}

namespace frame {
Frame* construct(Frame* f) {
    construct_xiii_node(kProgram, f);
    use_table(f, tables::kFrame);
    f->duration = 1;
    f->left = f->top = 0;
    f->turtle = 0;
    return f;
}
void do_free(XIIINode* node) {
    if (auto* const resource = guest::ptr<XIIINode>(node->data)) {
        node->set_data(0);
        if (resource->name) node->end_reference_to(resource);
        else destroy_object(resource);
    }
    XIIINode::Own::do_free(node);
}
void do_abort_reference_to(Frame* f, XIIIObject* object) {
    if (f->data != guest::to_guest(object)) return;
    XIIINode::Own::set_data(f, 0);
    f->turtle = 0;
}
addr set_data(Frame* f, XIIIGraphicNode* graphic) {
    if (f->data) {
        f->end_reference_to(f->graphic());
        f->turtle = 0;
    }
    XIIINode::Own::set_data(f, guest::to_guest(graphic));
    if (f->data) {
        f->refer_to(f->graphic());
        f->turtle = part_of_class(f->graphic(), ".?AVXIIITurtle@@");
    }
    return f->data;
}
bool load_graphic(Frame* f, XIIIStream* stream) {
    f->set_data(0);
    return load_named(stream, [f](const char* name) {
        const XIIILevel* const level = the_engine()->level.get();
        return level && level->graphics && call<addr>(f, XIIINode::kSetData, level->graphics->add_file(name));
    });
}
bool save_data(XIIINode* node, XIIIStream* stream) { return save_named(stream, guest::ptr<XIIINode>(node->data)); }
void set_duration(Frame* f, uint32_t duration) { f->duration = duration ? duration : 1; }
void set_location(Frame* f, int32_t left, int32_t top) {
    f->left = left;
    f->top = top;
}
} // namespace frame

namespace sequence {
Sequence* construct(Sequence* s) {
    construct_xiii_list(kProgram, s);
    use_table(s, tables::kSequence);
    const XIIILevel* const level = the_engine()->level.get();
    s->graphics.value = level ? level->graphics.value : 0;
    s->frames_per_pulse = the_engine()->frames_per_pulse;
    s->repeats = -1;
    return s;
}
void do_clear(Sequence* s) {
    auto* const sprite = static_cast<XIIISprite*>(s->list.get());
    if (sprite && sprite->sequence.get() == s) call(sprite, XIIISprite::kSelectFrame, 0);
}
void do_abort_reference_to(Sequence* s, XIIIObject* object) { if (s->data == guest::to_guest(object)) XIIINode::Own::set_data(s, 0); }
void dump_fields(Sequence* s) {
    XIIIList::Own::dump_fields(s);
    debug(", FramesPerPulse={}, Repeat={:08X}", int32_t(s->frames_per_pulse), uint32_t(s->repeats));
}
addr set_data(Sequence* s, XIIIMediaNode* sound) {
    if (s->data) {
        s->end_reference_to(s->sound());
        call(s->sound(), XIIIMediaNode::kSetReceiver, 0);
        s->sound()->stop();
    }
    XIIINode::Own::set_data(s, guest::to_guest(sound));
    s->refer_to(s->sound());
    return s->data;
}
bool load_sound(Sequence* s, XIIIStream* stream) {
    s->set_data(0);
    return load_named(stream, [s](const char* name) {
        const XIIILevel* const level = the_engine()->level.get();
        return level && level->sounds && call<addr>(s, XIIINode::kSetData, level->sounds->add_loaded(name));
    });
}
void set_frames_per_pulse(Sequence* s, uint32_t frames) { s->frames_per_pulse = frames ? frames : uint32_t(the_engine()->frames_per_pulse); }
void set_repeats(Sequence* s, int32_t repeats) { s->repeats = std::max(repeats, -1); }

namespace {
template <class F> void for_each_picture(const Sequence* s, F f) {
    for (XIIINode* node = s->first.get(); node; node = node->next.get()) if (node->data) f(*static_cast<const Frame*>(node), *static_cast<const Frame*>(node)->graphic());
}
} // namespace
void get_maximum_size(Sequence* s, int32_t* width, int32_t* height) {
    *height = *width = 0;
    for_each_picture(s, [&](const Frame&, const XIIIGraphicNode& picture) {
        *width = std::max<int32_t>(*width, picture.width);
        *height = std::max<int32_t>(*height, picture.height);
    });
}
void get_maximum_bounds(Sequence* s, int32_t* left, int32_t* top, int32_t* width, int32_t* height) {
    const auto* const sprite = static_cast<const XIIISprite*>(s->list.get());
    if (!sprite) return;
    const int32_t x = sprite->left, y = sprite->top;
    int32_t min_x = x, min_y = y, max_x = x, max_y = y;
    for_each_picture(s, [&](const Frame& f, const XIIIGraphicNode& picture) {
        const int32_t l = picture.blit.left + f.left + x, t = picture.blit.top + f.top + y;
        min_x = std::min(min_x, l);
        min_y = std::min(min_y, t);
        max_x = std::max(max_x, l + picture.width);
        max_y = std::max(max_y, t + picture.height);
    });
    if (!*width || !*height) {
        *left = min_x;
        *top = min_y;
    }
    const int32_t right = std::max(max_x, *left + *width), bottom = std::max(max_y, *top + *height);
    *left = std::min(*left, min_x);
    *top = std::min(*top, min_y);
    *width = right - *left;
    *height = bottom - *top;
}

namespace {
Frame* append_frame(Sequence* s) { return static_cast<Frame*>(s->append(s->create_node())); }
Frame* set_picture(Frame* f, XIIIGraphicNode* graphic, int32_t left, int32_t top, uint32_t duration) {
    if (!f) return nullptr;
    call(f, XIIINode::kSetData, graphic);
    call(f, Frame::kSetLocation, left, top);
    call(f, Frame::kSetDuration, duration);
    return f;
}
} // namespace
Frame* add_filled(Sequence* s, int32_t width, int32_t height, const Color* color, uint32_t duration) {
    Frame* const f = s->graphics ? append_frame(s) : nullptr;
    if (!f) return nullptr;
    call(f, Frame::kSetDuration, duration);
    call(f, XIIINode::kSetData, s->graphics->add_filled(width, height, color, false, 0));
    return f;
}
Frame* add_black(Sequence* s, int32_t width, int32_t height) {
    port::Temporary<Color> black;
    return add_filled(s, width, height, &*black, 1);
}
Frame* add_graphic(Sequence* s, XIIIGraphicNode* graphic, int32_t left, int32_t top, uint32_t duration) {
    return graphic ? set_picture(append_frame(s), graphic, left, top, duration) : nullptr;
}
Frame* add_empty(Sequence* s, int32_t width, int32_t height, uint32_t duration) {
    if (!s->graphics) return nullptr;             // the original crashes
    XIIIGraphicNode* const graphic = create_graphic_node(kProgram);
    if (!graphic) return nullptr;
    s->graphics->append(graphic);
    call(graphic, XIIIGraphicNode::kSetSize, width, height);
    return set_picture(append_frame(s), graphic, 0, 0, duration);
}
Frame* add_file_at(Sequence* s, const char* file, int32_t left, int32_t top, uint32_t duration, bool with_alpha) {
    return s->graphics ? add_graphic(s, s->graphics->add_file_at(file, 0, 0, with_alpha), left, top, duration) : nullptr;
}
Frame* add_file(Sequence* s, const char* file, uint32_t duration) { return add_file_at(s, file, 0, 0, duration, false); }
} // namespace sequence
} // namespace hgn::ui
