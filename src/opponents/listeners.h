#pragma once
// What the opponents hear from the simulation. Both are lists of functions that it calls (HLEventListener).
#include "opponents/master_mind.h"

namespace hgn::opponents {
#pragma pack(push, 1)
struct Listener : Node {                          // HLEventListener
    static constexpr addr kTable = 0x4bd54c;
    void construct_as(addr table, const char* name);
};
struct TaskListener : Listener {                  // HBTaskListener
    static constexpr addr kTable = 0x4fca94;
    Ptr<NodeList> bots;

    void construct() { construct_as(kTable, "suffe tasklistener"); bots = {}; }
    void noticed(int32_t player, int32_t unit, Event, int32_t who);
    void param_changed(int32_t player, int32_t param, int32_t value);
    void task_ordered(int32_t player, const char* text); // by a trigger of the level
private:
    static void make_place(Task*);
};
struct KnowledgeListener : Listener {             // HBKnowledgeListener
    static constexpr addr kTable = 0x4fcbd4;
    Ptr<MasterMind> mind;
    Ptr<NodeList> bots;

    void construct() { construct_as(kTable, "vette knowledgelistener"); bots = {}; }
    void map_changed(KnowledgeMap*);
    void thing_created(ThingInfo* t) { mind->add_thing(t); }
    void unit_moved(int32_t unit, ThingInfo* into) { mind->unit_moved(unit, into); }
    void param_changed(int32_t player, int32_t param, int32_t value);
    void objective_ordered(int32_t number, int32_t place, const char* value); // negative numbers: what the police know
};
#pragma pack(pop)
} // namespace hgn::opponents
