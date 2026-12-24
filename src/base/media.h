#pragma once
// XIIIMediaNode: something that takes time to play. Sounds and films are derived from it.
#include "base/animator.h"

namespace hgn::base {
#pragma pack(push, 1)
struct XIIIMediaNode : XIIINode {
    static constexpr std::string_view kType = ".?AVXIIIMediaNode@@";
    enum Slot : uint32_t {
        kSetStarted = 66, kIsPlaying, kCanPlay, kDoPlay, kOnPlay, kCanStop, kDoStop, kOnStop, kCanPause, kDoPause, kOnPause, kCanResume, kDoResume, kOnResume,
        kGetPosition, kDoSetPosition, kGetSize, kDoSetVolume = 84, kDoSetPan = 86, kDoUpdate, kDoCheck, kSetReceiver, kSetRepeats, kXIIIMediaNodeSlots
    };
    enum Action : int32_t { kPlay, kStop, kPause, kResume };

    port::Ptr<XIIINode> receiver;                 // hears about the changes
    int32_t last_position, repeats;               // repeats: 0 is once, -1 without end
    bool started, paused, frozen;                 // frozen: its level waits
    uint8_t unused;

    bool play(XIIINode* receiver);
    bool stop();
    bool pause();
    bool resume();
    void perform(Action action, XIIINode* receiver);
    bool is_playing() { return data && port::virtual_call<bool>(this, kIsPlaying); }
    int32_t position() { return data ? port::virtual_call<int32_t>(this, kGetPosition) : -1; }
    int32_t set_position(int32_t value) { return data ? port::virtual_call<int32_t>(this, kDoSetPosition, value) : -1; }
    int32_t size() { return data ? port::virtual_call<int32_t>(this, kGetSize) : 0; }
    int32_t set_volume(int32_t value) { return data ? port::virtual_call<int32_t>(this, kDoSetVolume, value) : 0; }
    int32_t set_pan(int32_t value) { return data ? port::virtual_call<int32_t>(this, kDoSetPan, value) : 0; }
    void update() { if (data) port::virtual_call<void>(this, kDoUpdate); }
    void check() { if (data) port::virtual_call<void>(this, kDoCheck); }

    struct Own {
        static void do_free(XIIIMediaNode*);
        static addr set_data(XIIIMediaNode*, addr data);
        static void set_repeats(XIIIMediaNode* n, int32_t repeats) { n->repeats = repeats < 0 ? -1 : repeats; }
        static void set_started(XIIIMediaNode*, bool started);
        static bool can_play(XIIIMediaNode* n) { return n->repeats != 0; }
        static bool can_stop(XIIIMediaNode* n) { return n->started; }
        static bool can_pause(XIIIMediaNode* n) { return !n->paused; }
        static bool can_resume(XIIIMediaNode* n) { return n->paused; }
        static int32_t get_position(XIIIMediaNode*) { return -1; }
        static int32_t do_set_position(XIIIMediaNode*, int32_t) { return -1; }
        static void do_check(XIIIMediaNode*);     // finds out that it has come to its end
    };

private:
    void tell_receiver(Slot slot) { if (receiver && receiver->list) port::virtual_call<void>(this, slot); }
};
static_assert(sizeof(XIIIMediaNode) == 56);
#pragma pack(pop)

XIIIMediaNode* construct_media_node(const Library&, XIIIMediaNode*);
XIIIMediaNode* create_media_node(const Library&);

// Lists of media, which are the sounds and the films of a level.
struct MediaList {
    static void update(XIIIList* media);
    static void check(XIIIList* media);
    static void stop(XIIIList* media);
    static void freeze(XIIIList* media);          // remembers what plays and how far it is
    static void unfreeze(XIIIList* media);
};
} // namespace hgn::base
