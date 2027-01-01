#include "logic/map.h"
#include "logic/combat.h"
#include "logic/create.h"
#include "logic/ways.h"
#include "logic/classes.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace hgn::logic {
int32_t distance(int32_t ax, int32_t ay, int32_t bx, int32_t by) {
    const uint32_t dx = uint32_t(bx) - uint32_t(ax), dy = uint32_t(by) - uint32_t(ay);
    const int32_t squared = int32_t(dx * dx + dy * dy);
    // A negative wrapped sum made the x87 conversion return INT64_MIN; callers read only its low word.
    return squared < 0 ? 0 : int32_t(std::sqrt(double(squared)));
}
int32_t direction_to(int32_t x, int32_t y, uint8_t direction, int32_t to_x, int32_t to_y) {
    const int32_t right = to_x - x, up = y - to_y;
    int32_t sector;
    if (up > -2 * right) {
        if (2 * up > right) sector = up <= 2 * right ? 1 : 0;
        else sector = -2 * up >= right ? 3 : 2;
    } else {
        if (2 * up > right) sector = -2 * up < right ? 7 : 6;
        else sector = up > 2 * right ? 5 : 4;
    }
    int8_t turn = int8_t(sector - direction);
    if (turn < -4) turn = int8_t(turn + 8);
    if (turn > 4) turn = int8_t(turn - 8);
    return turn;
}

// ---- cells ----------------------------------------------------------------------------------------------
void KnowledgeMap::set_cell(int32_t x, int32_t y, uint32_t value) {
    if (contains(x, y)) *at(x, y) = value;
}
void KnowledgeMap::set_thing(int32_t x, int32_t y, int32_t number) {
    if (number <= int32_t(kThing) && contains(x, y)) *at(x, y) = (*at(x, y) & ~kThing) | uint32_t(number);
}
void KnowledgeMap::set_sector(int32_t x, int32_t y, uint8_t sector) {
    if (contains(x, y)) *at(x, y) = (*at(x, y) & 0xffffff) | uint32_t(sector) << 24;
}
void KnowledgeMap::set_covered(int32_t x, int32_t y, bool on) {
    if (!contains(x, y)) return;
    if (on) *at(x, y) |= kCovered;
    else *at(x, y) &= ~(kCovered | kEntrance | kThing);
}
void KnowledgeMap::set_entrance(int32_t x, int32_t y, bool on) {
    if (!contains(x, y)) return;
    if (on) *at(x, y) |= kEntrance | kCovered;
    else *at(x, y) &= ~kEntrance;
}
bool KnowledgeMap::create(int32_t w, int32_t h) {
    if (cells) base::release(&cells);
    const int32_t count = h * w;
    cells = {base::allocate(uint32_t(count) * 4)};
    if (!cells) return false;
    width = w;
    height = h;
    if (count) std::memset(cells.get(), 0, uint32_t(count) * 4);
    return true;
}
bool KnowledgeMap::resize(uint32_t w, uint32_t h) {
    const Ptr<uint32_t> bigger{base::allocate(h * w * 4)};
    if (!bigger) return false;
    for (uint32_t x = 0; x < w; ++x)
        for (uint32_t y = 0; y < h; ++y) bigger.get()[y * w + x] = cell(int32_t(x), int32_t(y));
    width = int32_t(w);                           // fault of the original: the old cells are never given back
    height = int32_t(h);
    cells = bigger;
    return true;
}

// ---- sorted list of things ------------------------------------------------------------------------------
namespace {
Thing* previous(const Thing* t) { return static_cast<Thing*>(t->previous.get()); }
Thing* next(const Thing* t) { return static_cast<Thing*>(t->next.get()); }
bool is_behind(const Thing* t, int32_t x, int32_t y) { return t->info->x > x || (t->info->x == x && t->info->y > y); }
bool is_before(const Thing* t, int32_t x, int32_t y) { return t->info->x < x || (t->info->x == x && t->info->y < y); }
bool is_alive(const Thing* t) { return t->info->status & status::kAlive; }
ThingSector* all_things(const Map* m) { return m->things.get()->get(); }
} // namespace

void place(ThingSector* s, Thing* t, int32_t x, int32_t y) {
    Thing* marker = t;
    for (Thing* p = previous(t); p && is_behind(p, x, y); p = previous(p)) marker = p;
    s->things->move_before(marker, t);
}
bool move_in_sector(ThingSector* s, Thing* t, int32_t x, int32_t y) {
    if (t->info->x == x && t->info->y == y) return true;
    Thing *first = t, *last = t;                  // all things with this x lie between them
    while (Thing* const p = previous(first)) {
        if (p->info->x < x) break;
        first = p;
    }
    while (Thing* const n = next(last)) {
        if (n->info->x > x) break;
        last = n;
    }
    const auto in_the_way = [&](Thing* other) {
        const ThingInfo& i = *other->info;
        return i.y == y && i.x == x && i.z == t->info->z && is_alive(other) && other->container() != static_cast<Thing*>(t);
    };
    for (Thing* n = first; n != last; n = next(n))
        if (in_the_way(n)) return false;
    if (in_the_way(last)) return false;
    Thing* marker = t;
    if (is_behind(t, x, y)) {
        for (Thing* p = previous(t); p && is_behind(p, x, y); p = previous(p)) marker = p;
        s->things->move_before(marker, t);
    } else {
        for (Thing* n = next(t); n && is_before(n, x, y); n = next(n)) marker = n;
        s->things->move_after(marker, t);
    }
    return true;
}
void things_within(const Map* m, int32_t x, int32_t y, int32_t range, int32_t kind, Numbers* found) { things_within(all_things(m), x, y, range, kind, found); }
void things_within(const ThingSector* s, int32_t x, int32_t y, int32_t range, int32_t, Numbers* found) {
    Thing* first = static_cast<Thing*>(s->things->first.get());
    if (!first) return;                           // the original needs at least one thing
    while (Thing* const n = next(first)) {
        if (n->info->x >= x - range) break;
        first = n;
    }
    Thing* last = first;
    while (Thing* const n = next(last)) {
        if (n->info->x > x + range) break;
        last = n;
    }
    found->clear();
    for (Thing* t = first; t != last; t = next(t)) // fault of the original: never looks at the last one, and always at the one in front of the range
        if (std::abs(t->info->y - y) <= range && is_alive(t)) found->append(t->info->number);
}
Unit* nearest_unit(const Map* m, int32_t x, int32_t y) { return nearest_unit(all_things(m), x, y); }
Unit* nearest_unit(const ThingSector* s, int32_t x, int32_t y) {
    Thing* t = static_cast<Thing*>(s->things->first.get());
    Unit* nearest = nullptr;
    while (t && !nearest) {
        nearest = as<Unit>(t);
        t = next(t);
    }
    if (!nearest) return nullptr;
    int32_t least = distance(nearest->info->x, nearest->info->y, x, y);
    for (; t && t->info->x < least + x; t = next(t)) {
        Unit* const u = as<Unit>(t);
        if (!u) continue;
        const int32_t d = distance(x, y, t->info->x, t->info->y);
        if (d >= least) continue;
        least = d;
        nearest = u;
    }
    return nearest;
}
void things_around(const Map* m, Thing* t, int32_t range, int32_t, Numbers* found) {
    const int32_t x = t->info->x, y = t->info->y;
    const KnowledgeMap& cells = *m->strategy;
    found->clear();
    // Walls first. Fault of the original: the numbers for east and west are exchanged.
    static constexpr struct { int8_t dx, dy, direction; } kWalls[] = {{-1, -1, 7}, {0, -1, 0}, {1, -1, 1}, {-1, 0, 2}, {1, 0, 6}, {-1, 1, 5}, {0, 1, 4}, {1, 1, 3}};
    for (const auto& w : kWalls)
        if (cells.is_blocked(x + w.dx, y + w.dy)) found->append(kNoThing + w.direction);
    things_around(all_things(m), t, range, 0, found);
}
void things_around(const ThingSector*, Thing* t, int32_t range, int32_t, Numbers* found) {
    const int32_t x = t->info->x, y = t->info->y;
    Thing *first = t, *last = t;
    while (Thing* const p = previous(first)) {
        if (p->info->x + range < x) break;
        first = p;
    }
    while (Thing* const n = next(last)) {
        if (n->info->x - range > x) break;
        last = n;
    }
    for (Thing* n = first;; n = next(n)) {
        if (std::abs(n->info->y - y) <= range && n != t && is_alive(n)) found->append(n->info->number);
        if (n == last) break;
    }
}

// ---- things on the cells --------------------------------------------------------------------------------
namespace {
Sector* find_sector(const KnowledgeMap& cells, int32_t sector) { return static_cast<const Sectors*>(cells.sectors.get())->sector(sector); }

template <class F> void for_each_covered(const ThingInfo& info, int32_t direction, F f) { // all cells besides its own
    int32_t x = 0, y = 0;
    for (int32_t i = 0; info.ground->point(direction, i, x, y); ++i) f(x + info.x, y + info.y);
}
void clear_covered(KnowledgeMap& cells, const ThingInfo& info) {
    for_each_covered(info, info.direction & 7, [&](int32_t x, int32_t y) {
        if (cells.is_covered(x, y) && cells.thing(x, y) == info.number) cells.set_covered(x, y, false);
    });
}
bool belongs_to_sector(Thing* t) { return as<Unit>(t) || as<Car>(t); }
void leave_sector(const KnowledgeMap& cells, uint8_t sector, int32_t number) {
    if (Sector* const s = find_sector(cells, sector)) s->remove_thing(number);
}
void enter_sector(const KnowledgeMap& cells, uint8_t sector, int32_t number) {
    if (Sector* const s = find_sector(cells, sector)) s->add_thing(number);
}
} // namespace

int32_t number_at(const Map* m, int32_t x, int32_t y) { return m->strategy->thing(x, y); }
bool is_open(const Map* m, int32_t x, int32_t y) {
    constexpr uint32_t kClosed = KnowledgeMap::kBlocked | KnowledgeMap::kBlocked << 1 | KnowledgeMap::kEntrance | KnowledgeMap::kCovered;
    return m->strategy->contains(x, y) && !(m->strategy->cell(x, y) & kClosed);
}
int32_t neighbour(const Map* m, Thing* t, int32_t dx, int32_t dy) {
    if (dx == 0 && dy == 0) return t->info->number;
    int32_t x = t->info->x, y = t->info->y;
    if (ContainerThing* const c = as<ContainerThing>(t)) {
        x = c->entrance_x();
        y = c->entrance_y();
    }
    x += dx;
    y += dy;
    if (const int32_t n = m->strategy->thing(x, y)) return n;
    return is_open(m, x, y) ? 0 : kNoThing;
}
int32_t neighbour_of_vehicle(const Map* m, ContainerThing* c, int32_t dx, int32_t dy) {
    if (dx == 0 && dy == 0) return c->info->number;
    const int32_t y = c->entrance_y() + dy, x = c->entrance_x() + dx;
    if (const int32_t n = m->strategy->thing(x, y)) return n;
    return m->strategy->is_blocked(x, y) ? kNoThing : 0;
}
void things_in_sector(const Map* m, int32_t sector, Numbers* found) {
    found->clear();
    const Sector* const s = find_sector(*m->strategy, sector);
    if (!s) return;
    found->set_count(s->things.count);
    std::copy(s->things.begin(), s->things.end(), found->begin());
}

void add_thing(Map* m, Thing* t) {
    ThingInfo& info = *t->info;
    if (ThingSector* const all = all_things(m)) {
        all->things->append(t);
        place(all, t, info.x, info.y);
    }
    if (info.z != 0) return;
    KnowledgeMap& cells = *m->strategy;
    port::virtual_call<void>(t, 78, &cells);
    if (cells.thing(info.x, info.y) == 0) {
        if (info.ground) {
            int32_t y = t->entrance_y(), x = t->entrance_x();
            cells.set_entrance(x, y, true);
            y = t->entrance_y();
            x = t->entrance_x();
            cells.set_thing(x, y, info.number);
            for_each_covered(info, info.direction & 7, [&](int32_t cx, int32_t cy) {
                cells.set_covered(cx, cy, true);
                cells.set_thing(cx, cy, info.number);
            });
        } else cells.set_thing(info.x, info.y, info.number);
    }
    if (belongs_to_sector(t)) enter_sector(cells, cells.sector(info.x, info.y), info.number);
}
void remove_thing(Map* m, Thing* t) {
    ThingInfo& info = *t->info;
    KnowledgeMap& cells = *m->strategy;
    const int32_t x = info.x, y = info.y;
    all_things(m)->things->remove(t);
    if (info.z != 0) return;
    if (info.ground) clear_covered(cells, info);
    else if (cells.thing(x, y) == info.number) cells.set_thing(x, y, 0);
    const int32_t door_x = t->entrance_x(), door_y = t->entrance_y();
    if (cells.thing(door_x, door_y) == info.number) cells.set_covered(door_x, door_y, false);
    if (as<Unit>(t)) leave_sector(cells, cells.sector(info.x, info.y), info.number);
}
void clear_place(Map* m, Thing* t) {
    const ThingInfo& info = *t->info;
    KnowledgeMap& cells = *m->strategy;
    all_things(m)->things->remove(t);
    if (cells.thing(info.x, info.y) != info.number) return;
    const int32_t x = info.x, y = info.y;
    if (info.ground) clear_covered(cells, info);
    cells.set_thing(x, y, 0);
}

namespace {
bool is_passable(Map* m, Thing* t, int32_t cell_x, int32_t cell_y, int32_t x, int32_t y) {
    const KnowledgeMap& cells = *m->strategy;
    if (cells.contains(cell_x, cell_y) && cells.is_blocked(cell_x, cell_y)) return false;
    const int32_t other = cells.thing(cell_x, cell_y);
    return other == 0 || collide(world(), t, other, x, y);
}
void leave_cells(KnowledgeMap& cells, Thing* t) {
    const ThingInfo& info = *t->info;
    if (cells.thing(info.x, info.y) == info.number) cells.set_thing(info.x, info.y, 0);
    if (!info.ground) return;
    const int32_t y = t->entrance_y(), x = t->entrance_x();
    cells.set_entrance(x, y, false);
    for_each_covered(info, info.direction & 7, [&](int32_t cx, int32_t cy) { cells.set_covered(cx, cy, false); });
}
void take_cells(KnowledgeMap& cells, Thing* t, int32_t x, int32_t y, uint8_t direction) {
    const ThingInfo& info = *t->info;
    cells.set_thing(x, y, info.number);
    if (!info.ground) return;
    int32_t door_x = 0, door_y = 0;
    if (const ContainerInfo* const c = as<ContainerInfo>(t->info.get())) {
        door_x = c->exit_x;
        door_y = c->exit_y;
    }
    cells.set_entrance(door_x + x, door_y + y, true);
    int32_t cx = 0, cy = 0;
    for (int32_t i = 0; info.ground->point(direction, i, cx, cy); ++i) {
        cells.set_covered(cx + x, cy + y, true);
        cells.set_thing(cx + x, cy + y, info.number);
    }
}
} // namespace
bool move_on_map(Map* m, Thing* t, int32_t x, int32_t y, uint8_t direction) {
    KnowledgeMap& cells = *m->strategy;
    const ThingInfo& info = *t->info;
    if (info.z == 0) {
        if (!is_passable(m, t, x, y, x, y)) return false;
        if (info.ground) {
            int32_t cx = 0, cy = 0;
            for (int32_t i = 0; info.ground->point(direction, i, cx, cy); ++i)
                if (!is_passable(m, t, cx + x, cy + y, x, y)) return false;
        }
        if (!move_in_sector(all_things(m), t, x, y)) return false;
        leave_cells(cells, t);
        take_cells(cells, t, x, y, direction);
    } else if (!move_in_sector(all_things(m), t, x, y)) return false;
    if (belongs_to_sector(t)) {
        const uint8_t from = cells.sector(info.x, info.y), to = cells.sector(x, y);
        if (from != to) {
            leave_sector(cells, from, info.number);
            enter_sector(cells, to, info.number);
        }
    }
    return true;
}

void create_cells(Map* m, int32_t width, int32_t height) {
    m->thing_sectors = 1;
    m->things = {base::allocate(4)};
    m->things.get()[0] = {guest::to_guest(make<ThingSector>())};
    std::memset(all_things(m)->reserved_3d, 0, sizeof(ThingSector::reserved_3d));
    m->strategy = {guest::to_guest(make<KnowledgeMap>())};
    m->strategy->create(width, height);
    m->finder->use(m->strategy.get());
}
void take_over_cells(Map* m, KnowledgeMap* cells) {
    KnowledgeMap& old = *m->strategy;
    const int32_t width = std::min(old.width, cells->width), height = std::min(old.height, cells->height);
    for (int32_t x = 0; x < width; ++x)
        for (int32_t y = 0; y < height; ++y) {
            old.set_sector(x, y, cells->sector(x, y)); // everything of the old cells except their sector
            cells->set_cell(x, y, old.cell(x, y));
        }
    base::destroy_object(&old);
    m->strategy = {guest::to_guest(cells)};
    m->finder->use(cells);
}
} // namespace hgn::logic
