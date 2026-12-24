#pragma once
// Actions of the custom triggers that change something that exists.
#include "triggers/custom_trigger.h"

namespace hgn::triggers {
#pragma pack(push, 1)
struct BotObjectiveAction : Action {              // HLTriggerActionBotObjective: a hint for the computer opponents
    static constexpr addr kTable = 0x1008db3c;
    int32_t objective, param;
    Ptr<char> value;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "bot objective"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(BotObjectiveAction) == 0x14);
struct BotTaskAction : Action {                   // HLTriggerActionBotTask
    static constexpr addr kTable = 0x1008dc14;
    int32_t player;
    Ptr<char> value;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "bot task"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(BotTaskAction) == 0x10);

struct DisableAction : Action {                   // HLTriggerActionDisable
    static constexpr addr kTable = 0x1008dcd4;
    int32_t id;                                   // custom trigger, 0 = the one that runs
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "disable"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text); // of the other actions with a single number as well
protected:
    void switch_trigger(Logic*, CustomTrigger* self, bool on) const;
};
static_assert(sizeof(DisableAction) == 0xc);
struct EnableAction : DisableAction {             // HLTriggerActionEnable
    static constexpr addr kTable = 0x1008dd7c;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "enable"); }
};
struct TriggerPropertyAction : Action {           // HLTriggerActionSetTriggerProperty: changes another custom trigger
    static constexpr addr kTable = 0x1008ebb4;
    int32_t id, place;
    Ptr<char> value;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "set trigger property"); }
    void list_properties(base::Array* names, base::Array* values) const;
};
static_assert(sizeof(TriggerPropertyAction) == 0x14);

struct OfferUnitsAction : Action {                // HLTriggerActionUnitsAvail: men who can be hired in a pub
    static constexpr addr kTable = 0x1008e244;
    int32_t pub;
    Numbers units;
    void construct();
    void on_delete();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "unit avail"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text); // of the conditions "in building" and "in sector" as well
    bool read_units(Stream* s) { return read(s, units); }
    bool write_units(Stream* s) const { return write(s, units); }
};
static_assert(sizeof(OfferUnitsAction) == 0x28);

struct InsertEventAction : Action {               // HLTriggerActionInsertPlan
    static constexpr addr kTable = 0x1008e304;
    int32_t delay;
    Ptr<Event> event;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "insert plan"); }
    void list_properties(base::Array* names, base::Array* values);
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(InsertEventAction) == 0x10);

struct MakeThingAction : Action {                 // HLTriggerActionMakeObj
    static constexpr addr kTable = 0x1008e4fc;
    Ptr<char> name;
    int32_t x, y, direction, owner;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const;
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(MakeThingAction) == 0x1c);

struct VictoryAction : Action {                   // HLTriggerActionVictory
    static constexpr addr kTable = 0x1008e604;
    int32_t player;
    bool won;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const;
    void list_properties(base::Array* names, base::Array* values) const;
};
static_assert(sizeof(VictoryAction) == 0xd);
struct BorderAction : Action {                    // HLTriggerActionBorderPassable
    static constexpr addr kTable = 0x1008e6c4;
    int32_t border;
    bool passable;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "passable border"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text); // of VictoryAction and GoalAction as well
};
static_assert(sizeof(BorderAction) == 0xd);
struct GoalAction : Action {                      // HLTriggerActionObjectiveVinkje
    static constexpr addr kTable = 0x1008ee0c;
    int32_t goal;
    bool reached;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "objective vinkje"); }
    void list_properties(base::Array* names, base::Array* values) const;
};
static_assert(sizeof(GoalAction) == 0xd);

struct StopTrafficAction : Action {               // HLTriggerActionStopTraffic
    static constexpr addr kTable = 0x1008ea1c;
    int32_t direction;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "stop traffic"); }
    void list_properties(base::Array* names, base::Array* values) const;
};
static_assert(sizeof(StopTrafficAction) == 0xc);
struct PlayerParamAction : Action {               // HLTriggerActionSetPlayerParam
    static constexpr addr kTable = 0x1008eac4;
    int32_t player, param, value;
    bool replace;                                 // else: value is added
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "set player param"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(PlayerParamAction) == 0x15);
struct GiveLootAction : Action {                  // HLTriggerActionSetBankLoot: one unit carries it, nobody else
    static constexpr addr kTable = 0x1008ed64;
    int32_t unit;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "setbankloot"); }
    void list_properties(base::Array* names, base::Array* values) const;
};
static_assert(sizeof(GiveLootAction) == 0xc);
#pragma pack(pop)

void take_loot_from_all(Logic*);
Event* event_from_text(const char* text);          // by the first letter: b, c; none for all others
} // namespace hgn::triggers
