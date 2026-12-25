#pragma once
// Crews: people who do something together. A crew in a situation is only an estimate of them.
#include "opponents/debug_picture.h"
#include "opponents/knowledge.h"

namespace hgn::opponents {
struct Objective;
struct Proposition;
struct Situation;

#pragma pack(push, 1)
struct CrewAssignment : Objects<KnownUnit> {      // HBCrewAssignment: the men themselves
    static constexpr addr kTable = 0x4fe294;
    Ptr<struct Crew> estimate;
    int16_t sector, destination;
    Ptr<Task> task;
    Ptr<Objective> objective;

    void construct();
    KnownUnit* man(int32_t i) const { return list_of(const_cast<CrewAssignment*>(this)).at(i); }
    int32_t team() const;
    void add(KnownUnit*);
    void add_all(const CrewAssignment*);
    void remove(KnownUnit*);                      // when it belongs to this crew
    bool update();                                // leaves out who is gone or too far away, and finds the sectors
private:
    void forget(KnownUnit*);
    KnownUnit* nearest_to(int32_t x, int32_t y) const;
    void forget_distant(int32_t most);            // whose sector is farther away
};
static_assert(sizeof(CrewAssignment) == 0x34);

struct Crew : Object {                            // HBCrew
    static constexpr addr kTable = 0x4fe964;
    enum Owned : int32_t { kPath = 1, kProposition = 2 };
    int32_t team, id;
    int16_t sector, destination, final_destination, x, y;
    Ptr<Proposition> proposition;                 // what it does in this situation
    Ptr<Objective> objective;
    float health, consciousness, stamina;         // the first two are sums, the others averages
    float damage, anger, fear, intoxication, dope, speed;
    float support;                                // share of supporters and bystanders
    float loyalty;
    int32_t specials;                             // bit n: somebody of UnitKind n is there
    int32_t owned;                                // Owned
    float crime;
    int32_t fixed;                                // bit 0: belongs to an objective with people of its own
    Ptr<Objects<KnownSector>> path;
    Ptr<Situation> situation;                     // that made the estimate

    void construct();
    void construct_copy(const Crew*);
    void on_free();
    void change_team(int32_t v) { team = v; }
    void change_id(int32_t v) { id = v; }
    float strength() const { return float((double(health) + consciousness) * damage); }
    double exact_strength() const { return (double(health) + consciousness) * damage; }
    void estimate(const CrewAssignment*);
    void take_path(Objects<KnownSector>*);        // owns it from now on
    void take_proposition(Proposition*);
    bool can_reach(uint32_t sector) const;
    void set_sector(int16_t);
    void describe(char* text) const;
    void draw(XIIIGraphicNode* picture, int32_t left, int32_t top, float scale) const; // into the picture of the debug mode
};
static_assert(sizeof(Crew) == 0x66);
#pragma pack(pop)
} // namespace hgn::opponents
