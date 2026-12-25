#pragma once
// Objectives: what a player of the computer wants. Levels give them; each proposes what crews could do and values situations.
#include "opponents/proposition.h"

namespace hgn::opponents {
enum class ObjectiveKind : int32_t { Dummy, Program, Defend, Enter, Destroy, Control, Hassle, Trouble, Party, Money, Contain, Patrol, Protect, Clear, Backup, Donut, Avoid };

#pragma pack(push, 1)
struct Objective : Node {                         // HBObjective; the id is the player and, from bit 16 on, the number of the objective
    static constexpr addr kTable = 0x4fe184;
    static constexpr float kOff = -1;
    float priority;                               // negative: switched off
    Ptr<Numbers> assignment;                      // units that work only for this objective; null: anybody
    uint32_t depends_on;                          // Situation::Changed: when it must look again

    float set_priority(float v) { return port::virtual_call<float>(this, 56, v); }
    ObjectiveKind kind() { return port::virtual_call<ObjectiveKind>(this, 61); }
    void list_properties(Texts* names, Texts* values) { port::virtual_call<void>(this, 62, names, values); }
    int32_t set_property(int32_t place, const char* text) { return port::virtual_call<int32_t>(this, 63, place, text); }
    NodeList* propose(Situation* s) { return port::virtual_call<NodeList*>(this, 64, s); } // a new list
    double value(Situation* s) { return port::virtual_call<double>(this, 65, s); }

    void construct() { construct_as(kTable); }
    void construct_as(addr table);
    int32_t player() const { return id & 0xffff; }
    int32_t number() const { return id >> 16; }
    void describe(char* text) const { std::strcpy(text, name ? name.get() : ""); } // the original crashes without a name
    void change_priority(float);                  // people of its own are free when it is switched off
    void assign(const Numbers*);
    bool has_unit(int32_t number) const;
    double effort(const Situation*);                   // the more its crews do, the smaller
    void describe_all(char* text);                // kind and values

    struct Own {
        static void list_properties(Objective*, Texts* names, Texts* values);
        static int32_t set_property(Objective*, int32_t place, const char* text);
        static NodeList* propose(Objective*, Situation*);
        static double value(Objective*, Situation*) { return 0; }
    };
};
static_assert(sizeof(Objective) == 0x34);
#pragma pack(pop)
} // namespace hgn::opponents
