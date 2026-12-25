#pragma once
// What flies through the air in a mission, and the signs above people.
#include "play/world.h"

namespace hgn::play {
#pragma pack(push, 1)
struct Projectile : XIIISprite {                  // HGProjectile: a brick or bomb on its way, drawn as a parabola
    static constexpr std::string_view kType = ".?AVHGProjectile@@";
    int32_t kind;
    int32_t start_x, start_y;
    float time, step;                             // time: 0 to 1
    float distance_x, distance_y;
    Ptr<XIIISprite> shadow;                       // in the thing layer
};
static_assert(sizeof(Projectile) == 0xdc);
struct Emoticon : XIIISprite {                    // HGEmoticon
    static constexpr int32_t kSigns = 8;
    Ptr<Thing> thing;
    float shown[kSigns];                          // the stronger a sign, the faster its number goes to 0; then it is shown and begins at 15 again
    bool special;                                 // shows something that is no feeling
};
static_assert(sizeof(Emoticon) == 0xe1);
#pragma pack(pop)

namespace projectiles {
void load_pictures();
void destroy_pictures();
void on_populate(Projectile*);
void begin(Projectile*, int32_t steps, float distance_x, float distance_y); // no steps: it stays and is only seen
void on_stop_motion(Projectile*);
void on_move(Projectile*);
} // namespace projectiles

namespace emoticon {
Emoticon* construct(Emoticon*, Thing*);
void load_pictures();
void destroy_pictures();
void on_populate(Emoticon*);
void do_select_frame(Emoticon*);
} // namespace emoticon
} // namespace hgn::play
