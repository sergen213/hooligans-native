#pragma once
// Cordons: policemen who stand in a line and move it over the map.
#include "opponents/tasks.h"

namespace hgn::opponents {
#pragma pack(push, 1)
struct CordonLine : base::Node {                  // HBCordonLine
    static constexpr addr kTable = 0x503744;
    int32_t x1, y1, x2, y2;

    void construct(const SectorBorder*);
    void construct_between(int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y);
};
static_assert(sizeof(CordonLine) == 0x20);
struct Cordon;
struct CordonPathNode : CordonLine {              // HBCordonPathNode: a line on the way through a sector
    static constexpr addr kTable = 0x50376c;
    Ptr<Cordon> left, right;                      // which join here, on the way back

    void construct(const SectorBorder*);
    void construct_from(const Vertex* from, const Vertex* to);
    CordonPathNode* before() const { return static_cast<CordonPathNode*>(previous.get()); }
};
static_assert(sizeof(CordonPathNode) == 0x28);
struct CordonPlace : base::DataNode {             // HBCordonPlace: one man
    static constexpr addr kTable = 0x4ff91c;
    float share;                                  // where on the line, 0 to 1
    int32_t reserved_18;

    KnownUnit* man() const { return guest::ptr<KnownUnit>(data); }
};
static_assert(sizeof(CordonPlace) == 0x1c);

struct Cordon : base::List {                      // HBCordon: the list of places
    static constexpr addr kTable = 0x4ff944;
    enum class State : int32_t { Ready, Moving, There };
    float progress, step;                         // step: 1 / the longest way; not used
    Ptr<CordonLine> from, current, to;            // current belongs to the cordon
    int32_t crossed;                              // the ends of the two lines change places
    State state;
    float length;

    void construct();
    CordonPlace* add_place(KnownUnit*, float share);
    void lead(CordonLine* from, CordonLine* to);
    bool advance(Bot*, Task*);                    // orders everybody to the next line; false without a goal
    double readiness();                           // 1: all are at their places. Who fights counts double
    bool has_arrived() const;
    bool restart();
    void take_left(const Cordon*);                // its people stand on the left then
    void take_right(const Cordon*);
    void take(float offset, float scale, const Cordon*, float first, float step);
private:
    CordonPlace* place(int32_t i) const { return static_cast<CordonPlace*>(at(i)); }
    void next_line();
};
static_assert(sizeof(Cordon) == 0x3c);

struct AdvanceTask : Task {                       // HBTaskAdvance: through a row of borders
    static constexpr addr kTable = 0x4ff7c4;
    int32_t position;                             // in the path
    Ptr<Numbers> path;                            // borders
    Ptr<base::List> lines;
    Ptr<Cordon> cordon;
    int32_t patience;                             // steps it has waited for the men

    void construct();
    void on_free();
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start();
    bool stop();
    bool step();
    bool is_done() const { return !path || (cordon && !cordon->to) || position >= path->count; }
private:
    void delete_cordon();
};
static_assert(sizeof(AdvanceTask) == 0x48);
struct CordonBorderTask : Task {                  // HBTaskCordonBorder: stands on a border
    static constexpr addr kTable = 0x4ff994;
    int32_t border, sector;
    Ptr<Cordon> cordon;                           // the original does not give it back

    void construct() { construct_for(0xff, -1); cordon = {}; }
    void construct_for(int32_t border, int32_t sector); // the original does not set `cordon`
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start();
    bool step();
};
static_assert(sizeof(CordonBorderTask) == 0x40);
struct RoutTask : Task {                          // HBTaskRout: from a border through a sector, and drives everybody out
    static constexpr addr kTable = 0x4ffc34;
    int32_t border, sector;
    Ptr<base::List> cordons;                      // the first one goes through the sector, the others wait at open borders
    Ptr<base::List> lines;
    Ptr<CordonPathNode> line;                     // the next one; the way begins at the far end
    int32_t patience;

    void construct() { construct_for(0xff, -1); }
    void construct_for(int32_t border, int32_t sector);
    void list_properties(Texts* names, Texts* values);
    int32_t set_property(int32_t place, const char* text);
    bool start();
    bool stop();
    bool step();
    bool is_done() const { return !line; }
private:
    Cordon* first_cordon() const { return static_cast<Cordon*>(cordons->first.get()); }
    void share_out_people(double length);
    bool move_cordons();                          // false: some are still on their way
    void join();
};
static_assert(sizeof(RoutTask) == 0x4c);
#pragma pack(pop)
} // namespace hgn::opponents
