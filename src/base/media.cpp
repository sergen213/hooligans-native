#include "base/media.h"

namespace hgn::base {
void XIIIMediaNode::Own::do_free(XIIIMediaNode* node) {
    port::virtual_call<void>(node, kSetReceiver, 0);
    XIIINode::Own::do_free(node);
}
addr XIIIMediaNode::Own::set_data(XIIIMediaNode* node, addr data) {
    XIIINode::Own::set_data(node, data);
    port::virtual_call<void>(node, kSetReceiver, 0);
    port::virtual_call<void>(node, kSetRepeats, 1);
    port::virtual_call<void>(node, kSetStarted, false);
    return node->data;
}
void XIIIMediaNode::Own::set_started(XIIIMediaNode* node, bool started) {
    node->started = started;
    node->paused = node->frozen = false;
}
bool XIIIMediaNode::play(XIIINode* new_receiver) {
    stop();
    if (!data || !port::virtual_call<bool>(this, kCanPlay)) return false;
    port::virtual_call<void>(this, kSetReceiver, new_receiver);
    port::virtual_call<void>(this, kSetStarted, true);
    if (!port::virtual_call<bool>(this, kDoPlay)) return false;
    tell_receiver(kOnPlay);
    return true;
}
bool XIIIMediaNode::stop() {
    if (!data || !port::virtual_call<bool>(this, kCanStop)) return false;
    port::virtual_call<void>(this, kSetStarted, false);
    if (!is_playing()) return false;
    const bool stopped = port::virtual_call<bool>(this, kDoStop);
    tell_receiver(kOnStop);
    return stopped;
}
bool XIIIMediaNode::pause() {
    if (!data || !port::virtual_call<bool>(this, kCanPause)) return false;
    port::virtual_call<void>(this, kSetStarted, false);
    paused = true;
    if (!port::virtual_call<bool>(this, kIsPlaying)) return false;
    const bool done = port::virtual_call<bool>(this, kDoPause);
    tell_receiver(kOnPause);
    return done;
}
bool XIIIMediaNode::resume() {
    if (!data || !port::virtual_call<bool>(this, kCanResume)) return false;
    port::virtual_call<void>(this, kSetStarted, true);
    const bool done = port::virtual_call<bool>(this, kDoResume);
    tell_receiver(kOnResume);
    return done;
}
void XIIIMediaNode::perform(Action action, XIIINode* new_receiver) {
    if (action == kPlay) { play(new_receiver); return; }
    if (new_receiver) port::virtual_call<void>(this, kSetReceiver, new_receiver);
    if (action == kStop) stop();
    else if (action == kPause) pause();
    else if (action == kResume) resume();
}
void XIIIMediaNode::Own::do_check(XIIIMediaNode* node) {
    if (node->frozen || !node->started || node->is_playing()) return;
    port::virtual_call<void>(node, kSetStarted, false);
    node->tell_receiver(kOnStop);
}

XIIIMediaNode* construct_media_node(const Library& library, XIIIMediaNode* node) {
    construct_xiii_node(library, node);
    node->table = library.at(library.media_node);
    node->receiver.value = 0;
    node->last_position = 0;
    node->repeats = 1;
    node->started = node->paused = node->frozen = false;
    return node;
}
XIIIMediaNode* create_media_node(const Library& library) {
    const auto node = guest::ptr<XIIIMediaNode>(allocate(sizeof(XIIIMediaNode)));
    return node ? construct_media_node(library, node) : nullptr;
}

namespace {
template <class F> void for_each(XIIIList* media, F f) { for (XIIINode* node = media->first.get(); node; node = node->next.get()) f(static_cast<XIIIMediaNode*>(node)); }
} // namespace
void MediaList::update(XIIIList* media) { for_each(media, [](XIIIMediaNode* n) { n->update(); }); }
void MediaList::check(XIIIList* media) { for_each(media, [](XIIIMediaNode* n) { n->check(); }); }
void MediaList::stop(XIIIList* media) {
    for_each(media, [](XIIIMediaNode* n) {
        port::virtual_call<void>(n, XIIIMediaNode::kSetStarted, false);
        if (n->data) port::virtual_call<void>(n, XIIIMediaNode::kDoStop);
    });
}
void MediaList::freeze(XIIIList* media) {
    for_each(media, [](XIIIMediaNode* n) {
        if (!n->data) return;
        n->frozen = port::virtual_call<bool>(n, XIIIMediaNode::kIsPlaying);
        if (n->frozen) port::virtual_call<void>(n, XIIIMediaNode::kDoPause);
        n->last_position = port::virtual_call<int32_t>(n, XIIIMediaNode::kGetPosition);
    });
}
void MediaList::unfreeze(XIIIList* media) {
    for_each(media, [](XIIIMediaNode* n) {
        if (!n->data) return;
        port::virtual_call<void>(n, XIIIMediaNode::kDoSetPosition, int32_t(n->last_position));
        if (n->frozen) port::virtual_call<void>(n, XIIIMediaNode::kDoResume);
        n->frozen = false;
    });
}
} // namespace hgn::base
