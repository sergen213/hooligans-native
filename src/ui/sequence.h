#pragma once
// XIIISequenceList and XIIISequenceNode: animations and their pictures.
#include "base/stream.h"
#include "ui/calls.h"

namespace hgn::ui {
// Resources in a file are only their names. A byte says whether there is one, the next one is 0. False when it cannot be loaded.
template <class Find> bool load_named(XIIIStream* stream, Find find) { // find(const char* name)
    port::Temporary<bool> there, unknown;
    if (!stream->read_bool(&*there)) return false;
    if (!*there) return true;
    if (!stream->read_bool(&*unknown) || *unknown) return false;
    port::Temporary<Text> name;
    const bool found = stream->read_text(&*name) && find(name->data.get());
    name->clear();
    return found;
}
bool save_named(XIIIStream* stream, const XIIINode* resource);

namespace frame {
Frame* construct(Frame*);
void do_free(XIIINode*);                          // of a sequence as well: what has a name belongs to the level
void do_abort_reference_to(Frame*, XIIIObject*);
addr set_data(Frame*, XIIIGraphicNode*);
bool load_graphic(Frame*, XIIIStream*);
bool save_data(XIIINode*, XIIIStream*);           // of a sequence as well
void set_duration(Frame*, uint32_t);              // at least 1
void set_location(Frame*, int32_t left, int32_t top);
} // namespace frame

namespace sequence {
Sequence* construct(Sequence*);
void do_clear(Sequence*);
void do_abort_reference_to(Sequence*, XIIIObject*);
void dump_fields(Sequence*);
addr set_data(Sequence*, XIIIMediaNode* sound);
bool load_sound(Sequence*, XIIIStream*);
void set_frames_per_pulse(Sequence*, uint32_t);   // 0: as many as the engine
void set_repeats(Sequence*, int32_t);
void get_maximum_size(Sequence*, int32_t* width, int32_t* height);
// Makes the rectangle so large that all pictures fit, at the place of the sprite. An empty one is replaced.
void get_maximum_bounds(Sequence*, int32_t* left, int32_t* top, int32_t* width, int32_t* height);

// A new frame at the end; null when there is no picture or no memory.
Frame* add_filled(Sequence*, int32_t width, int32_t height, const Color*, uint32_t duration);
Frame* add_black(Sequence*, int32_t width, int32_t height);
Frame* add_graphic(Sequence*, XIIIGraphicNode*, int32_t left, int32_t top, uint32_t duration);
Frame* add_empty(Sequence*, int32_t width, int32_t height, uint32_t duration);
Frame* add_file_at(Sequence*, const char* file, int32_t left, int32_t top, uint32_t duration, bool with_alpha);
Frame* add_file(Sequence*, const char* file, uint32_t duration);
} // namespace sequence
} // namespace hgn::ui
