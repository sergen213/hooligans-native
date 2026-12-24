#pragma once
// The kinds of movement (MoveInfo). There is one object for each, all things share them.
#include "logic/units.h"

namespace hgn::logic {
#pragma pack(push, 1)
struct DiagonalMove : Move { uint8_t diagonal[kUnitKinds]; }; // other durations for the directions between two axes
struct Push : Move { uint8_t direction, reserved_2c[3]; };
#pragma pack(pop)
static_assert(offsetof(Move, durations) == 0x1a && offsetof(DiagonalMove, diagonal) == 0x2b && sizeof(DiagonalMove) == 0x38 && sizeof(Push) == 0x2f);

struct MoveKind;                                  // the values of a kind, see moves.cpp
namespace moves {
extern const MoveKind kRest, kDiagonal, kWalk, kRun, kTurnRight, kTurnLeft, kEnter, kBurgle, kLeave, kWeapon, kKick, kFist, kPickUp, kDrawGun, kThrow, kMolotov, kChant, kFlirt, kRave, kBaricade,
    kBomb, kAmbient, kArrest, kCarTurnRight, kCarTurnLeft, kCarReverseRight, kCarReverseLeft;
}
Move* construct(Move*, const MoveKind&);
Push* construct_push(Push*, int32_t direction);
void make_thing_moves();                          // the tables of all things of a kind
void make_building_moves();
void make_car_moves();
void make_unit_moves();

uint8_t duration(const Move*, int32_t picture, uint8_t direction);
uint8_t diagonal_duration(const DiagonalMove*, int32_t picture, uint8_t direction);
uint8_t baricade_duration(const DiagonalMove*, int32_t picture, uint8_t direction);

// What happens when a thing begins the move; false: it cannot.
namespace moves {
bool go(Move*, Thing*, Logic*);                   // walk or turn
bool enter(Move*, Thing*, Logic*);
bool leave(Move*, Thing*, Logic*);
bool burgle(Move*, Thing*, Logic*);
bool attack_with_weapon(Move*, Thing*, Logic*);
bool kick(Move*, Thing*, Logic*);
bool hit_with_fist(Move*, Thing*, Logic*);
bool pick_up_brick(Move*, Thing*, Logic*);
bool draw_gun(Move*, Thing*, Logic*);
bool throw_brick(Move*, Thing*, Logic*);
bool throw_molotov(Move*, Thing*, Logic*);
bool chant(Move*, Thing*, Logic*);
bool flirt(Move*, Thing*, Logic*);
bool rave(Move*, Thing*, Logic*);
bool push_object(DiagonalMove*, Thing*, Logic*);  // or opens and closes a baricade
bool lay_bomb(Move*, Thing*, Logic*);
bool be_ambient(Move*, Thing*, Logic*);
bool arrest(Move*, Thing*, Logic*);
} // namespace moves
} // namespace hgn::logic
