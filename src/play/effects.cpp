#include "play/effects.h"
#include "base/random.h"
#include "base/stream.h"
#include "play/sounds.h"
#include "ui/sequence.h"
#include <cstdio>

namespace hgn::play {
// ---- projectiles ---------------------------------------------------------------------------------------
namespace projectiles {
namespace {
// Kinds of Weapon::splash_kind. The letter is that in the names of the pictures.
constexpr int32_t kKinds = 9, kLengths = 15, kSoundsOfKind = 4;
constexpr char kLetters[] = "_BM_GF_W_";
enum Kind : int32_t { kBrick = 1, kMolotovBottle = 2, kGrenade = 4, kFirework = 5, kBomb = 7, kTearGas = 8 };

struct Pictures { Ptr<Sequence> of[kKinds][kLengths]; }; // by the number of steps
struct Sounds { Ptr<XIIIMediaNode> of[kKinds][kSoundsOfKind]; };
Ptr<Pictures>& pictures() { return variable<Pictures>(0x5463b4); }
Ptr<Sounds>& impact_sounds() { return variable<Sounds>(0x5463b0); }
Ptr<Sequence>& shadow() { return variable<Sequence>(0x5463b8); }

struct Name { char text[16]; };
Sequence* create_sequence() {
    auto* s = guest::ptr<Sequence>(allocate(sizeof(Sequence)));
    if (s) sequence::construct(s);
    call(s, Sequence::kSetFramesPerPulse, 24);
    return s;
}
XIIIGraphicNode* with_key(XIIIGraphicNode* g) {
    call(g, XIIIGraphicNode::kSetDefaultSourceKey);
    return g;
}
void fill(int32_t kind, Sequence* s) { for (auto& p : pictures()->of[kind]) p.value = guest::to_guest(s); }
} // namespace
void load_pictures() {
    XIIISortedList* const all_sounds = files()->sounds.get();
    XIIIGraphicList* const graphics = the_engine()->level->graphics.get();
    pictures().value = allocate(sizeof(Pictures));
    impact_sounds().value = allocate(sizeof(Sounds));
    char* const name = guest::ptr<char>(kProgram.at(0x532b40)); // "PROJX0000", in the memory of the program as in the original
    for (int32_t kind = 0; kind < kKinds; ++kind) {
        name[4] = kLetters[kind];
        switch (kind) {
        case kBrick: {
            Sequence* const s = create_sequence();
            with_key(sequence::add_file_at(s, program_text(0x532b34), -1, -1, 1, false)->graphic());
            fill(kind, s);
            break;
        }
        case kMolotovBottle: case kGrenade: case kFirework: case kTearGas: {
            Ptr<XIIIGraphicNode> turned[12];
            for (int32_t i = 0; i < 12; ++i) {
                name[8] = char('0' + i % 10);
                name[7] = char('0' + i / 10);
                turned[i].value = guest::to_guest(graphics->add_file(name));
            }
            for (int32_t length = 0; length < kLengths; ++length) { // one turn during the flight
                Sequence* const s = create_sequence();
                pictures()->of[kind][length].value = guest::to_guest(s);
                const float step = float(12.0 / (length + 1));
                float at = step * 0.5f;
                for (int32_t i = 0; i < length; ++i) {
                    sequence::add_graphic(s, turned[truncate(at)].get(), 0, 0, 1);
                    at = float(double(at) + step);
                }
            }
            break;
        }
        case kBomb: {                             // lies there and blinks faster and faster
            Sequence* const s = create_sequence();
            const port::Temporary<Color> purple;
            *purple = {255, 0, 255};
            with_key(sequence::add_filled(s, 1, 1, &*purple, 20)->graphic());
            for (uint32_t duration = 13; duration > 0; --duration) {
                with_key(sequence::add_file_at(s, program_text(0x532b28), 0, 0, duration, false)->graphic());
                with_key(sequence::add_file_at(s, program_text(0x532b1c), 0, 0, duration, false)->graphic());
            }
            call(s, Sequence::kSetRepeats, 1);
            fill(kind, s);
            break;
        }
        default: fill(kind, nullptr);
        }
        auto& own = impact_sounds()->of[kind];
        const auto load = [&](addr text) { return guest::to_guest(all_sounds->add_loaded(program_text(text))); };
        const auto load_one = [&](addr text) { own[3].value = own[2].value = own[1].value = own[0].value = load(text); };
        switch (kind) {
        case kBrick:
            own[0].value = load(0x532b14);
            own[1].value = load(0x532b0c);
            own[2].value = load(0x532b04);
            own[3].value = load(0x532afc);
            break;
        case kMolotovBottle: load_one(0x532ae8); break;
        case kGrenade: load_one(0x532ae0); break;
        case kFirework: load_one(0x532af0); break;
        case kBomb: load_one(0x52a49c); break;
        default: for (auto& p : own) p.value = 0;
        }
    }
    Sequence* const s = guest::ptr<Sequence>(allocate(sizeof(Sequence)));
    if (s) sequence::construct(s);
    shadow().value = guest::to_guest(s);
    call(s, Sequence::kSetFramesPerPulse, 24);
    with_key(sequence::add_file_at(s, program_text(0x532ad4), -1, -1, 1, false)->graphic())->set_alpha_factor(51);
}
void destroy_pictures() {
    destroy_object(shadow().get());
    for (auto& of_kind : pictures()->of)
        for (int32_t i = 0; i < kLengths; ++i) if (!i || of_kind[i].value != of_kind[0].value) destroy_object(of_kind[i].get()); // the shared one only once
}
void on_populate(Projectile* p) {
    auto* const s = guest::ptr<XIIISprite>(allocate(sizeof(XIIISprite)));
    if (s) sprite::construct(s);
    p->shadow.value = guest::to_guest(s);
    layers::add_sprite(thing_layer().get(), s);
    p->shadow->populate();
    p->shadow->select_sequence(shadow().get());
    p->shadow->start_animation();
}
void begin(Projectile* p, int32_t steps, float distance_x, float distance_y) {
    const auto set_motion = [p](int32_t duration) {
        call(p, XIIISprite::kSetMotionDuration, duration);
        call(p, XIIISprite::kSetMotion, 0, 0);
    };
    Sequence* s;
    if (steps <= 0) {
        s = pictures()->of[p->kind][0].get();
        if (!s) {
            p->prevent_animation();
        } else {
            int32_t duration = -1;
            if (s->repeats != -1) {
                duration = 0;
                for (const Frame* f = s->first_frame(); f; f = static_cast<const Frame*>(f->next.get())) duration += int32_t(f->duration);
                duration *= s->repeats;
            }
            set_motion(duration);
            p->start_x = p->left;
            p->start_y = p->top;
            p->distance_x = p->distance_y = p->time = 0;
            p->step = 1;
        }
    } else {
        steps = std::min(steps, kLengths - 1);
        s = pictures()->of[p->kind][steps].get();
        if (!s) {
            p->prevent_animation();
        } else {
            base::Random random(kProgram);
            p->start_x = p->left + random.up_to(5) - 2;
            p->start_y = p->top + random.up_to(5) - 2;
            p->distance_x = distance_x;
            p->distance_y = distance_y;
            p->time = 0;
            p->step = 1.0f / float(steps);
            set_motion(steps);
        }
    }
    p->start_motion();
    p->shadow->set_location(p->start_x, p->start_y);
    p->select_sequence(s);
    p->start_animation();
}
void on_stop_motion(Projectile* p) {
    p->distance_x = p->distance_y = 0;
    if (p->shadow) {
        p->shadow->stop_animation();
        layers::remove_sprite(thing_layer().get(), p->shadow.get());
        destroy_object(p->shadow.get());
    }
    p->stop_animation();
    base::Random random(kProgram);
    XIIIMediaNode* sound = impact_sounds()->of[p->kind][random.up_to(3)].get();
    if (sound && sound->is_playing()) sound = sound_list::add_copy(files()->sounds.get(), sound);
    if (!sound) return;
    const float volume = p->kind == kBrick ? float(random.fraction() * 0.5 + double(0.3f)) : 1;
    static_cast<Sound2D*>(sound)->play_at(p->left, p->top, volume, nullptr);
}
void on_move(Projectile* p) {
    const auto is_zero = [](float v) { return !(v < 0) && !(v > 0); };
    if (is_zero(p->distance_x) && is_zero(p->distance_y)) return;
    // It leaves a hand 20 pixels above the ground; the longer the flight, the higher the parabola.
    const double exact = double(p->time) + p->step;
    const float t = float(exact);
    const double from_top = exact * 2 - 1;        // -1 to 1
    const float parabola = float((1 - from_top * from_top) * (4.5 / p->step));
    const float height = float(parabola + (1.0 - t) * 20);
    const float y = float(double(p->distance_y) * t);
    p->time = t;
    const int32_t x = truncate(double(p->distance_x) * t);
    call(p->shadow.get(), XIIISprite::kSetLocation, x + p->start_x, truncate(y) + p->start_y);
    p->set_location(x + p->start_x, truncate(double(y) - height) + p->start_y);
}
} // namespace projectiles

// ---- signs ---------------------------------------------------------------------------------------------
namespace emoticon {
namespace {
struct Signs {
    Ptr<Sequence> feelings[Emoticon::kSigns], none, arrested, arrested_policeman, cup, love, money;
};
Signs& signs() { return guest::ref<Signs>(kProgram.at(0x5463c8)); }
} // namespace
Emoticon* construct(Emoticon* e, Thing* t) {
    sprite::construct(e);
    use_table(e, tables::kEmoticon);
    e->thing.value = guest::to_guest(t);
    for (float& s : e->shown) s = 15;
    e->special = false;
    return e;
}
void load_pictures() {
    auto* const stream = guest::ptr<XIIIFileStream>(allocate(sizeof(XIIIFileStream)));
    if (stream) construct_file_stream(stream);
    stream->open_compound(platform::get_compound());
    const auto load = [stream](const char* name, Ptr<Sequence>& to) {
        const port::Temporary<int32_t> kind;
        const port::Temporary<uint32_t> size;
        if (!platform::lookup_compound(platform::get_compound(), name, &*kind, &*size)) return false;
        to.value = guest::to_guest(load_object(kProgram, stream, nullptr));
        return true;
    };
    char* const name = guest::ptr<char>(kProgram.at(0x532ba4)); // "Emo00.q13"
    for (int32_t i = 0; i < Emoticon::kSigns; ++i) {
        name[3] = char('0' + i / 10);
        name[4] = char('0' + i % 10);
        if (!load(name, signs().feelings[i])) continue;
        auto* const f = guest::ptr<Frame>(allocate(sizeof(Frame)));
        signs().feelings[i]->append(f ? frame::construct(f) : nullptr); // nothing at the end
    }
    const auto load_endless = [&](addr text, Ptr<Sequence>& to) { if (load(program_text(text), to)) call(to.get(), Sequence::kSetRepeats, -1); };
    load_endless(0x532b94, signs().arrested);
    load_endless(0x532b80, signs().arrested_policeman);
    load_endless(0x532b74, signs().cup);
    load_endless(0x532b68, signs().love);
    load_endless(0x532b58, signs().money);
    destroy_object(stream);
    auto* const none = guest::ptr<Sequence>(allocate(sizeof(Sequence)));
    signs().none.value = guest::to_guest(none ? sequence::construct(none) : nullptr);
    call(signs().none.get(), Sequence::kSetFramesPerPulse, 24);
    call(signs().none.get(), Sequence::kSetRepeats, -1);
    call(signs().none.get(), Sequence::kSetFramesPerPulse, 24);
}
void destroy_pictures() {
    for (auto& s : signs().feelings) destroy_object(s.get());
    destroy_object(signs().arrested.get());
    destroy_object(signs().arrested_policeman.get());
    destroy_object(signs().cup.get());
}
void on_populate(Emoticon* e) { e->select_sequence(signs().none.get()); }
namespace {
Sequence* special_sign(const Thing* t) {
    if (!t->is_unit()) return nullptr;
    const uint32_t status = t->info->status;
    constexpr uint32_t kGetsMoney = 1 << 8, kInLove = 1 << 20;
    if (status & logic::status::kHasCup) return signs().cup.get();
    if (status & kGetsMoney) return signs().money.get();
    if (status & logic::status::kArrested) return t->info->picture == 5 || t->info->picture == 6 ? signs().arrested_policeman.get() : signs().arrested.get();
    return status & kInLove ? signs().love.get() : nullptr;
}
double strength(const Thing* t, int32_t sign) {
    const auto value = [t](float logic::UnitInfo::* member) { return t->is_unit() ? double(t->unit().*member) : 0.0; };
    constexpr int32_t kFainted = 18;
    const auto from = [](double v, double least) { return v >= least ? v : 0.0; }; // also 0 when it is not a number
    switch (sign) {
    case 0: return from(1.0 - t->info->health, 0.5);
    case 1: return t->action == kFainted ? 1.25 - value(&logic::UnitInfo::consciousness) : 0;
    case 2: return value(&logic::UnitInfo::fear) - 0.5;
    case 3: return value(&logic::UnitInfo::anger) - 0.5;
    case 4: return value(&logic::UnitInfo::dope);
    case 5: return value(&logic::UnitInfo::beer);
    case 7: return from(1.0 - value(&logic::UnitInfo::stamina), 0.75) * 0.5;
    default: return 0;
    }
}
} // namespace
void do_select_frame(Emoticon* e) {
    const Thing* const t = e->thing.get();
    if (t->is_out_of_play()) return e->prevent_animation();
    const auto show = [e](Sequence* s) { if (e->sequence.get() != s) e->select_sequence(s); };
    Sequence* const none = signs().none.get();
    if (Sequence* const sign = special_sign(t)) {
        show(sign);
        e->special = true;
        return;
    }
    if (e->sequence.get() != none && !e->special) { // a feeling is shown to its end
        if (e->frame.value == e->sequence->last.value) e->select_sequence(none);
        return;
    }
    if (e->special) {
        e->select_sequence(none);
        e->special = false;
    }
    for (int32_t i = 0; i < Emoticon::kSigns; ++i) {
        Sequence* const sign = signs().feelings[i].get();
        if (!sign) continue;
        const double s = strength(t, i), feeling = s >= 0 ? s : 0;
        const double left = e->shown[i] - feeling * feeling;
        e->shown[i] = float(left);
        if (left >= 0) continue;
        show(sign);
        e->shown[i] = 15;
    }
}
} // namespace emoticon
} // namespace hgn::play
