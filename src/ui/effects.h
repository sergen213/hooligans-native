#pragma once
// HGEffect and HGEffectManager: explosions, fire and gas. An effect throws particles, which are sprites with an animation, and moves
// them with simple mechanics; the simulation does not know about them.
#include "base/list.h"
#include "ui/calls.h"

namespace hgn::ui {
#pragma pack(push, 1)
struct HGEffectParticle : XIIISprite {
    static constexpr std::string_view kType = ".?AVHGEffectParticle@@";
    int32_t step;
    bool visible, alive;
    int32_t picture;                              // index of a sequence of the manager
    int32_t first_step, last_step;                // -1: until the animation has ended
    uint8_t unknown_ce, unknown_cf;               // 12 and 255, nothing here reads them
    double x, y, z;                               // from the place of the effect; z is the height
    double speed_x, speed_y, speed_z;
    double acceleration_x, acceleration_y, acceleration_z;
    uint8_t unused[8];
    int32_t ground_x, ground_y;                   // place of the shadow on the screen
    uint32_t of_safe;                             // 1 for the effects of a safe; nothing here reads it
};
static_assert(sizeof(HGEffectParticle) == 300 && offsetof(HGEffectParticle, x) == 0xd0 && offsetof(HGEffectParticle, ground_x) == 0x120);

struct HGEffect : List {                          // the data of the nodes are the particles
    static constexpr std::string_view kType = ".?AVHGEffect@@";
    enum Slot : uint32_t { kStart = kListSlots, kAdvance, kFinish };
    int32_t x, y;                                 // on the map
};
static_assert(sizeof(HGEffect) == 0x24);

struct HGEffectManager : List {                   // the data of the nodes are the effects
    static constexpr std::string_view kType = ".?AVHGEffectManager@@";
    enum Slot : uint32_t { kOnFinished = kListSlots };
    enum Picture : int32_t { kExplosion = 0, kTearGas = 3, kDebris = 7, kPictures };
    Ptr<XIIICell> cell;                           // where the particles go
    Ptr<Ptr<Sequence>> pictures;
    uint32_t unknown;
};
static_assert(sizeof(HGEffectManager) == 0x28);
#pragma pack(pop)

namespace effect {
enum Kind : int32_t { kTearGas = 1, kFirework = 3, kMolotov, kGrenade, kBigBomb, kCrackSafe = 8, kGasExplosion };

HGEffect* construct(HGEffect*);
void start_tear_gas(HGEffect*, XIIICell*);        // these make the particles
void start_firework(HGEffect*, XIIICell*);
void start_molotov(HGEffect*, XIIICell*);
void start_grenade(HGEffect*, XIIICell*);
void start_big_bomb(HGEffect*, XIIICell*);
void start_crack_safe(HGEffect*, XIIICell*);
void start_gas_explosion(HGEffect*, XIIICell*);
void burst(HGEffect*, XIIICell*, int32_t x, int32_t z, float speed_x); // one corner of a safe
bool advance(HGEffect*);                          // false when all particles have ended
void finish(HGEffect*);
} // namespace effect

namespace particle {
// Thrown as doubles; the original passes them one after the other.
HGEffectParticle* construct(HGEffectParticle*, int32_t picture, int32_t first_step, int32_t last_step, uint32_t unknown, double x, double y, double z, double speed_x, double speed_y, double speed_z,
    double acceleration_x, double acceleration_y, double acceleration_z, uint32_t of_safe);
bool advance(HGEffectParticle*, int32_t x, int32_t y);
void on_select_frame(HGEffectParticle*);
} // namespace particle

namespace effect_manager {
HGEffectManager* construct(HGEffectManager*, XIIICell*, uint32_t steps_per_second);
void destroy(HGEffectManager*);
void load_pictures(HGEffectManager*);
HGEffect* add(HGEffectManager*, int32_t kind, int32_t x, int32_t y); // null for an unknown kind
bool advance(HGEffectManager*);
} // namespace effect_manager
} // namespace hgn::ui
