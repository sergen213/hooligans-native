#pragma once
// Vehicles that bring people, and people who appear in buildings.
#include "triggers/plan.h"

namespace hgn::triggers {
#pragma pack(push, 1)
struct TrainTrigger : Event {                 // TriggerTrainArrival
    static constexpr addr kTable = 0x100903ac;
    Numbers passengers;                           // UnitKind
    int32_t vehicle, station, team;
    void construct() { construct_for(0, 0); }
    void construct_for(int32_t vehicle, uint32_t time);
    void on_delete();
    void execute(Logic*);
    void describe(char* text) const;
    char* title(char* text) const;
    void print() const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
    bool read_passengers(Stream* s) { return read(s, passengers); }
    bool write_passengers(Stream* s) const { return write(s, passengers); }
    bool read_team(Stream* s);
    bool write_team(Stream* s) const { return write_named(s, "team:", team); }
};
static_assert(sizeof(TrainTrigger) == 0x38);

struct TramTrigger : TrainTrigger {               // HLTriggerTram
    static constexpr addr kTable = 0x10090b84;
    int32_t from_x, from_y, stop_x, stop_y, player;
    void construct();
    void execute(Logic*);
    bool is_announced() const { return time < 100'000'000; } // later ones wait for the tutorial
    void describe(char* text) const;
    char* title(char* text) const;
    void print() const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(TramTrigger) == 0x4c);

struct PlayerBusTrigger : Event {             // TriggerPlayerBus: the bus of mission 2
    static constexpr addr kTable = 0x10090574;
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
    char* title(char* text) const;
    void print() const;
};
static_assert(sizeof(PlayerBusTrigger) == 0x10);

struct SpawnInBuildingTrigger : Event {       // TriggerSpawnInBuilding
    static constexpr addr kTable = 0x1009097c;
    int32_t building, owner, kind;
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
    void print() const;
};
static_assert(sizeof(SpawnInBuildingTrigger) == 0x1c);
struct SpawnLeaderTrigger : SpawnInBuildingTrigger { // TriggerSpawnLeaderInBuilding
    static constexpr addr kTable = 0x10090a8c;
    Ptr<char> name;
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
    void print() const;
};
static_assert(sizeof(SpawnLeaderTrigger) == 0x20);
#pragma pack(pop)
} // namespace hgn::triggers
