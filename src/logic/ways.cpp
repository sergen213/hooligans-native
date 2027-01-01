#include "logic/ways.h"
#include "logic/map.h"
#include <algorithm>
#include <cstdlib>
#include <iterator>
#include <utility>

namespace hgn::logic {
namespace {
constexpr int32_t kNoSector = 0xff;
addr table_of(const WayModule& m, addr preferred) { return port::place(m.name, preferred); }
Sectors* present_sectors(const WayModule& m) { return guest::ref<Ptr<Sectors>>(port::place(m.name, m.sectors)).get(); }
const WayModule& module_of(const PathFinder* f) { return f->table == table_of(kLogicWays, kLogicWays.finder_table) ? kLogicWays : kProgramWays; }
template <class T> void delete_object(T* object) {      // the table knows the module
    if (object) port::virtual_call<void>(object, 0, 1);
}
template <class... A> WayPoint* new_point(const WayModule& m, A... a) { return construct(m, allocate<WayPoint>(), a...); }
} // namespace

// ---- borders and sectors --------------------------------------------------------------------------------
int32_t Sectors::index_of(const SectorBorder* b) const {
    if (b)
        for (int32_t i = 0; i < borders->size(); ++i)
            if ((*borders)[i] == b) return i;
    return -1;
}
bool SectorBorder::is_open(uint8_t who) const { return left && right && open & who; }
void SectorBorder::set_open(uint8_t who, bool on) { open = uint8_t(on ? open | who : open & ~who); }
bool SectorBorder::touches(int32_t sector) const { return (left && left->id == sector) || (right && right->id == sector); }
void SectorBorder::middle(int32_t* x, int32_t* y, const Sectors* s) const {
    *x = (s->vertex(b)->x + s->vertex(a)->x) / 2;
    *y = (s->vertex(b)->y + s->vertex(a)->y) / 2;
}
SectorBorder* Sector::border(int32_t i) const {
    if (i < 0 || !borders || i >= borders->count) return nullptr;
    return guest::ptr<SectorBorder>(static_cast<base::DataNode*>(borders->at(i))->data);
}
void Sector::connect(int32_t number, SectorBorder* b) {
    for (int32_t i = 0; i < borders->count; ++i) {
        base::DataNode* const n = static_cast<base::DataNode*>(borders->at(i));
        if (n->data == addr(number)) port::virtual_call<void>(n, 8, b);
    }
}

void Sector::add_thing(int32_t number) {
    if (std::ranges::find(things, number) == things.end()) things.insert(things.count, number);
}
void Sector::remove_thing(int32_t number) {
    if (const int32_t* const place = std::ranges::find(things, number); place != things.end()) things.erase(int32_t(place - things.begin()));
}

// ---- points ---------------------------------------------------------------------------------------------
WayPoint* construct(const WayModule& m, WayPoint* p, int32_t x, int32_t y, SectorBorder* border) {
    p->table = table_of(m, m.point_table);
    p->next = p->previous = {};
    p->border = {guest::to_guest(border)};
    p->x = x;
    p->y = y;
    p->behind = p->ahead = 0;
    p->from_left = p->in_reach = false;
    return p;
}
WayPoint* construct(const WayModule& m, WayPoint* p, SectorBorder* border) {
    int32_t x = 0, y = 0;
    border->middle(&x, &y, present_sectors(m));
    return construct(m, p, x, y, border);
}
WayPoint* copy(WayPoint* p, const WayPoint& from) { return &(*p = from); }
void destruct(const WayModule& m, WayPoint* p) {
    p->table = table_of(m, m.point_table);
    delete_object(p->next.get());
}
int32_t WayPoint::length_so_far() const {
    if (!previous) return 0;
    const int32_t segment = distance(x, y, previous->x, previous->y);
    return int32_t(uint32_t(previous->behind) + uint32_t(segment));
}
int32_t WayPoint::length_left() const {
    if (!next) return 0;
    const int32_t segment = distance(x, y, next->x, next->y);
    return int32_t(uint32_t(next->length_left()) + uint32_t(segment));
}
void WayPoint::rate(int32_t goal_x, int32_t goal_y) {
    behind = length_so_far();
    ahead = distance(x, y, goal_x, goal_y);
}
void WayPoint::rate_again() {                     // forgets the distance to the point before
    behind = previous->behind;
    for (WayPoint* p = next.get(); p; p = p->next.get()) p->behind = p->previous->behind;
}
void WayPoint::set_side(int32_t sector) {
    if (border->left && border->left->id == sector) from_left = true;
    else if (border->right && border->right->id == sector) from_left = false;
}
void WayPoint::begin(WayPoint* before, int32_t sector) {
    previous = {guest::to_guest(before)};
    set_side(sector);
}
void WayPoint::connect(WayPoint* before) {
    if (before->previous.get() == this) return;
    previous = {guest::to_guest(before)};
    if (!border) return;
    if (const Sector* const s = before->sector_ahead()) set_side(s->id); // the original crashes when the one before is no border
}

namespace {
// Where the line from (ax, ay) to (bx, by) crosses the border.
struct Crossing {
    Vertex a, b;                                  // of the border
    int32_t x = 0, y = 0;
    bool exists = false;

    Crossing(const Sectors* s, const SectorBorder* border, int32_t ax, int32_t ay, int32_t bx, int32_t by) : a(*s->vertex(border->a)), b(*s->vertex(border->b)) {
        const int32_t line_y = ay - by, line_x = bx - ax, line = by * ax - bx * ay;
        const int32_t border_y = a.y - b.y, border_x = b.x - a.x, own = b.y * a.x - b.x * a.y;
        const int32_t det = line_x * border_y - line_y * border_x;
        if (det == 0) return;
        exists = true;
        x = int32_t(double(line * border_x - line_x * own) / det + 0.5); // towards zero, so it is only rounded when it is positive
        y = int32_t(double(line_y * own - line * border_y) / det + 0.5);
    }
    bool is_short() const { return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) < 16; }
    // A point outside the border, or too close to its ends, goes to `margin` cells from the end. True when it was there.
    bool pull_inside(WayPoint* p, int32_t margin) const {
        p->x = x;
        p->y = y;
        const int32_t dx = b.x - a.x, dy = a.y - b.y;
        if (std::abs(dx) < std::abs(dy)) {
            const Vertex &top = a.y < b.y ? a : b, &bottom = a.y < b.y ? b : a;
            const int32_t slope = margin * dx / dy;
            if (y < top.y + margin) {
                p->y = top.y + margin;
                p->x = top.x - slope;
            } else if (y > bottom.y - margin) {
                p->y = bottom.y - margin;
                p->x = bottom.x + slope;
            } else return false;
            return true;
        }
        const Vertex &left = a.x < b.x ? a : b, &right = a.x < b.x ? b : a;
        const int32_t slope = margin * dy / dx;
        if (x < left.x + margin) {
            p->x = left.x + margin;
            p->y = left.y - slope;
        } else if (x > right.x - margin) {
            p->x = right.x - margin;
            p->y = right.y + slope;
        } else return false;
        return true;
    }
};
} // namespace

void WayPoint::pull_to_line(const Sectors* s, int32_t ax, int32_t ay, int32_t bx, int32_t by) {
    if (!border) return;                          // the original crashes
    const Crossing c(s, border.get(), ax, ay, bx, by);
    if (c.exists && !c.is_short()) c.pull_inside(this, 2);
}
void WayPoint::straighten(const Sectors* s) {
    if (next && previous) pull_to_line(s, next->x, next->y, previous->x, previous->y);
}
bool WayPoint::sees(const Sectors* s, int32_t to_x, int32_t to_y) {
    if (!previous || !previous->previous) return true;
    if (!next)
        for (WayPoint* p = previous.get(); p && p->previous; p = p->previous.get()) p->pull_to_line(s, x, y, to_x, to_y);
    if (!previous->sees(s, to_x, to_y)) return false;
    const Crossing c(s, border.get(), to_x, to_y, previous->x, previous->y);
    return c.exists && !c.pull_inside(this, 1);
}

// ---- lists of points ------------------------------------------------------------------------------------
void PointList::add(WayPoint* p) {
    if (resize(count + 1, 4)) guest::ptr<Ptr<WayPoint>>(data.value)[count - 1] = {guest::to_guest(p)};
}
void PointList::add_sorted(WayPoint* p) {
    int32_t low = 0, high = count;
    while (low < high) {
        const int32_t middle = (low + high) / 2, other = (*this)[middle]->estimate();
        if (p->estimate() == other) high = low = middle;
        if (p->estimate() > other) high = middle;
        else low = middle + 1;
    }
    insert(low, 1, 4);
    guest::ptr<Ptr<WayPoint>>(data.value)[low] = {guest::to_guest(p)};
}
WayPoint* PointList::take_last() {
    WayPoint* const p = (*this)[count - 1];
    guest::ptr<Ptr<WayPoint>>(data.value)[count - 1] = {};
    remove(count - 1, 1, 4);
    return p;
}
WayPoint* PointList::same_border(const WayPoint* p) const {
    for (int32_t i = 0; i < count; ++i)
        if ((*this)[i]->border.value == p->border.value) return (*this)[i];
    return nullptr;
}
void PointList::destroy_points() {
    for (int32_t i = count - 1; i >= 0; --i) {
        WayPoint* const p = (*this)[i];
        p->next = {};
        delete_object(p);
        guest::ptr<Ptr<WayPoint>>(data.value)[i] = {};
        remove(i, 1, 4);
    }
}

// ---- ways -----------------------------------------------------------------------------------------------
Way* construct(const WayModule& m, Way* w) {
    w->table = table_of(m, m.way_table);
    w->start = w->goal = {};
    return w;
}
void destruct(const WayModule& m, Way* w) {
    w->table = table_of(m, m.way_table);
    delete_object(w->start.get());
}
void Way::set(const WayPoint* last) {
    WayPoint* p = copy(allocate<WayPoint>(), *last);
    goal = {guest::to_guest(p)};
    while (p->previous) {
        WayPoint* const before = copy(allocate<WayPoint>(), *p->previous);
        p->previous = {guest::to_guest(before)};
        before->next = {guest::to_guest(p)};
        p = before;
    }
    start = {guest::to_guest(p)};
}
void Way::reverse() {
    WayPoint* p = start.get();
    start = goal;
    while (p) {
        std::swap(p->next, p->previous);
        p = p->previous.get();
    }
}

// ---- the search -----------------------------------------------------------------------------------------
namespace {
void initialize(const WayModule& ways, PointList& points) {
    points = {};
    points.compare = port::place(ways.name, ways.compare_points);
    points.step = 16;
}
struct LocalPoints : PointList {
    explicit LocalPoints(const WayModule& ways) { initialize(ways, *this); }
    ~LocalPoints() { release_storage(); }
    LocalPoints(const LocalPoints&) = delete;
};

// Each kind of search says which borders it tries (`before` there is a point), and which points it keeps.
struct EveryBorder {
    uint8_t who;
    bool tries(const SectorBorder* b) const { return b->is_open(who); }
    bool keeps(WayPoint*, const WayPoint*) const { return true; }
};
struct IntoRange {
    const PathFinder& finder;
    int32_t range, goal_x, goal_y;
    bool shooting;
    bool tries(const SectorBorder*) const { return true; }
    bool keeps(WayPoint* p, const WayPoint* before) const { return finder.may_pass(p, before, range, goal_x, goal_y, shooting); }
};

template <class Borders> struct Search {
    const PathFinder& finder;
    const Borders& borders;
    PointList &waiting, &done;
    int32_t to_x, to_y;
    const WayModule& module = module_of(&finder);
    int32_t target = finder.cells->sector(to_x, to_y);

    Way* arrive(WayPoint* before) {
        WayPoint* const p = new_point(module, to_x, to_y, static_cast<SectorBorder*>(nullptr));
        p->connect(before);
        done.add(p);
        Way* const w = construct(module, allocate<Way>());
        w->set(p);
        waiting.destroy_points();
        done.destroy_points();
        return w;
    }
    void leave_sector(WayPoint* from, const Sector* s) {
        for (int32_t i = 0; SectorBorder* const b = s->border(i); ++i) {
            if (!borders.tries(b)) continue;
            WayPoint* const p = new_point(module, b);
            p->begin(from, s->id);
            if (borders.keeps(p, from)) {
                p->rate(to_x, to_y);
                waiting.add_sorted(p);
            } else delete_object(p);
        }
    }
    void go_on(WayPoint* from) {
        const Sector* const s = from->sector_ahead();
        if (!s) return;
        for (int32_t i = 0; SectorBorder* const b = s->border(i); ++i) {
            const Sector* const old = from->sector_behind();
            if (b == from->border.get() || !borders.tries(b) || b->left.get() == old || b->right.get() == old) continue;
            WayPoint* const p = new_point(module, b);
            p->connect(from);
            p->rate(to_x, to_y);
            if (borders.keeps(p, from)) offer(p);
            else delete_object(p);
        }
    }
    void offer(WayPoint* p) {                     // keeps the better one of two points on the same border
        WayPoint* const passed = done.same_border(p);
        WayPoint* const other = passed ? passed : waiting.same_border(p);
        if (!other) return waiting.add_sorted(p);
        if (p->estimate() < other->estimate()) {
            other->connect(p->previous.get());    // its own length stays that of the longer way when it still waits
            if (passed) other->rate_again();
        }
        delete_object(p);
    }
    Way* run(int32_t x, int32_t y, bool start_in_reach) {
        WayPoint* const start = new_point(module, x, y, static_cast<SectorBorder*>(nullptr));
        if (start_in_reach) start->in_reach = true;
        done.add(start);
        const Sector* const s = static_cast<const Sectors*>(finder.cells->sectors.get())->sector(finder.cells->sector(x, y));
        if (!s || s->id == target) return arrive(start);
        leave_sector(start, s);
        while (waiting.count) {
            WayPoint* const p = waiting.take_last();
            done.add(p);
            if (p->border && p->border->touches(target)) return arrive(p);
            go_on(p);
        }
        return nullptr;
    }
};
} // namespace

Way* PathFinder::search(int32_t x, int32_t y, int32_t to_x, int32_t to_y) {
    if (cells->sector(to_x, to_y) == kNoSector) return nullptr;
    const WayModule& m = module_of(this);
    LocalPoints waiting(m), done(m);
    const EveryBorder open{SectorBorder::kWalk};
    if (Way* const w = Search<EveryBorder>{*this, open, waiting, done, to_x, to_y}.run(x, y, false)) return w;
    done.destroy_points();
    waiting.destroy_points();
    return nullptr;
}
Way* PathFinder::search_road(int32_t x, int32_t y, int32_t to_x, int32_t to_y) {
    if (cells->sector(to_x, to_y) == kNoSector) return nullptr;
    const WayModule& m = module_of(this);
    PointList* const waiting = allocate<PointList>();
    initialize(m, *waiting);
    PointList* const done = allocate<PointList>();
    initialize(m, *done);
    const EveryBorder open{SectorBorder::kDrive};
    if (Way* const w = Search<EveryBorder>{*this, open, *waiting, *done, to_x, to_y}.run(x, y, false)) return w; // both lists are lost memory, as in the original
    for (PointList* const points : {done, waiting}) { // and here their points are
        points->release_storage();
        guest::free(guest::to_guest(points));
    }
    return nullptr;
}
// Goes from the goal back to the unit: how far a shot gets counts from the goal.
Way* PathFinder::search_into_range(int32_t x, int32_t y, int32_t to_x, int32_t to_y, int32_t range, bool shooting) {
    if (cells->sector(x, y) == kNoSector) return nullptr;
    const WayModule& m = module_of(this);
    LocalPoints waiting(m), done(m);
    const IntoRange rule{*this, range, to_x, to_y, shooting};
    if (Way* const w = Search<IntoRange>{*this, rule, waiting, done, x, y}.run(to_x, to_y, true)) return w;
    done.destroy_points();
    waiting.destroy_points();
    return nullptr;
}
bool PathFinder::may_pass(WayPoint* p, const WayPoint* before, int32_t range, int32_t goal_x, int32_t goal_y, bool shooting) const {
    if (!before->in_reach) {
        p->in_reach = false;
        return p->border->is_open(SectorBorder::kWalk);
    }
    if (p->sees(static_cast<const Sectors*>(cells->sectors.get()), goal_x, goal_y)) {
        if (p->length_so_far() > range) {
            p->in_reach = false;
            return p->border->is_open(SectorBorder::kWalk);
        }
        if (p->border->is_open(shooting ? SectorBorder::kShoot : SectorBorder::kThrow)) return p->in_reach = true;
    }
    if (!p->border->is_open(SectorBorder::kWalk)) return false;
    p->in_reach = false;
    return true;
}

// ---- the finder -----------------------------------------------------------------------------------------
PathFinder* construct(const WayModule& m, PathFinder* f) {
    f->table = table_of(m, m.finder_table);
    for (Ptr<Way>& w : f->ways) w = {};           // `cells` stays as it is until use()
    for (uint32_t& r : f->reserved_30) r = 0;
    for (Ptr<Way>& w : f->unused) w = {};
    f->road = {};
    return f;
}
void destruct(const WayModule& m, PathFinder* f) {
    f->table = table_of(m, m.finder_table);
    for (const Ptr<Way>& w : f->ways) delete_object(w.get());
    for (const Ptr<Way>& w : f->unused) delete_object(w.get());
    delete_object(f->road.get());
}
void PathFinder::forget() {
    for (Ptr<Way>& w : ways) delete_object(std::exchange(w, {}).get());
    for (Ptr<Way>& w : unused) delete_object(std::exchange(w, {}).get());
}
void PathFinder::use(KnowledgeMap* map) {
    forget();
    cells = {guest::to_guest(map)};
}
namespace {
void move_point(WayPoint* p, int32_t x, int32_t y) {
    p->x = x;
    p->y = y;
}
} // namespace
Way* PathFinder::known(int32_t x, int32_t y, int32_t to_x, int32_t to_y) {
    const int32_t from = cells->sector(x, y), to = cells->sector(to_x, to_y);
    for (Ptr<Way>* w = ways; w != std::end(ways) && *w; ++w) {
        if ((*w)->start_sector(cells.get()) != from || (*w)->goal_sector(cells.get()) != to) continue;
        std::rotate(ways, w, w + 1);
        move_point(ways[0]->start.get(), x, y);
        move_point(ways[0]->goal.get(), to_x, to_y);
        return ways[0].get();
    }
    return nullptr;
}
// Reversed ways have the place of the unit as their goal, so this finds something only for a unit that already stands there.
Way* PathFinder::known_into_range(int32_t x, int32_t y, int32_t to_x, int32_t to_y) {
    const int32_t from = cells->sector(x, y);
    for (int32_t i = 0; i < 3 && ways[i]; ++i) {
        if (ways[i]->start_sector(cells.get()) != from || ways[i]->goal->x != to_x || ways[i]->goal->y != to_y) continue;
        std::rotate(ways, ways + i, ways + i + 1);
        move_point(ways[0]->start.get(), x, y);
        return ways[0].get();
    }
    return nullptr;
}
void PathFinder::keep(Way* w) {
    if (!w) return;
    delete_object(ways[9].get());
    std::copy_backward(ways, ways + 9, ways + 10);
    ways[0] = {guest::to_guest(w)};
}
void PathFinder::keep_into_range(Way* w) {
    if (!w) return;
    if (unused[2]) delete_object(ways[2].get());        // never true: the third way is lost memory
    std::copy_backward(ways, ways + 2, ways + 3);
    ways[0] = {guest::to_guest(w)};
}
WayPoint* PathFinder::find(int32_t x, int32_t y, int32_t to_x, int32_t to_y) {
    if (Way* const w = known(x, y, to_x, to_y)) return w->start.get();
    Way* const w = search(x, y, to_x, to_y);
    if (!w) return nullptr;
    keep(w);
    return w->start.get();
}
WayPoint* PathFinder::find_into_range(int32_t x, int32_t y, int32_t to_x, int32_t to_y, int32_t range, bool shooting) {
    if (Way* const w = known_into_range(x, y, to_x, to_y)) return w->start.get();
    Way* const w = search_into_range(x, y, to_x, to_y, range, shooting);
    if (!w) return nullptr;
    w->reverse();
    keep_into_range(w);
    return w->start.get();
}
WayPoint* PathFinder::find_road(int32_t x, int32_t y, int32_t to_x, int32_t to_y) {
    Way* const w = search_road(x, y, to_x, to_y);
    if (!w) return nullptr;
    delete_object(road.get());
    road = {guest::to_guest(w)};
    return w->start.get();
}
} // namespace hgn::logic
