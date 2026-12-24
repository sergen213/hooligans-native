#pragma once
// Players: money and statistics, leaders, selected units.
#include "logic/model.h"

namespace hgn::logic {
struct Order;
struct PolicePlayer : Player {                    // HLPlayerPolice, player 3 in all missions
    Ptr<Numbers> officers;                        // units that can be selected as "groups"
};
static_assert(sizeof(PolicePlayer) == 0x6c);
inline constexpr int32_t kWholeTeam = 0xff;       // instead of the place of a leader

Player* construct(Player*);
PolicePlayer* construct(PolicePlayer*);
Player* make_player();
PolicePlayer* make_police_player();

// Functions of the virtual table.
bool start(Player*, int32_t number);              // of a new player
bool start_police(PolicePlayer*, int32_t number);
void end(Player*);
bool after_loading(Player*, void* stream);
bool after_loading_police(PolicePlayer*, void* stream);
void count_unit(Player*, bool joins, Unit*);      // a unit joins or leaves the player
void count_officer(PolicePlayer*, bool joins, Unit*);
void select_group(Player*, int32_t leader);       // adds the leader and his men
void select_only_group(Player*, int32_t leader);
void deselect_group(Player*, int32_t leader);
void select_officer(PolicePlayer*, int32_t place);
void select_only_officer(PolicePlayer*, int32_t place);
void deselect_officer(PolicePlayer*, int32_t place);

int32_t money(const Player*);
void follow(Player*, Unit*, int32_t leader);      // the unit becomes one of the leader's men
void command(Player*, Order*);                    // all selected units forget their plans and carry out the order
void command_later(Player*, Order*);              // after what they are doing
void give_up(Player*);
void announce(Player*);                           // tells the listeners everything, after loading
void copy(Player* to, const Player* from);
} // namespace hgn::logic
