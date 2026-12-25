#pragma once
// Propositions: moves in the game tree of the opponents. A crew could do this; the objective says how good that would be.
#include "opponents/task.h"

namespace hgn::opponents {
#pragma pack(push, 1)
struct Proposition : Node {                       // HBProposition
    static constexpr addr kTable = 0x4fe50c;
    float priority;
    int32_t ply;                                  // in which the crew decided to do it
    int32_t cached_key;                           // 0: not asked yet
    Ptr<Objective> objective;
    Ptr<Task> task;                               // that carries it out

    float set_priority(float v) { return port::virtual_call<float>(this, 56, v); }
    void set_ply(int32_t v) { port::virtual_call<void>(this, 59, v); }
    int32_t key() { return port::virtual_call<int32_t>(this, 62); } // equal for equal propositions
    Proposition* blank_copy() { return port::virtual_call<Proposition*>(this, 63); } // without the values of this struct
    TaskKind kind() { return port::virtual_call<TaskKind>(this, 64); }
    Task* get_task() { return port::virtual_call<Task*>(this, 65); }  // made when it is asked for the first time
    void set_task(Task* t) { port::virtual_call<void>(this, 66, t); }
    Situation* play(Situation* from, Crew* crew) { return port::virtual_call<Situation*>(this, 67, from, crew); } // null: not possible
    void describe(char* text) { port::virtual_call<void>(this, 68, text); }

    void construct() { construct_as(kTable); }
    void construct_as(addr table);
    Proposition* copy();
    int32_t known_key();
    bool next_ply() { ++ply; return true; }
    void put_ply(int32_t v) { ply = v; }
    float put_priority(float v) { return priority = v; }
    void put_task(Task* t) { set(task, t); }
    Task* own_task();

    struct Own {
        static int32_t key(Proposition* p) { return int32_t(p->kind()) << 16; }
        static Situation* play(Proposition*, Situation* from, Crew* crew);
        static void describe(Proposition*, char* text) { std::strcpy(text, "Dummy proposition"); }
    };
};
static_assert(sizeof(Proposition) == 0x3c);
#pragma pack(pop)
} // namespace hgn::opponents
