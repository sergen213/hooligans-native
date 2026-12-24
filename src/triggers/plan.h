#pragma once
// The plan: everything that happens at a fixed step of the mission, from the impact of a weapon to the triggers of the level.
#include "triggers/property_list.h"
#include "triggers/simulation.h"
#include "triggers/stream.h"

namespace hgn::triggers {
#pragma pack(push, 1)
struct Event : logic::EventItem {                 // LogicPlanItem
    static constexpr addr kTable = 0x1009047c;
    static constexpr std::string_view kType = ".?AVLogicPlanItem@@";

    // What the class of the event does.
    void run(Logic* l) { port::virtual_call<void>(this, slot::Execute, l); }
    uint32_t repeat_after() { return port::virtual_call<uint32_t>(this, 31); } // steps; 0 = it happens only once
    bool counts_down() { return port::virtual_call<bool>(this, 33); }    // the program shows the time until it happens

    Event* following() const { return static_cast<Event*>(next.get()); }
    void construct() { begin(this, kTable); time = 0; next = {}; }
    void on_free();
    uint32_t planned_time() const { return time; }
    bool is_due(uint32_t now, uint32_t steps) const { return time - now < steps; }
    void describe(char* text) const;
    void print() const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
};
#pragma pack(pop)
static_assert(sizeof(Event) == 16);

void insert(Logic*, Event*, uint32_t steps_from_now); // 0: at once. The plan owns it from now on
void remove(Logic*, Event*);
Object* find_trigger(Logic*, int32_t id);         // custom trigger of the level with this number
void run_due_events(Logic*);

// The result of a mission.
void end_mission(Logic*, int32_t player, bool won, Event* cause);
void end_mission_later(Logic*, int32_t player, bool won, uint32_t steps, Event* cause); // removes all other tests for the end
void cancel_all_but(Logic*, Event* kept);     // vehicles that are leaving the ground stay as well

// Functions that the program calls, for the level editor and the tutorial.
Event* create_trigger(int32_t type);
void delete_trigger(Event*);
void insert_trigger(Event*);
void remove_trigger(Event*);
int32_t plan_size();
void plan_first_trains_now();

#pragma pack(push, 1)
struct EnterEvent : Event {                   // LogicPlanEnterMsg
    static constexpr addr kTable = 0x10090d0c;
    int32_t thing, container;
    void construct(int32_t thing, int32_t container);
    void execute(Logic*);
    void describe(char* text) const;
    void print() const;
};
static_assert(sizeof(EnterEvent) == 0x18);
struct PickLockEvent : Event {                // LogicPlanPickLock
    static constexpr addr kTable = 0x10090df4;
    int32_t building, thief;
    void construct(int32_t thief, int32_t building);
    void execute(Logic*);
    void describe(char* text) const;
};
static_assert(sizeof(PickLockEvent) == 0x18);
struct GoreEvent : Event {                    // LogicPlanGoreMsg
    static constexpr addr kTable = 0x10090edc;
    int32_t x, y, size, kind;
    void construct(int32_t x, int32_t y, int32_t size, int32_t kind);
    void execute(Logic*);
    void describe(char* text) const;
};
static_assert(sizeof(GoreEvent) == 0x20);
struct WeaponUseEvent : Event {               // LogicPlanWeaponExecute
    static constexpr addr kTable = 0x10090ff4;
    int32_t x, y, unit;
    Ptr<logic::Weapon> weapon;                    // while loading: its number
    void construct(logic::Weapon* weapon, int32_t unit, int32_t x, int32_t y);
    void execute(Logic*);
    void describe(char* text) const;
    void print() const;
    void after_load();
    bool read_weapon(Stream*);
    bool write_weapon(Stream*) const;
};
static_assert(sizeof(WeaponUseEvent) == 0x20);
struct ImpactEvent : Event {                  // LogicPlanWeaponImpact
    static constexpr addr kTable = 0x1009110c;
    int32_t x, y, unit, begin_time;
    Ptr<logic::Weapon> weapon;
    void construct(logic::Weapon* weapon, int32_t unit, int32_t x, int32_t y, int32_t begin_time);
    void execute(Logic*);
    void describe(char* text) const;
    void print() const;
    void after_load();
    bool read_weapon(Stream*);
    bool write_weapon(Stream*) const;
};
static_assert(sizeof(ImpactEvent) == 0x24);
struct HurtEvent : Event {                    // LogicPlanHurtThing
    static constexpr addr kTable = 0x1009123c;
    int32_t thing, attacker;
    float health_damage, consciousness_damage;
    int32_t from_x, from_y;
    void construct(int32_t thing, float health_damage, float consciousness_damage, int32_t from_x, int32_t from_y, int32_t attacker);
    void execute(Logic*);
    void describe(char* text) const;
    void print() const;
};
static_assert(sizeof(HurtEvent) == 0x28);
struct GameOverEvent : Event {                // LogicPlanGameOver
    static constexpr addr kTable = 0x10091384;
    int32_t player;
    void construct(int32_t player);
    void execute(Logic*);
    void describe(char* text) const;
};
static_assert(sizeof(GameOverEvent) == 0x14);
struct ShowResultEvent : Event {              // LogicPlanNotifyGameOver
    static constexpr addr kTable = 0x10091454;
    int32_t player;
    bool won;
    void construct(int32_t player, bool won);
    void execute(Logic*);
    void describe(char* text) const;
};
static_assert(sizeof(ShowResultEvent) == 0x15);
struct SetHeightEvent : Event {               // LogicPlanWarpZ
    static constexpr addr kTable = 0x1009153c;
    static constexpr std::string_view kType = ".?AVLogicPlanWarpZ@@";
    int32_t thing, z;
    void construct(int32_t thing, int32_t z);
    void execute(Logic*);
    void describe(char* text) const;
};
static_assert(sizeof(SetHeightEvent) == 0x18);
struct TechLevelEvent : Event {               // LogicPlanTechLevel
    static constexpr addr kTable = 0x10091624;
    int32_t level;
    void construct();
    void execute(Logic*);
    void describe(char* text) const;
    void list_properties();
    int32_t set_property(int32_t place, const char* text);
};
static_assert(sizeof(TechLevelEvent) == 0x14);
#pragma pack(pop)
} // namespace hgn::triggers
