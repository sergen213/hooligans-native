#pragma once
// The kinds of propositions. The functions are what each class puts into its virtual table.
#include "opponents/cordon.h"

namespace hgn::opponents {
#pragma pack(push, 1)
struct WaitProposition : Proposition {            // HBPropositionWait
    static constexpr addr kTable = 0x50270c;
    void construct() { construct_as(kTable); }
    Proposition* blank_copy() const { return create<WaitProposition>(); }
    Task* get_task() const { return task ? task.get() : create<WaitTask>(); } // the original does not keep the new one
    void describe(char* text) const { std::strcpy(text, "Wait"); }
};
struct SectorProposition : Proposition {          // to do something in a sector
    int32_t sector;
    void construct_with(addr table, int32_t s) { construct_as(table); sector = s; }
    int32_t key() { return Own::key(this) ^ sector; }
};
struct CrewProposition : Proposition {            // to do something to another crew
    int32_t target;                               // id of the crew, for one kind the number of a thing
    void construct_with(addr table, int32_t t) { construct_as(table); target = t; }
protected:
    Crew* target_in(const Situation* s) const { return s->crew_with_id(target); }
    bool meets(const Crew* target, const Crew* crew) const; // here or there
    Numbers* people_of_target() const;            // null when the crew is gone; the original forgets the list in both cases
};
struct BorderProposition : Proposition {          // to do something at a border
    int32_t border, sector;
    int32_t key() { return Own::key(this) ^ int32_t(uint32_t(border) << 8) ^ sector; }
};
struct TargetsProposition : Proposition {         // to do something with several things
    Ptr<Numbers> targets;
    void construct_with(addr table, const Numbers* n) { construct_as(table); set(targets, copy_numbers(n)); }
    void end(addr table);                         // destructor
    int32_t key();
    Situation* play(Situation* from, Crew* crew);
protected:
    void describe_as(const char* verb, char* text) const;
};

struct PatrolProposition : SectorProposition {    // HBPropositionPatrol
    static constexpr addr kTable = 0x4ff68c;
    void construct(int32_t s) { construct_with(kTable, s); }
    Proposition* blank_copy() const { return create<PatrolProposition>(sector); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct GuardProposition : SectorProposition {     // HBPropositionGuard
    static constexpr addr kTable = 0x5015e4;
    void construct(int32_t s) { construct_with(kTable, s); }
    Proposition* blank_copy() const { return create<GuardProposition>(sector); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct LootProposition : SectorProposition {      // HBPropositionLoot
    static constexpr addr kTable = 0x501864;
    void construct(int32_t s) { construct_with(kTable, s); }
    Proposition* blank_copy() const { return create<LootProposition>(sector); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct MoveProposition : SectorProposition {      // HBPropositionMove
    static constexpr addr kTable = 0x5024bc;
    void construct(int32_t s) { construct_with(kTable, s); }
    Proposition* blank_copy() const { return create<MoveProposition>(sector); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct DriveProposition : SectorProposition {     // HBPropositionDrive
    static constexpr addr kTable = 0x50224c;
    Ptr<Numbers> vehicles;                        // null: what is there
    void construct(int32_t sector, const Numbers* vehicles);
    Proposition* blank_copy() const { return create<DriveProposition>(sector, vehicles.get()); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct BeerProposition : SectorProposition {      // HBPropositionBeer
    static constexpr addr kTable = 0x50050c;
    float limit;                                  // of drunkenness
    void construct(int32_t sector, float limit);
    Proposition* blank_copy() const { return create<BeerProposition>(sector, limit); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
    int32_t key();
};
struct ChantProposition : Proposition {           // HBPropositionChant
    static constexpr addr kTable = 0x500b64;
    void construct() { construct_as(kTable); }
    Proposition* blank_copy() const { return create<ChantProposition>(); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct AttackProposition : CrewProposition {      // HBPropositionAttack
    static constexpr addr kTable = 0x501edc;
    void construct(int32_t t) { construct_with(kTable, t); }
    Proposition* blank_copy() const { return create<AttackProposition>(target); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct GasProposition : CrewProposition {         // HBPropositionGas
    static constexpr addr kTable = 0x4ffff4;
    void construct(int32_t t) { construct_with(kTable, t); }
    Proposition* blank_copy() const { return create<GasProposition>(target); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct CheckProposition : CrewProposition {       // HBPropositionCheck
    static constexpr addr kTable = 0x500264;
    void construct(int32_t t) { construct_with(kTable, t); }
    Proposition* blank_copy() const { return create<CheckProposition>(target); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct ArrestProposition : CrewProposition {      // HBPropositionArrest
    static constexpr addr kTable = 0x4ff414;
    int32_t prison;                               // number of the thing
    void construct(int32_t target, int32_t prison);
    Proposition* blank_copy() const { return create<ArrestProposition>(target, prison); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
    int32_t key() { return Own::key(this) ^ int32_t(uint32_t(prison) << 8) ^ target; }
};
struct BrickProposition : CrewProposition {       // HBPropositionBrick
    static constexpr addr kTable = 0x500904;
    int32_t pile;
    void construct(int32_t target, int32_t pile);
    Proposition* blank_copy() const { return create<BrickProposition>(target, pile); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct CordonBorderProposition : BorderProposition { // HBPropositionCordon
    static constexpr addr kTable = 0x4ffaec;
    Ptr<KnownSector> beyond, here;                // here: the given one. Not set when there is no such border
    void construct(int32_t border, int32_t sector);
    Proposition* blank_copy() const { return create<CordonBorderProposition>(border, sector); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct GuardBorderProposition : BorderProposition { // HBPropositionGuardBorder
    static constexpr addr kTable = 0x50135c;
    Ptr<KnownSector> here, beyond;
    void construct(int32_t border, int32_t sector);
    Proposition* blank_copy() const { return create<GuardBorderProposition>(border, sector); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct RoutProposition : BorderProposition {      // HBPropositionRout
    static constexpr addr kTable = 0x4ffd8c;
    void construct(int32_t sector, int32_t border);
    Proposition* blank_copy() const { return create<RoutProposition>(sector, border); }
    Task* get_task();
    Situation* play(Situation* from, Crew* crew);
    void describe(char* text) const;
};
struct EnterProposition : TargetsProposition {    // HBPropositionEnter
    static constexpr addr kTable = 0x500f3c;
    void construct(const Numbers* n) { construct_with(kTable, n); }
    void on_delete() { end(kTable); }
    Proposition* blank_copy() const { return create<EnterProposition>(targets.get()); }
    Task* get_task();
    void describe(char* text) const;
};
struct DestroyProposition : TargetsProposition {  // HBPropositionDestroy
    static constexpr addr kTable = 0x501c4c;
    void construct(const Numbers* n) { construct_with(kTable, n); }
    void on_delete() { end(kTable); }
    Proposition* blank_copy() const { return create<DestroyProposition>(targets.get()); }
    Task* get_task();
    void describe(char* text) const;
};
#pragma pack(pop)
static_assert(sizeof(MoveProposition) == 0x40 && sizeof(DriveProposition) == 0x44 && sizeof(BeerProposition) == 0x44 && sizeof(ArrestProposition) == 0x44 && sizeof(CordonBorderProposition) == 0x4c);
static_assert(sizeof(RoutProposition) == 0x44 && sizeof(EnterProposition) == 0x40);
Crew* copy_of(const Crew*);
} // namespace hgn::opponents
