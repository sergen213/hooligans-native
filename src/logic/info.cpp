#include "logic/info.h"
#include "logic/classes.h"
#include <algorithm>

namespace hgn::logic {
namespace {
constexpr uint8_t kNoDirection = 7;
constexpr int32_t kRoom = 20;                     // of a container

void begin(GameObject* o, Table t) {
    o->table = table(t);
    o->references = {};
}
void set_unit_defaults(UnitInfo* u) {
    u->status = 0x1001;
    u->consciousness = u->stamina = 1;
    u->loyalty = 0.75f;
    u->fear = u->carefulness = u->anger = u->boredom = u->beer = u->dope = u->flirt = 0;
    u->weapon = u->ammo = u->leader = 0;
    u->situation = Situation::LeftFoot;
}
void set_container_defaults(ContainerInfo* c) {
    initialize(c->contents);
    c->most = kRoom;
    c->exit_x = c->exit_y = 0;
}
void set_building_defaults(BuildingInfo* b) {
    b->money = 0;
    b->suit_chick = 5;
    b->building_kind = 8;
}
} // namespace

ThingInfo* construct(ThingInfo* t, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner) {
    begin(t, Table::ThingInfo);
    t->status = status::kAlive;
    t->x = x; t->y = y; t->z = z;
    t->direction = direction;
    t->health = 1;
    t->armour = 0;
    t->number = 0;
    t->owner = owner;
    t->picture = 0;
    t->step = 0;
    t->ground = {};
    t->action = {};
    t->building_kind = 0;
    return t;
}
UnitInfo* construct(UnitInfo* u, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner) {
    construct(static_cast<ThingInfo*>(u), x, y, z, direction, owner);
    u->table = table(Table::UnitInfo);
    set_unit_defaults(u);
    return u;
}
ContainerInfo* construct(ContainerInfo* c, int32_t x, int32_t y, int32_t z, uint8_t direction, int32_t owner) {
    construct(static_cast<ThingInfo*>(c), x, y, z, direction, owner);
    c->table = table(Table::ContainerInfo);
    set_container_defaults(c);
    return c;
}
ContainerInfo* construct(ContainerInfo* c) { return construct(c, 0, 0, 0, kNoDirection, 0); }
BuildingInfo* construct(BuildingInfo* b) {
    construct(static_cast<ContainerInfo*>(b));
    b->table = table(Table::BuildingInfo);
    set_building_defaults(b);
    return b;
}
PubInfo* construct(PubInfo* p) {
    construct(static_cast<BuildingInfo*>(p));
    p->table = table(Table::PubInfo);
    p->status |= status::kSuitChick;
    p->rats = p->ravers = p->hooligans = p->bikers = p->skins = p->bulches = 0;
    p->supporter_beer = 0;
    p->name = {};
    p->rename("bla");
    return p;
}

ThingInfo* make_thing_info() { return construct(allocate<ThingInfo>(), 0, 0, 0, kNoDirection, 0); }
UnitInfo* make_unit_info() { return construct(allocate<UnitInfo>(), 0, 0, 0, kNoDirection, 0); }
LeaderInfo* make_leader_info() {
    LeaderInfo* const l = allocate<LeaderInfo>();
    construct(static_cast<UnitInfo*>(l), 0, 0, 0, kNoDirection, 0);
    l->table = table(Table::LeaderInfo);
    std::ranges::fill(l->group, 0);
    l->group_id = l->group_size = l->dope_doses = 0;
    l->leadership = 0.5f;
    l->leader = l->number;
    l->name = {};
    l->rename("<name>");
    return l;
}
ContainerInfo* make_container_info() { return construct(allocate<ContainerInfo>()); }
ShackInfo* make_shack_info() {
    ShackInfo* const s = allocate<ShackInfo>();
    construct(static_cast<ContainerInfo*>(s));
    s->table = table(Table::ShackInfo);
    set_store_defaults(s);
    return s;
}
void set_store_defaults(ShackInfo* s) {
    s->weapon_grade = 2;
    s->weapon_count = 6;
    s->guns = 1;
    s->molotovs = 5;
    s->ammo = 13;
    s->dope = 35;
}

void release_parts(ThingInfo* t) {                // the pointers stay behind, but for that of the action
    base::destroy_object(t->ground.get());
    t->action = {};
}
void release_parts(LeaderInfo* l) {
    base::set_text(&l->name, nullptr);
    release_parts(static_cast<ThingInfo*>(l));
}
// Fault of the original: the ground map of a pub and its action are forgotten.
void release_parts(PubInfo* p) { base::set_text(&p->name, nullptr); }

void LeaderInfo::rename(const char* text) { base::set_text(&name, text); }
void PubInfo::rename(const char* text) { base::set_text(&name, text); }

void absolute_exit(const ContainerInfo* c, int32_t* x, int32_t* y) {
    *x = c->x + c->exit_x;
    *y = c->y + c->exit_y;
}
void remove_content(ContainerInfo* c, int32_t number) {
    const int32_t* const end = c->contents.end();
    const int32_t* const found = std::find(c->contents.begin(), c->contents.end(), number);
    if (found != end) c->contents.erase(int32_t(found - c->contents.begin()));
}

uint8_t* PubInfo::waiting(UnitKind kind) {
    switch (kind) {
    case UnitKind::Rat: return &rats;
    case UnitKind::Raver: return &ravers;
    case UnitKind::Hooligan: return &hooligans;
    case UnitKind::Biker: return &bikers;
    case UnitKind::Skin: return &skins;
    case UnitKind::Bulch: return &bulches;
    default: return nullptr;
    }
}
bool take_waiting(PubInfo* p, int32_t kind) {
    uint8_t* const n = p->waiting(UnitKind(kind));
    if (!n || *n == 0) return false;
    --*n;                                         // fault of the original: 255 should mean without end
    return true;
}
void add_waiting(PubInfo* p, int32_t kind) {
    uint8_t* const n = p->waiting(UnitKind(kind));
    if (n && *n < 10) ++*n;
}
uint8_t count_waiting(const PubInfo* p, int32_t kind) {
    const uint8_t* const n = const_cast<PubInfo*>(p)->waiting(UnitKind(kind));
    return n ? *n : uint8_t(0);
}

// ---- ground maps ----------------------------------------------------------------------------------------
bool GroundMap::point(int32_t direction, int32_t i, int32_t& at_x, int32_t& at_y) const {
    const Numbers& c = cells[direction];
    if (count(direction) < i + 1) return false;
    at_x = c[i * 2];
    at_y = c[i * 2 + 1];
    return true;
}
void GroundMap::add(int32_t direction, int32_t x, int32_t y) {
    cells[direction].append(x);
    cells[direction].append(y);
}
GroundMap* construct(GroundMap* g) {              // a thing always covers its own cell
    begin(g, Table::GroundMap);
    for (Numbers& c : g->cells) initialize(c);
    g->reserved_e8 = 0;
    for (int32_t d = 0; d < 8; ++d) g->add(d, 0, 0);
    return g;
}
GroundMap* make_ground_map() { return construct(allocate<GroundMap>()); }

void ThingInfo::add_wall(int32_t wall_x, int32_t wall_y, bool add) {
    const int32_t dx = wall_x - x, dy = wall_y - y;
    if (add) {
        if (!ground) {
            ground = {guest::to_guest(make_ground_map())};
            ground->add(direction, 0, 0);         // once more, as the original does
        }
        const Numbers& c = ground->cells[direction];
        for (int32_t i = 0; i < ground->count(direction); ++i)
            if (c[i * 2] == dx && c[i * 2 + 1] == dy) return;
        ground->add(direction, dx, dy);
    } else if (ground) {
        Numbers& c = ground->cells[direction];
        for (int32_t i = 0; i < c.count / 2;) {
            if (c[i * 2] == dx && c[i * 2 + 1] == dy) c.remove(i * 2, 2, 4);
            else ++i;
        }
    }
}
} // namespace hgn::logic
