#pragma once
// Situations: the nodes of the game tree. The players move in turn, one for each ply; a situation shares what is the same with its parent.
#include "opponents/objective.h"

namespace hgn::opponents {
#pragma pack(push, 1)
struct Situation : NodeList {                     // HBSituation
    static constexpr addr kTable = 0x4ff114;
    enum Shared : uint32_t {                      // flags: the block belongs to the parent
        kObjectiveScores = 1u << 17, kTrouble = 1u << 18, kVehicles = 1u << 19, kMoney = 1u << 20, kScores = 1u << 21, kCrews = 1u << 22, kStrength = 1u << 23, kAll = 0x7f << 17
    };
    static constexpr uint32_t kPlayers = 0xffu << 24; // flags: bit 31 - n: player n has a crew
    enum Changed : uint32_t { kUnused = 1, kStrengthChanged = 2, kOwnCrewsChanged = 4, kOtherCrewsChanged = 8, kMoneyChanged = 16, kVehiclesChanged = 0x20, kTroubleChanged = 0x40 };

    int32_t time, ply, key;
    Ptr<float> strength;                          // of each player in each sector: [sector * 4 + player]
    Ptr<float> trouble;                           // in each sector
    Ptr<uint8_t> vehicle_count;                   // in each sector
    Ptr<int32_t> money;                           // of each player
    Ptr<Objects<Crew>> crews;
    Ptr<float> scores;                            // of each player, for this situation alone
    Ptr<float> best_scores;                       // of the best situation that can follow
    Ptr<float> objective_scores;                  // in the order of the objectives
    Ptr<Situation> best;
    Ptr<Crew> moved;                              // the crew that did something new here
    uint32_t changed;

    int32_t player() const { return ply % opponents::kPlayers; }
    Situation* parent() const { return static_cast<Situation*>(list.get()); }
    Crew* crew(int32_t i) const { return list_of(crews.get()).at(i); }

    void construct();
    void construct_child(const Situation* parent);
    void on_delete();
    void on_free();

    float strength_of(int32_t sector, int32_t player) const { return strength.get()[sector * 4 + player]; }
    float strength_of_others(int32_t sector, int32_t player) const;
    float trouble_in(int32_t sector) const { return trouble.get()[sector]; }
    Crew* crew_with_id(int32_t id) const;

    Situation* expand(NodeList* objectives);      // the best new situation that the player could make
    Situation* first_of_player(int32_t player);   // along the best line
    Situation* likeliest(int32_t player);         // by what the crews of the player really do
    void replace_crew(Crew* before, Crew* after);
    void replace_moved_crew(Crew* before, Crew* after);
    void add_crew(Crew*);
    void remove_crew(Crew*);
    void next_ply();                              // to a player who has crews
    void compute_strength();
    void compute_vehicles();
    void compute_trouble();
    void compute_scores(NodeList* objectives);
    void set_money(const int32_t* of_players);
    void draw(XIIIGraphicNode* picture, int32_t left, int32_t top, float scale);
    void pass_up(const Situation* child);         // the scores of the best child, up to the root

private:
    template <class T> bool is_borrowed(const Ptr<T>& mine, Ptr<T> Situation::* place) const;
    void own_crews(bool with_content);
    void copy_objective_scores(const NodeList* objectives);
    void crews_changed(bool own);
};
static_assert(sizeof(Situation) == 0x6c);
#pragma pack(pop)
} // namespace hgn::opponents
