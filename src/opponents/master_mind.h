#pragma once
// The mind of all players of the computer: what it knows, its crews and the game tree.
#include "base/engine.h"
#include "opponents/situation.h"

namespace hgn::opponents {
using logic::PathFinder;

#pragma pack(push, 1)
struct MasterMind : Object {                      // HBMasterMind
    static constexpr addr kTable = 0x4fce84;
    static constexpr int32_t kStepsForRound = 16;
    static constexpr int32_t kFar = 1000;
    Ptr<NodeList> objectives;
    Ptr<Objects<Criminal>> criminals;             // by the number of the unit
    Ptr<Pointers<Situation>> open[kPlayers];      // situations in which the player could move
    int32_t time;                                 // steps
    Ptr<KnowledgeMap> map;
    Ptr<Pointers<KnownThing>> things;             // by number
    Ptr<NodeList> bots;
    Ptr<Situation> root, shown;                   // shown: in the debug picture
    Ptr<Objects<KnownSector>> sectors;
    Ptr<Objects<CrewAssignment>> crews;
    Ptr<PathFinder> paths;
    int32_t money[kPlayers];
    Ptr<KnownThing> prison;                       // a police van or building
    Ptr<int16_t> distances;                       // of all pairs of sectors
    float diagonal;                               // of the map
    int32_t speed;                                // of the last step; not used

    void construct();
    void on_free();
    bool read_objectives(Stream* s) { return read_object(s, objectives); }
    bool write_objectives(Stream* s) const { return base::save_object(base::kProgram, objectives.get(), s, 0); }
    bool read_criminals(Stream* s) { return read_object(s, criminals); }
    bool write_criminals(Stream* s) const { return base::save_object(base::kProgram, criminals.get(), s, 0); }

    // ---- knowledge
    void watch(KnowledgeMap*);                    // a mission begins
    void add_thing(ThingInfo*);
    void unit_moved(int32_t unit, ThingInfo* into);
    KnownThing* thing(int32_t number) const { return things->at(number); }
    KnownUnit* unit(int32_t number) const { return as_unit((*things)[number]); }
    KnownBuilding* building(int32_t number) const { return as_building((*things)[number]); }
    KnownVehicle* vehicle(int32_t number) const { return as_vehicle((*things)[number]); }
    KnownContainer* container_of(const KnownThing*) const;
    KnownThing* thing_on(int32_t x, int32_t y) const;
    KnownSector* sector(int32_t number) const { return list_of(sectors.get()).at(number); }
    KnownSector* sector_at(int32_t x, int32_t y) const;
    KnownSector* nearest_sector(int32_t x, int32_t y) const;
    int32_t distance(uint32_t sector_a, uint32_t sector_b) const;
    double nearness(uint32_t sector_a, uint32_t sector_b) const; // 1 for the same sector
    Objects<KnownSector>* path(int32_t x, int32_t y, KnownSector* to, bool by_car); // null when there is none
    Criminal* criminal(int32_t unit) const { return list_of(criminals.get()).at(unit); }
    Criminal* add_crime(const KnownThing* unit, float crime);

    // ---- crews
    CrewAssignment* crew(int32_t i) const;
    CrewAssignment* crew_with_estimate(int32_t id) const;
    Bot* bot(int32_t player) const;
    void make_crew(const Numbers* units, Objective*); // for one objective alone
    void add_to_crew(KnownUnit*);

    // ---- thinking
    bool step();
    double likelihood(int32_t player, const Situation*) const; // share of the player's crews that do what they do there
    void command_objective(int32_t number, int32_t place, const char* value); // from a trigger of the level
    void command_police(int32_t what, int32_t player, const char* units);

    // ---- the debug mode
    void draw(XIIIGraphicNode* picture, int32_t left, int32_t top, float scale);
    void on_key(const base::XIIIEngine::Input*);

    // ---- the steps of a round
    void put_thing(KnownThing*);
    void first_round();
    void update_crews();
    Situation* choose_line();
    void next_round(Situation* chosen);
    void begin_task(const Crew* wanted);
    void remove_idle_tasks();

private:
    template <class T> static bool read_object(Stream* s, Ptr<T>& place) {
        place.value = guest::to_guest(base::load_object(base::kProgram, s, nullptr));
        return bool(place);
    }
    void delete_paths();
    void compute_distances();
    int32_t index_of_pair(uint32_t a, uint32_t b) const;
    CrewAssignment* new_crew();
    void open_situation(Situation*);
    void merge_crews(int32_t i);
    void take_over_estimate(CrewAssignment*, const Situation* chosen, int32_t place);
    void give_default_task(CrewAssignment*);
    void park_vehicle(KnownVehicle*);
    void expand_open_situations();
};
static_assert(sizeof(MasterMind) == 0x64);
#pragma pack(pop)

void collect_children(Pointers<Situation>*, const Situation*);
inline MasterMind* master_mind() { return variable<Ptr<MasterMind>>(original::kMasterMind).get(); }
} // namespace hgn::opponents
