#pragma once
// Words that the player types while Shift is held, each with an effect.
#include "play/world.h"

namespace hgn::play {
#pragma pack(push, 1)
struct Cheats : XIIIPage {                        // HGCheat: also shows the word
    char typed[260];
    bool allowed;
    int32_t speech;                               // the last one that was asked for
};
#pragma pack(pop)
static_assert(sizeof(Cheats) == 0x25f);

namespace cheats {
inline Cheats* page() { return variable<Cheats>(0x5451f8).get(); }
void on_populate(Cheats*);
void type(Cheats*, int32_t letter);               // only capital ones count; the words are found without regard to that
void use(Cheats*, int32_t word);
} // namespace cheats
} // namespace hgn::play
