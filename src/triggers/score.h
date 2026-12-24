#pragma once
// What the players get points for.
#include "triggers/victory.h"

namespace hgn::triggers {
#pragma pack(push, 1)
struct StrategicScore : ConditionTrigger {        // ScoreTriggerStrategic: points for money and looted buildings
    static constexpr addr kTable = 0x1008fdc4;
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
};
static_assert(sizeof(StrategicScore) == 0x14);
struct ContestScore : ConditionTrigger {          // ScoreTrigger: one value of the players is the score
    static constexpr addr kTable = 0x1008fe84;
    int32_t param;
    void construct() { construct_for(int32_t(Param::Frags)); }
    void construct_for(int32_t param);
    void execute(Logic*);
    void describe(char* text) const;
    void list_properties();
    int32_t set_property(int32_t place, const char*) { return place - 1; }
private:
    const char* name() const;
};
static_assert(sizeof(ContestScore) == 0x18);
struct TargetScore : ConditionTrigger {           // ScoreTriggerLvl4: a million for each wrecked target
    static constexpr addr kTable = 0x1008ff5c;
    Numbers targets;
    void construct();
    void on_delete();
    void execute(Logic*);
    void describe(char* text) const;
    void list_properties();
};
static_assert(sizeof(TargetScore) == 0x30);
struct StadiumScore : ConditionTrigger {          // ScoreTriggerLvl10: a point for each man in a stadium
    static constexpr addr kTable = 0x10090034;
    Numbers stadiums;
    void construct();
    void on_delete();
    void execute(Logic*);
    void describe(char* text) const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text); // of TargetScore as well
};
static_assert(sizeof(StadiumScore) == 0x30);
#pragma pack(pop)
} // namespace hgn::triggers
