#pragma once
// What units want to do. Each unit has a tree of plans; a sub-plan is finished before the plan that needs it goes on.
#include "logic/classes.h"
#include "logic/parts.h"

namespace hgn::logic {
enum class Action : int32_t {
    None = 0, Cancel = 1, Hold = 2, FuckOff = 6, Goto = 5, GotoThing = 7, Attack = 8, AttackShoot = 9, ThrowBrick = 10, ThrowMolotov = 11, Shop = 12, PickUpBrick = 12, ThrowInside = 13,
    Enter = 14, Loot = 15, LootInside = 16, Leave = 17, Chant = 18, Baricade = 19, GetDope = 20, Burgle = 21, Bomb = 22, Berserk = 23, Flirt = 24, Hijack = 25, Rave = 26, Patrol = 27,
    Spawn = 29, Group = 30, Flee = 31, Panic = 32, Bored = 33, Arrested = 34, Jailed = 35, Ambient = 47, InvestigateAlarm = 48, InvestigateUnit = 49, Cordon = 50, StandBy = 51, Charge = 52,
    Assistance = 53, TearGas = 54, Arrest = 55, JoinRave = 56, RunAway = 57, Out = 58, ThrowMolotovPlace = 59, ThrowTurret = 60, BringIn = 61
};
struct PlanKind {
    Table table;
    Action action;
    int32_t extra = 0;                            // CountedPlan::steps or PlanBaricade::down
    uint32_t bytes = sizeof(Plan);
};
namespace plans {
#define PLAN(name) inline constexpr PlanKind k##name{Table::Plan##name, Action::name}
#define COUNTED_PLAN(name, steps) inline constexpr PlanKind k##name{Table::Plan##name, Action::name, steps, sizeof(CountedPlan)}
inline constexpr PlanKind kNone{Table::Plan, Action::None};
inline constexpr PlanKind kArrested{Table::PlanArrest, Action::Arrested};
PLAN(Ambient); PLAN(Assistance); PLAN(Attack); PLAN(AttackShoot); PLAN(Berserk); PLAN(Bomb); PLAN(Bored); PLAN(BringIn); PLAN(Burgle); PLAN(Charge); PLAN(Cordon);
PLAN(Enter); PLAN(Flee); PLAN(Flirt); PLAN(FuckOff); PLAN(GetDope); PLAN(GotoThing); PLAN(Group); PLAN(Hijack); PLAN(Hold); PLAN(InvestigateAlarm); PLAN(InvestigateUnit); PLAN(Jailed);
PLAN(JoinRave); PLAN(Leave); PLAN(Loot); PLAN(LootInside); PLAN(Panic); PLAN(PickUpBrick); PLAN(Rave); PLAN(RunAway); PLAN(Shop); PLAN(Spawn); PLAN(StandBy); PLAN(TearGas);
PLAN(ThrowBrick); PLAN(ThrowInside); PLAN(ThrowMolotov); PLAN(ThrowMolotovPlace); PLAN(ThrowTurret);
COUNTED_PLAN(Goto, 0); COUNTED_PLAN(Patrol, 0); COUNTED_PLAN(Out, 0); COUNTED_PLAN(Chant, -1);
inline constexpr PlanKind kBaricade{Table::PlanBaricade, Action::Baricade, true, sizeof(PlanBaricade)};
#undef PLAN
#undef COUNTED_PLAN
} // namespace plans

Plan* construct(Plan*);                           // an empty plan
Plan* construct(Plan*, int32_t target, int32_t detail, float motivation, bool fast);
Plan* make_plan(const PlanKind&);
Plan* make_plan(const PlanKind&, int32_t target, int32_t detail, float motivation, bool fast);
Plan* copy_plan(const PlanKind&, const Plan*);    // without its place in the tree; the copy may have sub-plans again
void copy_task(const Plan* from, Plan* to);
bool same_task(const Plan*, const Plan*);         // action, target and detail

void set_parent(Plan* first, Plan* parent);       // of the plan and those behind it
void put_last(Plan*, Plan* added);                // behind the plan and all that follow it
void put_behind(Plan*, Plan* added);
void add_sub_plan(Plan*, Plan* added);            // as the last one
void add_first_sub_plan(Plan*, Plan* added);
void delete_parts(Plan*);                         // sub-plans and following plans
void end_sub_plan(Plan*);                         // takes it out of the tree; it is the first of its parent
void count_down(CountedPlan*);
void add_plan(Unit*, Plan*);                      // after what the unit is doing

// One step of a plan. Result: number of the move that the unit begins, or kNoMove.
inline constexpr int32_t kNoMove = 32;
using Step = int32_t(Plan*, Unit*);
Step stand, berserk, ambient, shop, fuck_off, go, patrol, run_away, loot_inside, leave, go_to_thing, jailed, attack, enter, flee, pick_up_brick, loot, throw_brick, throw_turret, get_dope,
    investigate_alarm, investigate_unit, assist, bring_in, cordon, charge, stand_by, tear_gas, arrest, spawn, attack_shoot, bomb, baricade, burgle, rave, join_rave, hijack, flirt, throw_molotov,
    throw_molotov_place, chant, walk_out;
} // namespace hgn::logic
