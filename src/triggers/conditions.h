#pragma once
// Conditions of the custom triggers.
#include "triggers/custom_trigger.h"

namespace hgn::triggers {
#pragma pack(push, 1)
struct ConditionWithNumbers : Condition {         // not a class of the original: conditions about several things or sectors
    Numbers numbers;
    void construct_numbers(addr table);
    void on_delete();
    bool read_numbers(Stream* s) { return read(s, numbers); }
    bool write_numbers(Stream* s) const { return write(s, numbers); }
    bool read_sectors(Stream* s);                 // one number without a name in early levels
    bool write_sectors(Stream* s) const;
};
static_assert(sizeof(ConditionWithNumbers) == 0x24);

struct InBuildingCondition : Condition {          // HLTriggerConditionInBuilding: all these units are inside
    static constexpr addr kTable = 0x1008ef64;
    int32_t building;
    Numbers units;
    void construct();
    void on_delete();
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "in building"); }
    void list_properties(base::Array* names, base::Array* values) const;
};
static_assert(sizeof(InBuildingCondition) == 0x28);
struct InSectorCondition : Condition {            // HLTriggerConditionInSector
    static constexpr addr kTable = 0x1008f01c;
    int32_t sector;
    Numbers units;
    void construct();
    void on_delete();
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "in sector"); }
    void list_properties(base::Array* names, base::Array* values) const;
};
static_assert(sizeof(InSectorCondition) == 0x28);

struct TeamInSectorCondition : ConditionWithNumbers { // HLTriggerConditionTeamInSector: so many units of the player in these sectors
    static constexpr addr kTable = 0x1008f0d4;
    int32_t team, least;
    void construct();
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "team in sector"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(TeamInSectorCondition) == 0x2c);
struct FightingCondition : ConditionWithNumbers { // HLTriggerConditionFighting: so many units in these sectors hit somebody
    static constexpr addr kTable = 0x1008f364;
    int32_t least, perceive;                      // perceive: not used
    bool with_police, with_own, with_innocents;   // which victims count besides opponents
    void construct();
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "fighting..."); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
    bool read_victims(Stream* s);
    bool write_victims(Stream* s) const;
private:
    bool counts(Unit* attacker, Unit* victim) const;
};
static_assert(sizeof(FightingCondition) == 0x2f);
struct BuildingLootedCondition : ConditionWithNumbers { // HLTriggerConditionBuildingsTrashed: one of these is empty or damaged
    static constexpr addr kTable = 0x1008f534;
    int32_t least;                                // not used
    void construct();
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "buildings trashed"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(BuildingLootedCondition) == 0x28);
struct AliveCondition : ConditionWithNumbers {    // HLTriggerConditionAlive: more than so many of these things
    static constexpr addr kTable = 0x1008f5ec;
    int32_t threshold;
    void construct();
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "alive"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
protected:
    template <class Forget, class Count> bool more_than_threshold(const Logic*, Forget, Count);
};
static_assert(sizeof(AliveCondition) == 0x28);
struct DeadCondition : AliveCondition {           // HLTriggerConditionDead
    static constexpr addr kTable = 0x1008f6a4;
    void construct();
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "daed"); }
};
static_assert(sizeof(DeadCondition) == 0x28);

struct PlayerParamCondition : Condition {         // HLTriggerConditionParam
    static constexpr addr kTable = 0x1008f27c;
    int32_t player, param;
    Comparison comparison;
    int32_t value;
    void construct();
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "player param"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(PlayerParamCondition) == 0x18);

struct ThingCondition : Condition {               // HLTriggerConditionThingStatus: one value of a thing
    static constexpr addr kTable = 0x1008f44c;
    enum Value : int32_t {
        Health, ActionKind, Owner, Direction, X, Y, Z, PeopleInside, Money, Bikers, Bulches, Ravers, Hooligans, Rats, Ammunition, Anger, Beer, Consciousness, Dope, Fear, Flirt,
        LeaderNumber, Loyalty, Stamina, Weapon, ContainerNumber, CarDriver
    };
    int32_t thing;
    Value what;
    Comparison comparison;
    float value;
    void construct();
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "thing status"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
protected:
    void construct_as(addr table);
private:
    bool compare(float v) const { return triggers::holds(v, comparison, value); }
    bool compare(int32_t v) const { return triggers::holds(v, comparison, int32_t(int64_t(value))); }
    bool compare_unit(Unit*) const;
};
static_assert(sizeof(ThingCondition) == 0x18);
struct WholeTeamInSectorCondition : ThingCondition { // HLTriggerConditionWholeTeamInSector: every hard-core man
    static constexpr addr kTable = 0x1008f1a4;
    int32_t sector, team;
    void construct();
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "whole team in sector"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(WholeTeamInSectorCondition) == 0x20);
struct CupOwnerCondition : ThingCondition {       // HLTriggerConditionCupOwnerStatus: of the man who carries the cup
    static constexpr addr kTable = 0x1008f73c;
    void construct() { construct_as(kTable); }
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "cup holder status"); }
};
struct LootCarrierCondition : ThingCondition {    // HLTriggerConditionBankRobberStatus: of the man with the loot
    static constexpr addr kTable = 0x1008f7e4;
    void construct() { construct_as(kTable); }
    bool holds(Logic*);
    void describe(char* text) const { std::strcpy(text, "bank robber status"); }
};
#pragma pack(pop)
} // namespace hgn::triggers
