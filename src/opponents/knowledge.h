#pragma once
// What the opponents know about the things on the map.
#include "opponents/map.h"

namespace hgn::opponents {
struct CrewAssignment;
struct KnownSector;
struct Command;
using logic::ThingInfo;
using logic::UnitInfo;

namespace status {                                // bits of ThingInfo::status
using namespace logic::status;
constexpr uint32_t kHasLoot = 1u << 8;
}
namespace move { constexpr int32_t kGivesUp = 18; } // number of a MoveInfo: the unit can be arrested

#pragma pack(push, 1)
struct KnownThing : Object {                      // HBThing
    static constexpr addr kTable = 0x4fcf0c;
    static constexpr std::string_view kType = ".?AVHBThing@@";
    Ptr<ThingInfo> info;

    // What the class of the thing does.
    int32_t x() { return port::virtual_call<int32_t>(this, 27); }
    int32_t y() { return port::virtual_call<int32_t>(this, 28); }
    bool is_gone() { return port::virtual_call<bool>(this, 29); }

    void construct(ThingInfo*);
    int32_t own_x() const { return info->x; }
    int32_t own_y() const { return info->y; }
    bool is_destroyed() const { return info->health <= 0; }
    int32_t number() const { return info->number; }
    int32_t team() const { return info->owner; }
    int32_t kind() const { return info->picture; }
    int32_t move_number() const { return info->action ? reinterpret_cast<const int32_t*>(info->action.get())[5] : -1; } // of its current MoveInfo
    KnownSector* sector();
    uint8_t sector_number();                      // 0 when it is nowhere
};
static_assert(sizeof(KnownThing) == 0xc);
struct KnownContainer : KnownThing {              // HBContainer
    static constexpr addr kTable = 0x4fe314;
    static constexpr std::string_view kType = ".?AVHBContainer@@";
    void construct(ThingInfo*);
    int32_t people() const;
    int32_t person(int32_t i) const;              // number, 0 when there is none
    bool contains(const KnownThing*) const;
};
struct KnownBuilding : KnownContainer {           // HBBuilding
    static constexpr addr kTable = 0x4fd00c;
    static constexpr std::string_view kType = ".?AVHBBuilding@@";
    void construct(ThingInfo*);
    int32_t door_x() const { return inside().x + inside().exit_x; }
    int32_t door_y() const { return inside().y + inside().exit_y; }
    bool is_closed() const { return move_number() == 2; }
    const logic::ContainerInfo& inside() const { return static_cast<const logic::ContainerInfo&>(*info); }
};
struct KnownVehicle : KnownContainer {            // HBVehicle
    static constexpr addr kTable = 0x4fcf8c;
    static constexpr std::string_view kType = ".?AVHBVehicle@@";
    Ptr<KnownSector> parked_in;
    void construct(ThingInfo*);
};
static_assert(sizeof(KnownVehicle) == 0x10);
struct Task;
struct KnownUnit : KnownThing {                   // HBUnit
    static constexpr addr kTable = 0x4fd08c;
    static constexpr std::string_view kType = ".?AVHBUnit@@";
    Ptr<Command> command;                         // what it does for a task
    Ptr<CrewAssignment> crew;

    void construct(ThingInfo*);
    bool is_out() const { return info->health <= 0 || info->status & status::kOutOfPlay; }
    const UnitInfo& unit() const { return static_cast<const UnitInfo&>(*info); }
    Task* task() const;
};
static_assert(sizeof(KnownUnit) == 0x14);

struct KnownSector : Object {                     // HBSector
    static constexpr addr kTable = 0x4feaec;
    Ptr<Sector> sector;
    int32_t x, y;                                 // in the middle of its borders
    Ptr<Pointers<KnownBuilding>> buildings;
    Ptr<Pointers<KnownVehicle>> vehicles;
    float trouble;                                // since the last round
    Ptr<KnownThing> bricks;                       // a pile of them

    void construct(Sector*, int32_t x, int32_t y);
    void on_free();
    uint8_t number() const { return sector->id; }
    void add_building(KnownBuilding* b) { buildings->append(b); }
    KnownBuilding* building(int32_t i) const { return buildings->at(i); }
    KnownVehicle* vehicle(int32_t i) const { return vehicles->at(i); }
    void add_vehicle(KnownVehicle*);
    void remove_vehicle(KnownVehicle*);
    bool is_beside(const KnownSector* other) const { return border_between(sector.get(), other->sector.get()); }
    int32_t border_with(const KnownSector* other) const; // its number, or -1
};
static_assert(sizeof(KnownSector) == 0x24);

struct Criminal : Node {                          // HBCriminal: what the police know about a unit
    static constexpr addr kTable = 0x4fcd34;
    float crime;
    int32_t time;                                 // of the last crime; not used
    void construct();
    float set_crime(float v) { return crime = v; }
    void mark_as_seen() { flags |= 1u << 31; }    // by the police
};
#pragma pack(pop)

// The kinds of units that a crew consists of: neither supporters nor bystanders.
inline bool is_fighter(int32_t kind) { return kind != 3 && kind != 0 && kind <= 14; }
inline void add_trouble(KnownSector* s, float v) { if (s) s->trouble = v + s->trouble; }
KnownUnit* as_unit(KnownThing*);
KnownBuilding* as_building(KnownThing*);
KnownVehicle* as_vehicle(KnownThing*);
KnownContainer* as_container(KnownThing*);
inline int32_t distance_squared(int32_t dx, int32_t dy) { return dx * dx + dy * dy; }
} // namespace hgn::opponents
