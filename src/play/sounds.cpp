#include "play/sounds.h"
#include "base/debug.h"
#include "base/random.h"
#include "play/world.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace hgn::play {
// ---- sounds on the map ---------------------------------------------------------------------------------
void Sound2D::play_at(int32_t at_x, int32_t at_y, float loudness, XIIINode* hears) {
    const auto* const all = static_cast<const SoundController*>(list.get());
    x = at_x;
    y = at_y;
    volume = loudness;
    play(hears);
    update(all->ear_x, all->ear_y);
}
void Sound2D::move(int32_t at_x, int32_t at_y) {
    x = at_x;
    y = at_y;
    const auto* const all = static_cast<const SoundController*>(list.get());
    update(all->ear_x, all->ear_y);
}
void Sound2D::change_volume(float loudness) {
    volume = loudness;
    const auto* const all = static_cast<const SoundController*>(list.get());
    update(all->ear_x, all->ear_y);
}
void Sound2D::update(int32_t ear_x, int32_t ear_y) {
    const double right = x - ear_x, down = 2.0 * (y - ear_y); // a step down is half as long on the screen
    const double distance = std::sqrt(right * right + down * down);
    double loudness = (1.7 - std::pow(distance * 0.001, 0.9)) * volume;
    if (loudness > 1) loudness = 1;
    if (!(loudness > 0)) {
        set_volume(-100);
        return;
    }
    const double heard = call<float>(the_mission(), MissionLevel::kVolume) * loudness;
    set_volume(truncate((1 - heard) * -100));
    set_pan(truncate((x - ear_x) * 0.025 * loudness));
}

namespace sounds {
namespace {
template <class F> void for_each_after_first(XIIIList* list, F f) { // the first child is the empty sequence that keeps the sprite going
    for (XIIINode* node = list->first ? list->first->next.get() : nullptr; node;) {
        XIIINode* const next = node->next.get();
        if (f(node)) return;
        node = next;
    }
}
Thing* thing_of(const base::Node* link) { return guest::ptr<Thing>(static_cast<const base::DataNode*>(link)->data); }
base::DataNode* create_link() {
    auto* const link = guest::ptr<base::DataNode>(allocate(sizeof(base::DataNode)));
    return link ? construct_data_node(kProgram, link) : nullptr;
}
base::List* create_links() {
    auto* const list = guest::ptr<base::List>(allocate(sizeof(base::List)));
    return list ? construct_data_list(kProgram, list) : nullptr;
}
void set_thing(base::DataNode* link, Thing* t) { call(link, base::Object::kObjectSlots, t); }
base::Node* find(const base::List* list, const Thing* t) {
    base::Node* link = list->first.get();
    while (link && thing_of(link) != t) link = link->next.get();
    return link;
}
} // namespace
SoundController* controller() { return variable<SoundController>(0x5460cc).get(); }
Speech* speech() { return variable<Speech>(0x5460d0).get(); }
Chants* chants() { return variable<Chants>(0x5460d4).get(); }
XIIISprite* crowds() { return variable<XIIISprite>(0x5460dc).get(); }

Sound2D* create(XIIIList*) {
    auto* const s = guest::ptr<Sound2D>(allocate(sizeof(Sound2D)));
    if (!s) return nullptr;
    sound::construct(s);
    use_table(s, tables::kSound2D);
    s->x = s->y = s->copies = 0;                  // the volume stays unset until the sound is played
    s->original.value = 0;
    return s;
}
void update_volume(Sound2D* s, float) { s->update(s->x, s->y); }
bool do_play(Sound2D* s) { return sound::do_play(s); }
void do_check(Sound2D* s) { if (s->data) XIIIMediaNode::Own::do_check(s); }
void on_stop(Sound2D* s) {
    if (s->receiver) call(s->receiver.get(), XIIISprite::kOnStopSound, s);
    else debug("(SND) 2D-Sound has no parent.\n");
}
void set_ear(SoundController* c, int32_t x, int32_t y) {
    c->ear_x = x;
    c->ear_y = y;
    for (XIIINode* node = c->first.get(); node; node = node->next.get())
        if (auto* const s = object_cast<Sound2D>(node); s && s->is_playing()) s->update(c->ear_x, c->ear_y);
}
XIIIMediaNode* add_copy(SoundController* c, XIIIMediaNode* from) {
    XIIIMediaNode* const copy = sound_list::add_copy(c, from);
    if (!copy) return nullptr;
    if (auto* const original = object_cast<Sound2D>(from)) {
        static_cast<Sound2D*>(copy)->original.value = guest::to_guest(original);
        ++original->copies;
    }
    call(copy, XIIIMediaNode::kSetRepeats, int32_t(from->repeats));
    return copy;
}
void check(SoundController* c) {
    MediaList::check(c);
    for (XIIINode* node = c->first.get(); node;) {
        XIIINode* const next = node->next.get();
        auto* const s = static_cast<Sound2D*>(node);
        if (s->original && !s->is_playing()) {
            --s->original->copies;
            s->stop();
            destroy_object(s);
        }
        node = next;
    }
}

// ---- speech --------------------------------------------------------------------------------------------
void on_populate_speech(Speech* s) {
    base::Random random(kProgram);
    for (float& r : s->randoms) r = float(random.fraction());
    s->next = 0;
    desktop()->append(s);
}
bool speak(SpeechNode* node) {
    struct Name { char text[260]; };
    auto* const all = static_cast<Speech*>(node->list.get());
    const Thing* const t = node->thing.get();
    double chance = all->randoms[all->next] * 27.0;
    if (++all->next >= Speech::kRandoms) all->next = 0;
    int32_t variant = 0;                          // each is a third as likely as the one before
    for (; chance > 3; ++variant) chance *= double(1.0f / 3.0f);
    const char* const what = guest::ref<Ptr<const char>>(kProgram.at(0x531ea0) + uint32_t(node->what) * 4).get();
    const auto load = [&](int32_t number) -> XIIIMediaNode* {
        if (!what) return nullptr;
        port::Temporary<Name> name;
        std::snprintf(name->text, sizeof name->text, "HS%02d%s%1d", int32_t(t->info->picture), what, number);
        return static_cast<XIIIMediaNode*>(controller()->add_loaded(name->text));
    };
    XIIIMediaNode* sound = load(variant);
    if (!sound) sound = load(0);
    node->sound.value = guest::to_guest(sound);
    if (!sound) return false;
    if (sound->is_playing()) node->sound.value = guest::to_guest(add_copy(controller(), sound));
    node->set_data(node->sound.value);
    const Point at = middle_of_cell(t->info->x, t->info->y);
    static_cast<Sound2D*>(node->sound.get())->play_at(at.x, at.y, 1, all);
    return true;
}
void say(Speech* s, Thing* t, int32_t what) {
    constexpr int32_t kDead = 18, kFirstWithoutSpeech = 15;
    if (t->action == kDead || t->info->picture >= kFirstWithoutSpeech) return;
    for (const XIIINode* node = s->first.get(); node; node = node->next.get()) {
        const auto& other = *static_cast<const SpeechNode*>(node);
        if (other.group == int32_t(thing::group_of(t)) && other.owner == t->info->owner && other.what == what) return;
    }
    auto* const node = guest::ptr<SpeechNode>(allocate(sizeof(SpeechNode)));
    if (node) {
        sequence::construct(node);
        use_table(node, tables::kSpeechNode);
        node->thing.value = guest::to_guest(t);
        node->what = what;
        node->sound.value = 0;
        node->group = int32_t(thing::group_of(t));
        node->owner = t->info->owner;
    }
    call(node, Sequence::kSetFramesPerPulse, 24);
    s->append(node);
    if (!speak(node)) destroy_object(node);
}
void on_speech_ends(Speech* s, XIIIMediaNode* sound) {
    for (XIIINode* node = s->first.get(); node;) {
        XIIINode* const next = node->next.get();
        if (static_cast<SpeechNode*>(node)->sound.get() == sound) destroy_object(node);
        node = next;
    }
}

// ---- chants --------------------------------------------------------------------------------------------
namespace {
float volume_of(int32_t singers, double more, double least) { return float(more / (std::exp(-double(singers)) + 1) + least); }
void begin_together(ChantNode* c, int32_t position) {
    if (!c->sound()) return;
    int32_t n = 0, x = 0, y = 0;
    for (const base::Node* link = c->singers->first.get(); link; link = link->next.get(), ++n) {
        const Point at = middle_of_cell(thing_of(link)->info->x, thing_of(link)->info->y);
        x += at.x;
        y += at.y;
    }
    c->x = float(double(x) / n);
    c->y = float(double(y) / n);
    call(c->sound(), XIIIMediaNode::kSetRepeats, 1);
    c->sound()->play_at(truncate(c->x), truncate(c->y), c->volume, c->list.get());
    c->sound()->set_position(position);
}
void add_singer(ChantNode* c, Thing* t) {
    base::DataNode* const link = create_link();
    set_thing(link, t);
    c->singers->append(link);
    if (!c->sound()) return;
    c->volume = volume_of(c->singers->count, double(0.8f), double(0.2f));
    c->sound()->change_volume(c->volume);
}
} // namespace
void on_populate_chants(Chants* c) {
    sprite::add_sequence(c, 24, -1);
    c->all_ended = false;
}
void begin_chant(Chants* all, Thing* t) {
    all->position = 0;
    ThingResource* const kind = t->resource.get();
    if (!kind || kind->kind != 1) return;
    for (XIIINode* node = all->first.get(); node; node = node->next.get()) {
        auto* const c = object_cast<ChantNode>(node);
        if (!c) continue;
        if (c->kind.get() == kind) {
            const base::Node* const first = c->singers->first.get();
            if ((first ? int32_t(thing_of(first)->info->owner) : 0) == t->info->owner) return add_singer(c, t);
        }
        all->position = c->sound() ? c->sound()->position() : 0;
    }
    auto* const c = guest::ptr<ChantNode>(allocate(sizeof(ChantNode)));
    if (c) {
        sequence::construct(c);
        use_table(c, tables::kChantNode);
        c->singers.value = 0;
        c->x = c->y = c->volume = 0;
        c->kind.value = guest::to_guest(kind);
    }
    all->append(c);
    call(c, Sequence::kSetFramesPerPulse, 24);
    c->singers.value = guest::to_guest(create_links());
    constexpr int32_t kChanting = 16;
    c->set_data(uint32_t(c->kind->frames_of(kChanting)));
    add_singer(c, t);
    begin_together(c, all->position);
}
void end_chant(Chants* all, Thing* t) {
    for (XIIINode* node = all->first.get(); node; node = node->next.get()) {
        auto* const c = object_cast<ChantNode>(node);
        if (!c || c->kind.get() != t->resource.get()) continue;
        base::Node* const link = find(c->singers.get(), t);
        if (!link) continue;
        c->singers->remove(link);                 // the original never gives the link back
        c->volume = volume_of(c->singers->count, 0.5, 0.5);
        if (c->sound()) c->sound()->change_volume(c->volume);
        if (!c->singers->count) destroy_object(c);
        return;
    }
}
void on_chant_ends(Chants* all, XIIIMediaNode*) {
    for (XIIINode* node = all->first.get(); node; node = node->next.get())
        if (const auto* const c = object_cast<ChantNode>(node); c && c->sound() && c->sound()->is_playing()) return;
    all->all_ended = true;
}
void on_select_frame_chants(Chants* all) {
    if (!all->all_ended) return;
    all->all_ended = false;
    all->position = 0;
    for (XIIINode* node = all->first.get(); node; node = node->next.get()) if (auto* const c = object_cast<ChantNode>(node)) begin_together(c, all->position);
}
void on_free_chant(ChantNode* c) { if (c->singers) c->singers->delete_this(); }

// ---- fights --------------------------------------------------------------------------------------------
namespace {
Ptr<Sound2D>& fight_loop() { return variable<Sound2D>(0x546370); }
} // namespace
void on_populate_crowds(XIIISprite* all) {
    sprite::add_sequence(all, 24, -1);
    fight_loop().value = 0;
}
FightCrowd* construct_crowd(FightCrowd* c) {
    sequence::construct(c);
    use_table(c, tables::kFightCrowd);
    if (!fight_loop()) {
        fight_loop().value = guest::to_guest(controller()->add_loaded(program_text(0x532a8c)));
        call(fight_loop().get(), XIIIMediaNode::kSetRepeats, -1);
    }
    sequence::set_data(c, fight_loop().get());
    fight_loop()->play_at(0, 0, 0, nullptr);
    c->x = c->y = 0;
    c->people.value = guest::to_guest(create_links());
    c->noise = 0;
    for (auto& s : c->sounds) s.value = 0;
    return c;
}
void on_free_crowd(FightCrowd* c) { if (c->people) c->people->delete_this(); }
void join(FightCrowd* c, Thing* t) {
    c->x = c->x * c->people->count;
    c->y = c->y * c->people->count;
    base::DataNode* const link = create_link();
    c->people->append(link);
    set_thing(link, t);
    c->x = (c->x + t->info->x) / c->people->count;
    c->y = (c->y + t->info->y) / c->people->count;
}
bool step_crowd(FightCrowd* c) {
    constexpr int32_t kDead = 18;
    c->x = c->y = 0;
    for (base::Node* link = c->people->first.get(); link;) {
        base::Node* const next = link->next.get();
        if (const Thing* const t = thing_of(link)) {
            if (t->action == kDead) {
                c->people->remove(link);
                link->delete_this();
            } else {
                c->x = c->x + t->info->x;
                c->y = c->y + t->info->y;
            }
        }
        link = next;
    }
    const int32_t n = c->people->count;
    if (n <= 0) return false;
    c->x = c->x / n;
    c->y = c->y / n;
    const bool is_loud = std::ranges::any_of(c->sounds, [](const Ptr<Sound2D>& s) { return s && s->is_playing(); });
    const float volume = float(1 - 1 / (1 - n * -0.25));
    if (is_loud) {
        c->loop()->change_volume(volume);
        c->noise = c->people->count + 10;
    } else {
        c->noise = c->noise - 1;
        c->loop()->change_volume(c->noise > 0 ? float(volume - double(volume) / c->noise) : 0);
    }
    return c->noise > 0;
}
void move_crowd_sound(FightCrowd* c) { if (c->loop() && c->loop()->is_playing()) c->loop()->move(c->x * kCellWidth, c->y * kCellHeight); }
void add_fight(XIIISprite* all, Thing* t, int32_t action) {
    FightCrowd* crowd = nullptr;
    for_each_after_first(all, [&](XIIINode* node) {
        auto* const c = static_cast<FightCrowd*>(node);
        if (find(c->people.get(), t)) crowd = c;
        return crowd != nullptr;
    });
    if (!crowd) {
        for_each_after_first(all, [&](XIIINode* node) {
            auto* const c = static_cast<FightCrowd*>(node);
            const int32_t x = t->info->x - c->x, y = t->info->y - c->y, reach = (c->people->count + 1) * 3;
            if (x * x + y * y < reach * reach) crowd = c;
            return crowd != nullptr;
        });
        if (!crowd) {
            crowd = guest::ptr<FightCrowd>(allocate(sizeof(FightCrowd)));
            if (crowd) construct_crowd(crowd);
            all->append(crowd);
            call(crowd, Sequence::kSetFramesPerPulse, 24);
        }
        join(crowd, t);
    }
    if (const XIIIObject* const move = t->resource->at(action)) {
        auto* const sound = guest::ptr<Sound2D>(uint32_t(t->resource->frames_of(action)));
        Ptr<Sound2D>& last = crowd->sounds[action];
        if (move && sound && (!last || !last->is_playing())) {
            last.value = guest::to_guest(sound);
            sound->play_at(t->info->x * kCellWidth, t->info->y * kCellHeight, 1, nullptr);
        }
    }
    ++crowd->noise;
}
void on_select_frame_crowds(XIIISprite* all) {
    for_each_after_first(all, [](XIIINode* node) {
        auto* const c = static_cast<FightCrowd*>(node);
        if (step_crowd(c)) move_crowd_sound(c);
        else destroy_object(c);
        return false;
    });
}
} // namespace sounds
} // namespace hgn::play
