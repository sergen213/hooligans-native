#pragma once
// Sounds, films, cursors and joysticks of a level or of the engine, and the lists of them. A node loads what its name says.
#include "ui/calls.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct MovieNode : XIIIMediaNode {                // XIIIMovieNode
    enum Slot : uint32_t { kSetPicture = kXIIIMediaNodeSlots + 2, kCreatePicture, kSetClock };

    Ptr<XIIIGraphicNode> picture;                 // shows the film
    int32_t width, height;
    uint32_t frame_duration;
    Ptr<XIIIMediaNode> clock;                     // sound that the film keeps up with
};
static_assert(sizeof(MovieNode) == 0x4c);
struct MovieList : XIIISortedList { Ptr<XIIIGraphicList> graphics; }; // XIIIMovieList
static_assert(sizeof(MovieList) == 0x3c);
struct MouseNode : XIIINode { int32_t left, top; }; // XIIIMouseNode: the point of the cursor that shows to something
static_assert(sizeof(MouseNode) == 0x30);
#pragma pack(pop)

namespace media_list { XIIISortedList* construct(XIIISortedList*); }
namespace sound_list {
XIIISortedList* construct(XIIISortedList*);
XIIIMediaNode* add_copy(XIIIList*, XIIIMediaNode* sound); // of a sound in this list
} // namespace sound_list
namespace movie_list {
MovieList* construct(MovieList*);
XIIIMediaNode* add(XIIIList*, const char* file, bool stretch, bool with_picture);
} // namespace movie_list

namespace sound {
XIIIMediaNode* construct(XIIIMediaNode*);
bool load_state(XIIIMediaNode*, XIIIStream*);
addr load(XIIIMediaNode*);
void unload(XIIIMediaNode*);
bool is_playing(XIIIMediaNode*);
bool do_play(XIIIMediaNode*);
bool do_stop(XIIIMediaNode*);
bool do_pause(XIIIMediaNode*);
bool do_resume(XIIIMediaNode*);
int32_t position(XIIIMediaNode*);
int32_t set_position(XIIIMediaNode*, int32_t);
uint32_t size(XIIIMediaNode*);
int32_t volume(XIIIMediaNode*);
int32_t set_volume(XIIIMediaNode*, int32_t);
int32_t pan(XIIIMediaNode*);
int32_t set_pan(XIIIMediaNode*, int32_t);
} // namespace sound

// Tells the sprite that uses a sound or a film what happened: its kDo... and its kOn... function.
template <uint32_t DoSlot, uint32_t OnSlot> void tell_sprite(XIIIMediaNode* media) {
    call(media->receiver.get(), DoSlot, media);
    call(media->receiver.get(), OnSlot, media);
}

namespace movie {
MovieNode* construct(MovieNode*);
void do_abort_reference_to(MovieNode*, XIIIObject*);
bool load_state(MovieNode*, XIIIStream*);
bool save_state(XIIIMediaNode*, XIIIStream*);     // of a sound as well
addr load(MovieNode*);
void unload(MovieNode*);
XIIIGraphicNode* set_picture(MovieNode*, XIIIGraphicNode*); // the old one is destroyed
XIIIGraphicNode* create_picture(MovieNode*, bool stretch);
XIIIMediaNode* set_clock(MovieNode*, XIIIMediaNode*);
void do_update(MovieNode*);
uint32_t frames_per_pulse(MovieNode*);            // 0: unknown
bool is_playing(MovieNode*);
bool do_play(MovieNode*);
bool do_stop(MovieNode*);
bool do_pause(MovieNode*);
bool do_resume(MovieNode*);
int32_t position(MovieNode*);
int32_t set_position(MovieNode*, int32_t);
uint32_t duration(MovieNode*);
} // namespace movie

namespace mouse {
XIIIList* construct_list(XIIIList*);
MouseNode* construct(MouseNode*);
addr load(MouseNode*);
void unload(MouseNode*);
void select(MouseNode*);
} // namespace mouse

namespace joystick {
XIIIList* construct_list(XIIIList*);
void find_all(XIIIList*);
XIIINode* construct(XIIINode*);
void unload(XIIINode*);
int32_t set_emulation(XIIINode*, int32_t);        // which events of keys and the mouse it makes
} // namespace joystick
} // namespace hgn::ui
