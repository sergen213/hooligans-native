#include "ui/effects.h"
#include "base/cell.h"
#include "base/random.h"
#include "ui/sequence.h"
#include "ui/sprite.h"
#include "ui/tables.h"
#include <array>
#include <cstdio>
#include <numbers>

namespace hgn::ui {
namespace {
constexpr addr kTheManager = 0x547898, kStepsPerSecond = 0x53d490;
constexpr uint32_t kSetNodeData = List::kObjectSlots; // of a DataNode
constexpr double kTurn = 2 * std::numbers::pi;

Ptr<HGEffectManager>& the_manager() { return guest::ref<Ptr<HGEffectManager>>(kProgram.at(kTheManager)); }
DataNode* construct_effect_node(DataNode* n) { return construct_data_node(kProgram, n); }
double fraction() { return Random(kProgram).fraction(); }

struct Motion { float x = 0, y = 0, z = 0, speed_x = 0, speed_y = 0, speed_z = 0, acceleration_x = 0, acceleration_y = 0, acceleration_z = 0; };
struct Pictures { int32_t first, others = 0; };   // one of them is chosen

void add_particle(HGEffect* e, XIIICell* cell, Pictures pictures, int32_t first_step, const Motion& m, bool of_safe = false) {
    auto* const node = create<DataNode, construct_effect_node>();
    e->append(node);
    auto* const p = guest::ptr<HGEffectParticle>(allocate(sizeof(HGEffectParticle)));
    if (p) {
        const int32_t picture = pictures.first + (pictures.others ? Random(kProgram).up_to(pictures.others) : 0);
        particle::construct(p, picture, first_step, -1, 12, m.x, m.y, m.z, m.speed_x, m.speed_y, m.speed_z, m.acceleration_x, m.acceleration_y, m.acceleration_z, of_safe);
    }
    if (!node) return;
    call(node, kSetNodeData, guest::to_guest(p));
    cell->append(guest::ptr<XIIISprite>(node->data));
}
constexpr Pictures kOneExplosion{HGEffectManager::kExplosion, 2}, kDebris{HGEffectManager::kDebris};

// From the middle in all directions; `strength` grows with the step and falls with what is left.
Motion throw_out(int32_t step, int32_t left, float strength) {
    Motion m;
    const float angle = float(kTurn * fraction());
    const double x = fraction();
    m.x = float(times(sine(angle), x * float(step) * float(left) * strength));
    const double y = fraction();
    m.y = float(times(cosine(angle), y * float(step) * float(left) * strength));
    m.z = float(fraction() * float(step));
    return m;
}
Motion throw_debris() {
    Motion m;
    const float angle = float(kTurn * fraction());
    const double x = fraction();
    m.x = float(times(sine(angle), x) * 7.f);
    const double y = fraction();
    m.y = float(times(cosine(angle), y) * 7.f);
    m.z = float(fraction() * 5.f);
    return m;
}
void slow_down(Motion& m, float part) {
    m.acceleration_x = float(-(double(m.speed_x) * part));
    m.acceleration_y = float(-(double(m.speed_y) * part));
}
Motion drifting_cloud(float rising) {
    Motion m;
    const double turned = kTurn * fraction();
    const float angle = float(turned), s = float(sine(turned));
    const double x = fraction();
    const float c = float(cosine(angle));
    m.x = float(x * s * 10.f);
    m.y = float(fraction() * c * 10.f);
    m.speed_x = float(double(-0.1f) - fraction() * s * -0.6f);
    m.speed_y = float(fraction() * c * 0.6f);
    m.speed_z = float(fraction() * rising);
    m.acceleration_x = float(double(m.speed_x) * -0.1f);
    m.acceleration_y = float(double(m.speed_y) * -0.1f);
    return m;
}
} // namespace

namespace effect {
HGEffect* construct(HGEffect* e) {
    construct_list(kProgram, e);
    use_table(e, tables::kEffect);
    return e;
}
void start_tear_gas(HGEffect* e, XIIICell* cell) {
    for (int32_t step = 0; step < 24; ++step)
        for (int32_t i = 0; i < 12; ++i) add_particle(e, cell, {HGEffectManager::kTearGas, step > 12 ? 3 : 2}, step, drifting_cloud(0.2f));
}
void start_firework(HGEffect* e, XIIICell* cell) {
    for (int32_t i = 0; i < 12; ++i) add_particle(e, cell, kOneExplosion, 0, drifting_cloud(0.5f));
}
void start_gas_explosion(HGEffect* e, XIIICell* cell) {
    for (float ring = 0; ring < 24; ring += 1)
        for (int32_t i = 0; i < 15; ++i) {
            Motion m;
            const double turned = kTurn * fraction();
            const float angle = float(turned), s = float(sine(turned));
            const double x = fraction();
            const float c = float(cosine(angle));
            m.x = float((x + 1) * ring * s);
            m.y = float((fraction() + 1) * ring * c);
            fraction();                           // not used
            m.speed_x = float(double(s) * 3);
            m.speed_y = float(double(c) * 3);
            m.speed_z = float(2 * fraction());
            add_particle(e, cell, kOneExplosion, 2 * int32_t(ring), m);
        }
    for (int32_t step = 0, left = 4; left > 1; ++step, --left)
        for (int32_t i = 0; i < 10; ++i) {
            Motion m = throw_out(step, left, 1.4f);
            m.speed_x = float(double(m.x) * 0.1f);
            m.speed_y = float(double(m.y) * 0.1f);
            m.speed_z = float(fraction() + 2);
            slow_down(m, 0.1f);
            add_particle(e, cell, kOneExplosion, step, m);
        }
}
void burst(HGEffect* e, XIIICell* cell, int32_t x, int32_t z, float speed_x) {
    for (int32_t step = 0, left = 4; left > 2; ++step, --left)
        for (int32_t i = 0; i < 30; ++i) {
            Motion m = throw_out(step, left, 4.5f);
            m.speed_x = float(speed_x - double(m.x) * (-1 / 13.f));
            m.speed_y = float(double(m.y) * (1 / 13.f));
            m.speed_z = float(fraction() + 2);
            slow_down(m, 0.1f);
            m.x = float(double(m.x) + float(x));
            m.z = float(double(m.z) + float(z));
            add_particle(e, cell, kOneExplosion, step, m, true);
        }
    for (int32_t i = 0; i < 15; ++i) {
        Motion m = throw_debris();
        m.speed_x = float(double(m.x) * 1.2f);
        m.speed_y = float(std::abs(double(m.y) * 1.2f)); // to the front
        const double up = fraction() * 10 - 5;
        m.speed_z = float(up);
        slow_down(m, 1 / 3.f);
        m.acceleration_z = float(-std::abs(up * 3));
        m.x = float(double(m.x) + float(x));
        m.z = float(double(m.z) + float(z));
        add_particle(e, cell, kDebris, 0, m, true);
    }
}
void start_crack_safe(HGEffect* e, XIIICell* cell) {
    burst(e, cell, -30, 95, 0);
    burst(e, cell, 15, 95, 0);
    burst(e, cell, -113, 80, -2);
    burst(e, cell, 100, 80, 2);
    for (int32_t step = 0; step < 4; ++step)
        for (int32_t i = 0; i < 60; ++i) {
            Motion m;
            const float angle = float(kTurn * fraction());
            const double x = fraction() * 11.2f;
            m.x = float(times(sine(angle), x));
            const double y = fraction() * 6.f;
            m.y = float(times(cosine(angle), y));
            m.z = float(fraction() * 30);
            m.speed_x = float(double(m.x) * 0.2f);
            m.speed_y = float(std::abs(double(m.y) * 0.2f));
            m.speed_z = float(1 - fraction() * -3);
            slow_down(m, 0.1f);
            m.y = float(double(m.y) + 20);
            m.speed_y = float(double(m.speed_y) - 2);
            add_particle(e, cell, kOneExplosion, step, m, true);
        }
    for (int32_t i = 0; i < 15; ++i) {
        Motion m = throw_debris();
        m.speed_x = float(double(m.x) * 1.2f);
        m.speed_y = float(double(m.y) * 1.2f);
        const double up = fraction() * 10;
        m.speed_z = float(up);
        slow_down(m, 1 / 3.f);
        m.acceleration_z = float(-(up * 3));
        m.y = float(double(m.y) + 20);
        add_particle(e, cell, kDebris, 0, m, true);
    }
}
void start_big_bomb(HGEffect* e, XIIICell* cell) {
    for (float ring = 0; ring < 24; ring += 0.5f)
        for (int32_t i = 0; i < 80; ++i) {
            Motion m;
            const double turned = kTurn * fraction();
            const float angle = float(turned), s = float(sine(turned)), c = float(cosine(angle));
            m.x = float(double(ring) * s * 10);
            m.y = float(double(ring) * c * 10);
            fraction();                           // not used
            m.speed_x = s + s;
            m.speed_y = c + c;
            m.speed_z = float(2 * fraction());
            add_particle(e, cell, kOneExplosion, int32_t(ring), m);
        }
    for (int32_t step = 0, left = 4; left > -6; ++step, --left)
        for (int32_t i = 0; i < 50; ++i) {
            Motion m = throw_out(step, left, 1.4f);
            m.speed_x = float(double(m.x) * (1 / 13.f));
            m.speed_y = float(double(m.y) * (1 / 13.f));
            m.speed_z = float(2 - fraction() * -3);
            slow_down(m, 0.1f);
            add_particle(e, cell, kOneExplosion, step, m);
        }
}
void start_grenade(HGEffect* e, XIIICell* cell) {
    for (int32_t step = 0, left = 4; left > 2; ++step, --left)
        for (int32_t i = 0; i < 30; ++i) {
            Motion m = throw_out(step, left, 4.5f);
            m.speed_x = float(double(m.x) * (1 / 13.f));
            m.speed_y = float(double(m.y) * (1 / 13.f));
            m.speed_z = float(fraction() + 2);
            slow_down(m, 0.1f);
            add_particle(e, cell, kOneExplosion, step, m);
        }
    for (int32_t i = 0; i < 15; ++i) {
        Motion m = throw_debris();
        m.speed_x = float(double(m.x) * 1.2f);
        m.speed_y = float(double(m.y) * 1.2f);
        const double up = fraction() * 10;
        m.speed_z = float(up);
        slow_down(m, 1 / 3.f);
        m.acceleration_z = float(-(up * 3));
        add_particle(e, cell, kDebris, 0, m);
    }
}
void start_molotov(HGEffect* e, XIIICell* cell) {
    Random random(kProgram);
    for (int32_t step = 0; step < 24; ++step)
        for (int32_t i = 0; i < 15; ++i) {
            Motion m;
            const float angle = float(kTurn * fraction());
            m.x = float(times(sine(angle), random.up_to(20)));
            m.y = float(times(cosine(angle), random.up_to(20)));
            const float speed = float(fraction());
            m.speed_z = float(double(random.between(1, 3)) * speed);
            add_particle(e, cell, kOneExplosion, step, m);
        }
}
bool advance(HGEffect* e) {
    bool alive = false;
    for (Node* n = e->first.get(); n; n = n->next.get()) alive |= particle::advance(guest::ptr<HGEffectParticle>(static_cast<DataNode*>(n)->data), e->x, e->y);
    return alive;
}
void finish(HGEffect* e) {
    for (Node *n = e->first.get(), *next; n; n = next) {
        next = n->next.get();
        e->remove(n);
        the_engine()->retire(guest::ptr<XIIISprite>(static_cast<DataNode*>(n)->data));
        destroy_object(n);
    }
}
} // namespace effect

namespace particle {
HGEffectParticle* construct(HGEffectParticle* p, int32_t picture, int32_t first_step, int32_t last_step, uint32_t unknown, double x, double y, double z, double speed_x, double speed_y, double speed_z,
    double acceleration_x, double acceleration_y, double acceleration_z, uint32_t of_safe) {
    sprite::construct(p);
    p->picture = picture;
    p->first_step = first_step;
    p->last_step = last_step;
    p->unknown_ce = uint8_t(unknown);
    p->x = x;
    p->y = y;
    p->z = z;
    p->speed_x = speed_x;
    p->speed_y = speed_y;
    p->speed_z = speed_z;
    p->acceleration_x = acceleration_x;
    p->acceleration_y = acceleration_y;
    p->acceleration_z = acceleration_z;
    p->ground_x = int32_t(x);
    p->ground_y = int32_t(y);
    use_table(p, tables::kEffectParticle);
    p->step = 0;
    p->visible = false;
    p->alive = true;
    p->unknown_cf = 255;
    p->flags |= 0x80000000;
    p->of_safe = of_safe;
    return p;
}
void fly(HGEffectParticle* p) {
    const double steps = guest::ref<int32_t>(kProgram.at(kStepsPerSecond));
    p->speed_x += p->acceleration_x / steps;
    p->speed_y += p->acceleration_y / steps;
    p->speed_z += p->acceleration_z / steps;
    p->x += p->speed_x;
    p->y += p->speed_y;
    p->z += p->speed_z;
    if (!(p->z >= 0)) {                           // jumps up from the ground
        p->z = -p->z;
        p->speed_z *= -0.5;
    }
}
bool advance(HGEffectParticle* p, int32_t x, int32_t y) {
    if (p->visible) fly(p);
    if (p->first_step >= 0 && p->step == p->first_step) {
        p->visible = true;
        p->select_sequence(the_manager()->pictures.get()[p->picture].get());
        p->start_animation();
    } else if (p->last_step > 0 && p->step == p->last_step) {
        p->stop_animation();
        p->visible = p->alive = false;
    }
    if (p->visible) {
        p->ground_x = int32_t(p->x) + x;
        p->ground_y = y - int32_t(p->y * 0.5);    // the map is seen from the side
        p->set_location(p->ground_x, p->ground_y - int32_t(p->z));
    }
    ++p->step;
    return p->alive;
}
void on_select_frame(HGEffectParticle* p) {
    if (!p->alive) p->stop_animation();
    if (p->last_step < 0 && p->frame && p->sequence && p->sequence->last && p->frame.get() == p->sequence->last.get()) p->visible = p->alive = false;
}
} // namespace particle

namespace effect_manager {
HGEffectManager* construct(HGEffectManager* m, XIIICell* cell, uint32_t steps_per_second) {
    construct_list(kProgram, m);
    use_table(m, tables::kEffectManager);
    if (the_manager()) {                          // there can be only one; the caller gets an object that is gone, as in the original
        call(m, List::kDelete, 1);
        return m;
    }
    m->cell.value = guest::to_guest(cell);
    guest::ref<uint32_t>(kProgram.at(kStepsPerSecond)) = steps_per_second;
    the_manager().value = guest::to_guest(m);
    m->pictures.value = 0;
    m->unknown = 0;
    load_pictures(m);
    return m;
}
void destroy(HGEffectManager* manager) {
    use_table(manager, tables::kEffectManager);
    // The base is destroyed on unwind too; the global is cleared only after all callbacks return.
    struct FinishBase {
        HGEffectManager* manager;
        ~FinishBase() { destruct_object(kProgram, manager); }
    } base{manager};
    for (Node *node = manager->first.get(), *next; node; node = next) {
        next = node->next.get(); // A leaving callback can change the links.
        manager->remove(node);   // The effects stay in memory.
    }
    the_manager().value = 0;
}
void load_pictures(HGEffectManager* m) {
    XIIIGraphicList* const graphics = the_engine()->level->graphics.get();
    constexpr uint32_t kSetFromFiles = 75;
    call(graphics, kSetFromFiles, true);
    m->pictures.value = allocate(HGEffectManager::kPictures * sizeof(Ptr<Sequence>));
    Ptr<Sequence>* const sequences = m->pictures.get();
    for (int32_t i = 0; i < HGEffectManager::kPictures; ++i) sequences[i].value = guest::to_guest(create<Sequence, sequence::construct>());
    call(graphics, kSetFromFiles, false);

    const auto add = [&](int32_t sequence, const char* format, uint32_t duration, auto... numbers) {
        port::Temporary<std::array<char, 256>> name;
        std::snprintf(name->data(), name->size(), format, numbers...);
        Frame* const frame = sequence::add_graphic(sequences[sequence].get(), graphics->add_file(name->data()), 0, 0, 1);
        if (!frame) return;                       // the original needs all files
        call(frame->graphic(), XIIIGraphicNode::kSetDefaultSourceKey);
        call(frame, Frame::kSetDuration, duration);
    };
    for (int32_t size = 1; size <= 3; ++size)
        for (int32_t i = 0; i < 10; ++i) add(HGEffectManager::kExplosion + size - 1, "explo%d00%02d", i < 4 ? 3 : 1, size, i);
    for (int32_t i = 0; i < 7; ++i) add(HGEffectManager::kDebris, "explo400%02d", i < 4 ? 1 : 10, i);
    for (int32_t cloud = 1; cloud <= 4; ++cloud)
        for (int32_t i = 0; i < 7; ++i)
            for (int32_t times = i >= 2 && i <= 4 ? 3 : 1; times; --times) add(HGEffectManager::kTearGas + cloud - 1, "teargas%d00%02d", 10, cloud, i); // the thick ones for longer
}
HGEffect* add(HGEffectManager* m, int32_t kind, int32_t x, int32_t y) {
    addr table;
    switch (kind) {
    case effect::kTearGas: table = tables::kEffectTearGas; break;
    case effect::kFirework: table = tables::kEffectFirework; break;
    case effect::kMolotov: table = tables::kEffectMolotov; break;
    case effect::kGrenade: table = tables::kEffectGrenade; break;
    case effect::kBigBomb: table = tables::kEffectBigBomb; break;
    case effect::kCrackSafe: table = tables::kEffectCrackSafe; break;
    case effect::kGasExplosion: table = tables::kEffectGasExplosion; break;
    default: return nullptr;
    }
    HGEffect* const e = create<HGEffect, effect::construct>();
    if (!e) return nullptr;
    use_table(e, table);
    call(e, HGEffect::kStart, m->cell.get());
    e->x = x;
    e->y = y;
    if (auto* const node = create<DataNode, construct_effect_node>()) {
        call(node, kSetNodeData, e);
        m->append(node);
    }
    return e;
}
bool advance(HGEffectManager* m) {
    for (Node *n = m->first.get(), *next; n; n = next) {
        next = n->next.get();
        const auto e = [n] { return guest::ptr<HGEffect>(static_cast<DataNode*>(n)->data); };
        if (call<bool>(e(), HGEffect::kAdvance)) continue;
        call(m, HGEffectManager::kOnFinished, e());
        call(e(), HGEffect::kFinish);
        destroy_object(e());
        m->remove(n);
        destroy_object(n);
    }
    return true;
}
} // namespace effect_manager
} // namespace hgn::ui
