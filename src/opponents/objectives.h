#pragma once
// The kinds of objectives. The functions are what each class puts into its virtual table.
#include "opponents/propositions.h"
#include "opponents/situation.h"

namespace hgn::opponents {
#pragma pack(push, 1)
struct ListObjective : Objective {                // about some sectors or things
    Ptr<Numbers> targets;

    void construct_empty(addr table, uint32_t changes = 0) { construct_as(table); targets = {}; depends_on = changes; }
    void on_free() { delete_array(targets.get()); } // a fault of the original: the assignment is not given back. Two classes have no such function
    void list_sectors(Texts* names, Texts* values);
    void list_targets(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
protected:
    bool is_in(const Crew*) const;                // the crew is in one of the sectors or on the way there
};
struct AvoidObjective : ListObjective {           // HBObjectiveAvoid: keep out of some sectors
    static constexpr addr kTable = 0x4fd10c;
    void construct() { construct_empty(kTable, Situation::kOwnCrewsChanged); }
    NodeList* propose(Situation*) { return base::construct_xiii_list(base::kProgram, allocate<NodeList>()); }
    double value(Situation*);
};
struct DonutObjective : ListObjective {           // HBObjectiveDonut: go to some sectors
    static constexpr addr kTable = 0x4fd224;
    void construct() { construct_empty(kTable); }
    NodeList* propose(Situation*);
};
struct PartyObjective : ListObjective {           // HBObjectiveParty: drink beer
    static constexpr addr kTable = 0x4fd7a4;
    void construct() { construct_empty(kTable, Situation::kOwnCrewsChanged); }
    NodeList* propose(Situation*);
    double value(Situation*);
};
struct TroubleObjective : ListObjective {         // HBObjectiveTrouble: fight in some sectors
    static constexpr addr kTable = 0x4fdaf4;
    void construct() { construct_empty(kTable, Situation::kStrengthChanged | Situation::kUnused); }
    NodeList* propose(Situation*);
    double value(Situation*);
};
struct DefendObjective : ListObjective {          // HBObjectiveDefend: some sectors
    static constexpr addr kTable = 0x4fdf54;
    void construct() { construct_empty(kTable, Situation::kStrengthChanged | Situation::kUnused); }
    NodeList* propose(Situation*);
    double value(Situation*);
};
struct MoneyObjective : ListObjective {           // HBObjectiveMoney: loot in some sectors
    static constexpr addr kTable = 0x4fd68c;
    void construct() { construct_empty(kTable, Situation::kMoneyChanged); }
    NodeList* propose(Situation*);
    double value(Situation*);
};
struct ControlObjective : ListObjective {         // HBObjectiveControl: own some things
    static constexpr addr kTable = 0x4fdc0c;
    void construct() { construct_empty(kTable); }
    NodeList* propose(Situation*);
    double value(Situation*);
};
struct DestroyObjective : ListObjective {         // HBObjectiveDestroy: some things
    static constexpr addr kTable = 0x4fdd24;
    void construct() { construct_empty(kTable); }
    NodeList* propose(Situation*);
};
struct EnterObjective : ListObjective {           // HBObjectiveEnter: some things
    static constexpr addr kTable = 0x4fde3c;
    void construct() { construct_empty(kTable, Situation::kStrengthChanged); }
    NodeList* propose(Situation*);
};
struct ProtectObjective : ListObjective {         // HBObjectiveProtect: some things
    static constexpr addr kTable = 0x4fd574;
    void construct() { construct_empty(kTable, Situation::kStrengthChanged); }
    NodeList* propose(Situation*);
    double value(Situation*);
};
struct BackupObjective : ListObjective {          // HBObjectiveBackup: arrest criminals, with some vehicles and prisons
    static constexpr addr kTable = 0x4fd33c;
    void construct() { construct_empty(kTable); }
    NodeList* propose(Situation*);
    double value(Situation*);
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
};
struct PatrolObjective : ListObjective {          // HBObjectivePatrol: some sectors
    static constexpr addr kTable = 0x4fd8bc;
    Ptr<base::List> suspects;                     // data nodes of units that should be checked
    void construct() { construct_empty(kTable, Situation::kUnused | Situation::kTroubleChanged); set(suspects, base::construct_list(base::kProgram, allocate<base::List>())); }
    NodeList* propose(Situation*);
    double value(Situation*);
    void on_free();
};
struct ClearObjective : Objective {               // HBObjectiveClear: drive everybody out of some sectors
    static constexpr addr kTable = 0x4fd454;
    int32_t destination;                          // sector
    Ptr<Numbers> sectors;
    Ptr<Numbers> borders;                         // of each sector, on the way to the destination; null: not looked up yet
    void construct() { construct_as(kTable); destination = -1; sectors = borders = {}; depends_on = Situation::kStrengthChanged; }
    NodeList* propose(Situation*);
    double value(Situation*);
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
private:
    void find_borders();
};
struct ContainObjective : Objective {             // HBObjectiveContain: nobody leaves the sector
    static constexpr addr kTable = 0x4fd9d4;
    int32_t sector;
    Ptr<Numbers> units;                           // not used
    Ptr<Numbers> crews;                           // ids of those that tried to leave
    void construct() { construct_as(kTable); sector = -1; units = crews = {}; depends_on = Situation::kStrengthChanged; }
    NodeList* propose(Situation*);
    double value(Situation*);
    void on_free() { delete_array(crews.get()); } // a fault of the original: the units and the assignment are not given back
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
private:
    void find_leaving_crews(const Situation*);
};
struct ProgramObjective : Objective {             // HBObjectiveProgram: some tasks one after the other
    static constexpr addr kTable = 0x4fe06c;
    Ptr<Objects<Task>> tasks;
    void construct() { construct_as(kTable); tasks = {}; }
    NodeList* propose(Situation*);
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool read_tasks(Stream*);
    bool write_tasks(Stream*);
};
struct ProgramProposition : Proposition {         // HBPropositionProgram: to do a given task
    static constexpr addr kTable = 0x4fedfc;
    void construct(Task* t) { construct_as(kTable); set(task, t); }
    int32_t key() { return Own::key(this) ^ int32_t(task.value); }
    Proposition* blank_copy() const { return create<ProgramProposition>(task.get()); }
    void describe(char* text) const;
};
static_assert(sizeof(AvoidObjective) == 0x38 && sizeof(PatrolObjective) == 0x3c && sizeof(ClearObjective) == 0x40 && sizeof(ContainObjective) == 0x40 && sizeof(ProgramObjective) == 0x38);
#pragma pack(pop)
} // namespace hgn::opponents
