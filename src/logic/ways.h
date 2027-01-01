#pragma once
// How units and cars find their way: from sector to sector, through the borders between them.
#include "logic/classes.h"
#include "logic/parts.h"

namespace hgn::logic {
#pragma pack(push, 1)
struct Sectors : GameObject {                     // HLSectors
    Ptr<Objects<Sector>> sectors;
    Ptr<Objects<SectorBorder>> borders;
    Ptr<Objects<Vertex>> vertices;

    Sector* sector(int32_t i) const { return element(*sectors, i); }
    SectorBorder* border(int32_t i) const { return element(*borders, i); }
    Vertex* vertex(int32_t i) const { return element(*vertices, i); }
    int32_t index_of(const SectorBorder*) const;  // -1 when it is not here

private:
    template <class T> static T* element(const Objects<T>& all, int32_t i) { return i >= 0 && i < all.size() ? all[i] : nullptr; }
};
static_assert(sizeof(Sectors) == 0x14);

struct WayPoint {                                 // HLPathPlanNode: the start, the goal, or a point on a border
    addr table;
    Ptr<WayPoint> next, previous;                 // a point owns its next one
    Ptr<SectorBorder> border;                     // none for start and goal
    int32_t x, y;
    int32_t behind, ahead;                        // cells from the start, and at least to the goal
    bool from_left;                               // crosses the border from its left sector to the right one
    bool in_reach;                                // from here on nobody needs to walk, a shot or throw gets there

    Sector* sector_behind() const { return !border ? nullptr : from_left ? border->left.get() : border->right.get(); }
    Sector* sector_ahead() const { return !border ? nullptr : from_left ? border->right.get() : border->left.get(); }
    int32_t estimate() const { return int32_t(uint32_t(behind) + uint32_t(ahead)); }
    int32_t length_so_far() const;
    int32_t length_left() const;                  // along the next points
    void rate(int32_t goal_x, int32_t goal_y);
    void rate_again();                            // after the points before it have changed
    void connect(WayPoint* before);
    void begin(WayPoint* before, int32_t sector); // the first border on the way out of a sector
    void straighten(const Sectors*);              // moves it to where the line between its neighbours crosses the border
    void pull_to_line(const Sectors*, int32_t ax, int32_t ay, int32_t bx, int32_t by);
    bool sees(const Sectors*, int32_t to_x, int32_t to_y); // a straight line leads there through all borders; otherwise the point moves closer to the line

private:
    void set_side(int32_t sector_behind);
};
static_assert(sizeof(WayPoint) == 0x22 && offsetof(WayPoint, from_left) == 0x20);

struct Way {                                      // HLPath
    addr table;
    Ptr<WayPoint> start, goal;

    int32_t start_sector(const KnowledgeMap* cells) const { return sector_of(cells, start.get()); }
    int32_t goal_sector(const KnowledgeMap* cells) const { return sector_of(cells, goal.get()); }
    void set(const WayPoint* last);               // copies the points up to this one
    void reverse();                               // `goal` keeps its value and is the new start as well

private:
    static int32_t sector_of(const KnowledgeMap* cells, const WayPoint* p) { return p ? cells->sector(p->x, p->y) : 0xff; }
};
static_assert(sizeof(Way) == 12);

struct PointList : base::Array {
    WayPoint*  operator[](int32_t i) const { return guest::ptr<Ptr<WayPoint>>(data.value)[i].get(); }
    void add(WayPoint* p);
    void add_sorted(WayPoint* p);                 // the most promising one is the last
    WayPoint* take_last();
    WayPoint* same_border(const WayPoint* p) const;
    void destroy_points();                        // but not the ones that follow them
    void release_storage() { reserve(0, sizeof(Ptr<WayPoint>)); } // the points themselves survive
};
static_assert(sizeof(PointList) == sizeof(base::Array));

struct PathFinder {                               // HLPathFinder
    addr table;
    Ptr<Way> ways[10];                            // the last ones found, the newest first
    Ptr<KnowledgeMap> cells;
    uint32_t reserved_30[3];
    Ptr<Way> unused[3];                           // meant for the ways into range, which go to `ways` as well
    Ptr<Way> road;                                // the last one for a car

    void use(KnowledgeMap* map);
    void forget();
    WayPoint* find(int32_t x, int32_t y, int32_t to_x, int32_t to_y);
    WayPoint* find_into_range(int32_t x, int32_t y, int32_t to_x, int32_t to_y, int32_t range, bool shooting);
    WayPoint* find_road(int32_t x, int32_t y, int32_t to_x, int32_t to_y);

    Way* known(int32_t x, int32_t y, int32_t to_x, int32_t to_y);
    Way* known_into_range(int32_t x, int32_t y, int32_t to_x, int32_t to_y);
    void keep(Way*);
    void keep_into_range(Way*);
    Way* search(int32_t x, int32_t y, int32_t to_x, int32_t to_y);
    Way* search_road(int32_t x, int32_t y, int32_t to_x, int32_t to_y);
    Way* search_into_range(int32_t x, int32_t y, int32_t to_x, int32_t to_y, int32_t range, bool shooting);
    bool may_pass(WayPoint* p, const WayPoint* before, int32_t range, int32_t goal_x, int32_t goal_y, bool shooting) const;
};
static_assert(sizeof(PathFinder) == 0x4c && offsetof(PathFinder, cells) == 0x2c && offsetof(PathFinder, unused) == 0x3c);
#pragma pack(pop)

// The program and the simulation have a copy of all this each.
struct WayModule {
    const char* name;
    addr point_table, way_table, finder_table, compare_points, sectors; // sectors: variable with the present ones
};
inline constexpr WayModule kProgramWays{"hooligans", 0x504dcc, 0x504dac, 0x504d94, 0x4b3a80, 0x547b30};
inline constexpr WayModule kLogicWays{"logix", 0x10092d34, 0x10092d64, 0x10092d4c, 0x10067f50, 0x100c4540};

WayPoint* construct(const WayModule&, WayPoint*, int32_t x, int32_t y, SectorBorder*);
WayPoint* construct(const WayModule&, WayPoint*, SectorBorder*); // in the middle of it
Way* construct(const WayModule&, Way*);
PathFinder* construct(const WayModule&, PathFinder*);
WayPoint* copy(WayPoint*, const WayPoint& from);
void destruct(const WayModule&, WayPoint*);       // with all that follow
void destruct(const WayModule&, Way*);
void destruct(const WayModule&, PathFinder*);
} // namespace hgn::logic
