#pragma once
// Actions of the custom triggers that bring new people and vehicles, or give orders to people.
#include "triggers/custom_trigger.h"

namespace hgn::triggers {
#pragma pack(push, 1)
struct SpawnAction : Action {                     // HLTriggerActionSpawn: in one of these buildings, by chance
    static constexpr addr kTable = 0x1008de14;
    Numbers buildings, units;
    int32_t team;
    void construct();
    void on_delete();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "spawn"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
    bool read_buildings(Stream*);                 // one number without a name in early levels
    bool write_buildings(Stream*) const;
    bool read_units(Stream* s) { return read(s, units); }
    bool write_units(Stream* s) const { return write(s, units); }
};
static_assert(sizeof(SpawnAction) == 0x44);

struct SpawnWithOrdersAction : Action {           // HLTriggerActionFixedIDSpawn
    static constexpr addr kTable = 0x1008df64;
    bool in_building;
    Numbers places;                               // buildings, or x and y
    Numbers units;
    int32_t team, objective;                      // the computer opponents get the numbers of the new units for this objective
    Ptr<Plan> orders;
    int32_t weapon_level;
    void construct();
    void on_delete();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "spawn with fixed ids"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
    bool read_places(Stream* s) { return read(s, places); }
    bool write_places(Stream* s) const { return write(s, places); }
    bool read_units(Stream* s) { return read(s, units); }
    bool write_units(Stream* s) const { return write(s, units); }
    bool read_orders(Stream*);
    bool write_orders(Stream*) const;
    bool read_weapon(Stream* s) { return read_named(s, "wpn:", weapon_level); }
    bool write_weapon(Stream* s) const { return write_named(s, "wpn:", weapon_level); }
private:
    void create_units(Logic*, Numbers& created) const;
};
static_assert(sizeof(SpawnWithOrdersAction) == 0x51);

struct CommandAction : Action {                   // HLTriggerActionCommand: orders for new units or for some that exist
    static constexpr addr kTable = 0x1008e3c4;
    bool new_units;
    Numbers units;                                // kinds of new ones, else their numbers
    bool in_container;
    int32_t x, y;                                 // x: the container
    int32_t team;
    Ptr<Plan> orders;
    int32_t objective;
    void construct();
    void on_delete();
    void on_free() { base::destroy_object(orders.get()); }
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "command unit"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
    bool read_units(Stream*);
    bool write_units(Stream*) const;
};
static_assert(sizeof(CommandAction) == 0x3a);

struct TrainAction : Action {                     // HLTriggerActionTrain
    static constexpr addr kTable = 0x1008e024;
    int32_t delay, train, station;
    Numbers passengers;
    int32_t team;
    void construct();
    void on_delete();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "train"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
    bool read_passengers(Stream* s) { return read(s, passengers); } // the numbers of TargetScore and StadiumScore as well
    bool write_passengers(Stream* s) const { return write(s, passengers); }
};
static_assert(sizeof(TrainAction) == 0x34);
struct TramAction : TrainAction {                 // HLTriggerActionTram
    static constexpr addr kTable = 0x1008e12c;
    int32_t from_x, from_y, stop_x, stop_y;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "tram"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(TramAction) == 0x44);

struct VehicleAction : Action {                   // HLTriggerActionVehicleSpawn
    static constexpr addr kTable = 0x1008e83c;
    Ptr<char> name;
    int32_t driver, team;                         // driver: UnitKind, 0 = none
    int32_t x, y, direction, to_x, to_y;
    int32_t objective;
    int32_t tunnel_after;                         // steps until it drives through a tunnel; 0 = never
    Numbers passengers;
    int32_t weapon_level;
    void construct();
    void on_delete();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "vehicle spawn"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
    bool read_passengers(Stream*);
    bool write_passengers(Stream*) const;
    bool read_weapon(Stream* s) { return read_named(s, "weap:", weapon_level); }
    bool write_weapon(Stream* s) const { return write_named(s, "weap:", weapon_level); }
protected:
    void drive_through_tunnel(Logic*, Car*) const;
};
static_assert(sizeof(VehicleAction) == 0x50);
struct PlayerBusAction : VehicleAction {          // HLTriggerActionVehicleSpawnLvl5: the bus of mission 5 fetches the men
    static constexpr addr kTable = 0x1008e91c;
    Numbers leaders;                              // two, not used
    void construct();
    void on_delete();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "lvl5 vehicle spawn"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
    bool read_leaders(Stream* s) { return read(s, leaders); }
    bool write_leaders(Stream* s) const { return write(s, leaders); }
};
static_assert(sizeof(PlayerBusAction) == 0x6c);

struct TicketManAction : Action {                 // HLTriggerActionLvl7TicketMan: walks to a brothel with something worth stealing
    static constexpr addr kTable = 0x1008ec8c;
    int32_t x, y, brothel;
    void construct();
    void execute(Logic*, CustomTrigger*);
    void describe(char* text) const { std::strcpy(text, "lvl7 ticketman spawn"); }
    void list_properties(base::Array* names, base::Array* values) const;
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(TicketManAction) == 0x14);
#pragma pack(pop)
} // namespace hgn::triggers
