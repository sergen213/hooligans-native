#pragma once
// HGEventListener. The simulation calls it through its virtual table (HLEventListener), from slot 56 on.
#include "logic/units.h"
#include "play/world.h"

namespace hgn::play::listener {
#pragma pack(push, 1)
struct RunningMission : MissionLevel {            // HGGameLevel; the rest of it is not rewritten yet
    uint8_t unknown[0x1c0];
    int32_t has_ended;                            // a network match goes on for the others
    bool won;
    uint8_t last;
};
static_assert(offsetof(RunningMission, has_ended) == 0x27d && offsetof(RunningMission, won) == 0x281 && sizeof(RunningMission) == 0x283);
#pragma pack(pop)
XIIINode* construct(XIIINode*);
void on_map(XIIINode*, logic::KnowledgeMap*);
void on_thing(XIIINode*, ThingInfo*, const char* resource); // a new one
void on_action(XIIINode*, int32_t thing, const logic::MoveStep*);
void on_enter(XIIINode*, int32_t thing, int32_t container);
void on_exit(XIIINode*, int32_t thing, int32_t container);
void on_speech(XIIINode*, int32_t player, int32_t thing, int32_t what, int32_t value);
void on_selection(XIIINode*, int32_t player, int32_t thing, bool on);
void on_blood(XIIINode*, int32_t x, int32_t y, float part, int16_t sort);
void on_effect(XIIINode*, int32_t x, int32_t y, uint32_t strength, int32_t kind);
void on_value(XIIINode*, int32_t player, int32_t which, int32_t value);
void on_throw(XIIINode*, int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, int32_t kind);
void on_end(XIIINode*, int32_t player, bool won, int32_t);
void on_goals(XIIINode*, int32_t player, int32_t goals, int32_t);
void on_script(XIIINode*, int32_t, const char* text);
} // namespace hgn::play::listener
