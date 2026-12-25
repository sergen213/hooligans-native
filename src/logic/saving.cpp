// Members with a format of their own in saved games. The functions sit in the virtual tables; the properties of record_bindings.cpp call them.
#include "base/list.h"
#include "base/registry.h"
#include "base/stream.h"
#include "logic/bind.h"
#include "logic/characters.h"
#include "logic/record.h"
#include "logic/ways.h"

namespace hgn::logic {
std::span<const port::Binding> saving_bindings();
namespace {
using Stream = base::XIIIStream;

bool load_number(Stream* s, void* value) { return s->read_integer(value); }
bool load_single(Stream* s, float* value) {
    *value = 0;
    return s->read(value, 4);
}
bool save_single(Stream* s, float value) {
    const port::Temporary<float> copy;
    *copy = value;
    return s->write(&*copy, 4);
}
bool load_byte(Stream* s, uint8_t* value) { return s->read(value, 1); }
int32_t load_count(Stream* s, bool* good) {
    const port::Temporary<int32_t> count;
    *good = load_number(s, &*count);
    return *count;
}
bool save_items(Stream* s, const int32_t* items, int32_t count) {
    for (int32_t i = 0; i < count; ++i)
        if (!s->write_integer(uint32_t(items[i]))) return false;
    return true;
}
bool load_items(Stream* s, int32_t* items, int32_t count) {
    for (int32_t i = 0; i < count; ++i)
        if (!load_number(s, items + i)) return false;
    return true;
}
bool save_numbers(const Numbers& n, Stream* s) { return s->write_integer(uint32_t(n.count)) && save_items(s, n.begin(), n.count); }
bool load_numbers(Numbers& n, Stream* s) {
    bool good;
    const int32_t count = load_count(s, &good);
    if (!good) return false;
    n.set_count(count);
    return load_items(s, n.begin(), count);
}
base::XIIIObject* load_part(Stream* s) { return base::load_object(base::kLogic, s, nullptr); }
bool save_part(Stream* s, GameObject* o) { return base::save_object(base::kLogic, o, s, 0); }

// ---- units ----------------------------------------------------------------------------------------------
bool load_brain(Brain* b, Stream* s) {
    if (!load_byte(s, &b->wait) || !load_numbers(b->unused, s) || !load_numbers(b->in_sight, s) || !load_single(s, &b->reserved_3d) || !load_byte(s, &b->notice_count)) return false;
    for (int32_t i = 0; i < b->notice_count; ++i) {
        Notice& n = b->notices.get()[i];
        if (!load_single(s, &n.strength) || !load_number(s, &n.what) || !load_number(s, &n.thing)) return false;
    }
    return true;
}
bool save_brain(const Brain* b, Stream* s) {
    if (!s->write_byte(b->wait) || !save_numbers(b->unused, s) || !save_numbers(b->in_sight, s) || !save_single(s, b->reserved_3d) || !s->write_byte(b->notice_count)) return false;
    for (int32_t i = 0; i < b->notice_count; ++i) {
        const Notice& n = b->notices.get()[i];
        if (!save_single(s, n.strength) || !s->write_integer(uint32_t(n.what)) || !s->write_integer(uint32_t(n.thing))) return false;
    }
    return true;
}
bool load_brain_of(Unit* u, Stream* s) { return load_brain(&u->brain, s); }
bool save_brain_of(const Unit* u, Stream* s) { return save_brain(&u->brain, s); }
bool load_already_there(Unit* u, Stream* s) {
    s->read_bool(&u->already_there);
    return true;
}
bool save_already_there(const Unit* u, Stream* s) {
    s->write_byte(u->already_there);
    return true;
}
bool load_plan_of(Unit* u, Stream* s) { return port::virtual_call<bool>(&u->plan, 32, s); }
bool save_plan_of(Unit* u, Stream* s) { return port::virtual_call<bool>(&u->plan, 33, s); }
template <float (Unit::*Map)[8]> bool load_directions(Unit* u, Stream* s) {
    for (float& v : u->*Map)
        if (!load_single(s, &v)) return false;
    return true;
}
template <float (Unit::*Map)[8]> bool save_directions(const Unit* u, Stream* s) {
    for (const float v : u->*Map)
        if (!save_single(s, v)) return false;
    return true;
}
// Values behind a label, which older files do not have.
bool load_flirt(Chick* u, Stream* s) {
    if (read_label(s, "flirt:")) load_number(s, &u->clothes), load_number(s, &u->flirts), load_number(s, &u->most_flirts);
    return true;
}
bool save_flirt(const Chick* u, Stream* s) {
    write_label(s, "flirt:");
    for (const int32_t v : {u->clothes, u->flirts, u->most_flirts}) s->write_integer(uint32_t(v));
    return true;
}
bool load_job(Suit* u, Stream* s) {
    if (read_label(s, "data:")) load_number(s, &u->hangout), load_byte(s, &u->job);
    return true;
}
bool save_job(const Suit* u, Stream* s) {
    write_label(s, "data:");
    s->write_integer(uint32_t(u->hangout));
    s->write_byte(u->job);
    return true;
}
bool load_employer(Suit* u, Stream* s) {
    if (read_label(s, "last:")) load_number(s, &u->employer);
    return true;
}
bool save_employer(const Suit* u, Stream* s) {
    write_label(s, "last:");
    s->write_integer(uint32_t(u->employer));
    return true;
}
bool load_attackers(ShopOwner* u, Stream* s) {
    if (read_label(s, "att:")) load_numbers(u->attackers, s);
    return true;
}
bool save_attackers(const ShopOwner* u, Stream* s) {
    write_label(s, "att:");
    save_numbers(u->attackers, s);
    return true;
}

// ---- plans ----------------------------------------------------------------------------------------------
// The next plan and the first sub-plan come with all that hang on them.
bool load_plan(Stream* s, Ptr<Plan>& place, Plan* parent) {
    const port::Temporary<bool> exists;
    if (!s->read_bool(&*exists)) return false;
    if (!*exists) {
        place = {};
        return true;
    }
    auto* const p = static_cast<Plan*>(load_part(s));
    place = {guest::to_guest(p)};
    if (!p) return false;
    p->parent = {guest::to_guest(parent)};
    if (p->next) set_parent(p->next.get(), parent);
    return true;
}
bool save_plan(Stream* s, Plan* p) { return p ? s->write_byte(1) && save_part(s, p) : s->write_byte(0); }
bool load_next(Plan* p, Stream* s) { return load_plan(s, p->next, p->parent.get()); }
bool save_next(const Plan* p, Stream* s) { return save_plan(s, p->next.get()); }
bool load_child(Plan* p, Stream* s) { return load_plan(s, p->child, p); }
bool save_child(const Plan* p, Stream* s) { return save_plan(s, p->child.get()); }
bool load_down(PlanBaricade* p, Stream* s) {
    if (read_label(s, "down:", 16)) s->read_bool(&p->down);
    return true;
}
bool save_down(const PlanBaricade* p, Stream* s) {
    write_label(s, "down:");
    s->write_byte(p->down);
    return true;
}

// ---- records of things ----------------------------------------------------------------------------------
bool load_action(ThingInfo* i, Stream* s) {       // after_loading() turns the number into the move
    const port::Temporary<uint32_t> number;
    if (!load_number(s, &*number)) return false;
    i->action.value = *number;
    return true;
}
bool save_action(const ThingInfo* i, Stream* s) { return s->write_integer(uint32_t(move_number(i->action.get()))); }
bool load_contents(ContainerInfo* c, Stream* s) { return load_numbers(c->contents, s); }
bool save_contents(const ContainerInfo* c, Stream* s) { return save_numbers(c->contents, s); }
bool load_suit_chick(BuildingInfo* b, Stream* s) {
    if (read_label(s, "suit:")) load_number(s, &b->suit_chick);
    return true;
}
bool save_suit_chick(const BuildingInfo* b, Stream* s) {
    write_label(s, "suit:");
    s->write_integer(uint32_t(b->suit_chick));
    return true;
}
bool load_group(LeaderInfo* l, Stream* s) { return load_byte(s, &l->group_size) && load_items(s, l->group, l->group_size); }
bool save_group(const LeaderInfo* l, Stream* s) { return s->write_byte(l->group_size) && save_items(s, l->group, l->group_size); }
bool load_ground(GroundMap* g, Stream* s) {
    for (Numbers& cells : g->cells)
        if (!load_numbers(cells, s)) return false;
    return true;
}
bool save_ground(const GroundMap* g, Stream* s) {
    for (const Numbers& cells : g->cells)
        if (!save_numbers(cells, s)) return false;
    return true;
}

// ---- players --------------------------------------------------------------------------------------------
bool load_params(Player* p, Stream* s) {
    if (!read_label(s, "params:")) return true;
    bool good;
    const int32_t count = load_count(s, &good);
    p->params->set_count(int32_t(Param::Count));
    for (int32_t i = 0; i < count; ++i) load_number(s, p->params->begin() + i);
    return true;
}
bool save_params(const Player* p, Stream* s) {
    write_label(s, "params:");
    save_numbers(*p->params, s);
    return true;
}
bool load_selection(Player* p, Stream* s) { return load_numbers(*p->selection, s); }
bool save_selection(const Player* p, Stream* s) { return save_numbers(*p->selection, s); }

// ---- the map --------------------------------------------------------------------------------------------
Sectors* loading_sectors() { return guest::ptr<Sectors>(guest::ref<addr>(port::place(kLogicWays.name, kLogicWays.sectors))); }
bool load_cells(KnowledgeMap* m, Stream* s) {
    if (!load_number(s, &m->width) || !load_number(s, &m->height)) return false;
    const int32_t bytes = m->width * m->height * int32_t(sizeof(uint32_t));
    m->cells = {base::allocate(uint32_t(bytes))};
    return m->cells && (bytes <= 0 || s->read(m->cells.get(), uint32_t(bytes)));
}
bool save_cells(const KnowledgeMap* m, Stream* s) {
    if (!s->write_integer(uint32_t(m->width)) || !s->write_integer(uint32_t(m->height))) return false;
    const int32_t bytes = m->width * m->height * int32_t(sizeof(uint32_t));
    return bytes <= 0 || s->write(m->cells.get(), uint32_t(bytes));
}
template <class T, auto Member> bool load_object_member(T* o, Stream* s) {
    (o->*Member).value = guest::to_guest(load_part(s));
    return true;
}
template <class T, auto Member> bool save_object_member(T* o, Stream* s) { return save_part(s, reinterpret_cast<GameObject*>((o->*Member).get())); }
template <Ptr<Sector> SectorBorder::*Side> bool load_side(SectorBorder* b, Stream* s) {
    if (!loading_sectors()) return false;
    const port::Temporary<int32_t> id;
    if (!load_number(s, &*id)) return false;
    b->*Side = {guest::to_guest(loading_sectors()->sector(*id))};
    return true;
}
template <Ptr<Sector> SectorBorder::*Side> bool save_side(const SectorBorder* b, Stream* s) {
    if (!loading_sectors()) return false;
    const Sector* const side = (b->*Side).get();
    return s->write_integer(side ? side->id : UINT32_MAX);
}
bool load_open(SectorBorder* b, Stream* s) {
    if (!loading_sectors()) return false;
    if (read_label(s, "pas:", 20)) load_byte(s, &b->open);
    return true;
}
bool save_open(const SectorBorder* b, Stream* s) {
    if (!loading_sectors()) return false;
    write_label(s, "pas:");
    s->write_byte(b->open);
    return true;
}
bool load_border_id(SectorBorder* b, Stream* s) {
    if (!loading_sectors()) return false;
    if (read_label(s, "fid:", 20)) load_number(s, &b->id);
    return true;
}
bool save_border_id(SectorBorder* b, Stream* s) {
    if (!loading_sectors()) return false;
    if (b->id == -1) b->id = loading_sectors()->index_of(b);
    write_label(s, "fid:");
    s->write_integer(uint32_t(b->id));
    return true;
}
constexpr uint32_t kNoBorders = UINT32_MAX;
bool load_borders(Sector* sector, Stream* s) {
    const port::Temporary<uint32_t> value;
    if (!load_number(s, &*value)) return false;
    sector->borders = {};
    if (*value == kNoBorders) return true;
    const int32_t count = int32_t(*value);
    sector->borders = {guest::to_guest(base::construct_list(base::kLogic, allocate<base::List>()))};
    for (int32_t i = 0; i < count; ++i) {
        if (!load_number(s, &*value)) return false;
        base::DataNode* const n = base::construct_data_node(base::kLogic, allocate<base::DataNode>());
        n->data = *value;                         // the number, until all borders exist
        sector->borders->append(n);
    }
    return true;
}
bool save_borders(const Sector* sector, Stream* s) {
    if (!sector->borders) return s->write_integer(kNoBorders);
    const int32_t count = sector->borders->count;
    if (!s->write_integer(uint32_t(count))) return false;
    const Sectors* const all = guest::ptr<Sectors>(guest::ref<addr>(port::place(kLogicWays.name, kLogicWays.sectors + 4)));
    for (int32_t i = 0; i < count; ++i)
        if (!s->write_integer(uint32_t(all->index_of(sector->border(i))))) return false;
    return true;
}
bool skip_old_objects(Sector*, Stream* s) {       // early versions stored a list here
    const port::Temporary<Ptr<char>> name;
    const int32_t start = s->tell();
    const uint32_t version = reinterpret_cast<StreamHead*>(s)->version;
    s->read_header();
    s->read_text(&*name);
    s->set_version(version);
    s->seek(start);
    if (*name && std::string_view(name->get()).starts_with("XIIIObjects")) base::destroy_object(load_part(s)); // the name is never given back
    return true;
}
bool connect_sectors(Sectors* all, Stream*) {     // after loading: numbers become borders
    for (int32_t i = 0; i < all->sectors->size(); ++i) {
        Sector* const sector = (*all->sectors)[i];
        if (!sector) continue;
        for (int32_t k = 0; k < all->borders->size(); ++k)
            if (SectorBorder* const b = (*all->borders)[k]) sector->connect(k, b);
    }
    return true;
}
bool load_nothing(void*, Stream*) { return true; } // the original looks at a piece of the file of thing 359 and goes back
bool after_loading_unit(Unit* u, Stream*) {
    after_loading_mission(u);
    return true;
}

constexpr port::Binding kTable[] = {
    at<&load_brain>(0x10063cc0, "Brain::load"), at<&save_brain>(0x10063b80, "Brain::save"), at<&load_brain_of>(0x1000b2e0, "Unit::load_brain"), at<&save_brain_of>(0x1000b300, "Unit::save_brain"),
    at<&load_already_there>(0x1000b2c0, "Unit::load_already_there"), at<&save_already_there>(0x1000b2a0, "Unit::save_already_there"),
    at<&load_plan_of>(0x1000b320, "Unit::load_plan"), at<&save_plan_of>(0x1000b340, "Unit::save_plan"),
    at<&load_directions<&Unit::avoid>>(0x1000b360, "Unit::load_avoid"), at<&save_directions<&Unit::avoid>>(0x1000b3a0, "Unit::save_avoid"),
    at<&load_directions<&Unit::open>>(0x1000b3e0, "Unit::load_open"), at<&save_directions<&Unit::open>>(0x1000b420, "Unit::save_open"),
    at<&load_flirt>(0x100130d0, "Chick::load_flirt"), at<&save_flirt>(0x10013170, "Chick::save_flirt"), at<&load_attackers>(0x10016460, "ShopOwner::load_attackers"),
    at<&save_attackers>(0x10016530, "ShopOwner::save_attackers"), at<&load_job>(0x10017020, "Suit::load_job"), at<&save_job>(0x100170b0, "Suit::save_job"),
    at<&load_employer>(0x10017140, "Suit::load_employer"), at<&save_employer>(0x100171c0, "Suit::save_employer"),
    at<&load_next>(0x10020210, "Plan::load_next"), at<&save_next>(0x10020290, "Plan::save_next"), at<&load_child>(0x100202e0, "Plan::load_child"), at<&save_child>(0x10020360, "Plan::save_child"),
    at<&load_down>(0x10022b00, "PlanBaricade::load_down"), at<&save_down>(0x10022b80, "PlanBaricade::save_down"),
    at<&load_action>(0x1005cb50, "ThingInfo::load_action"), at<&save_action>(0x1005cb30, "ThingInfo::save_action"), at<&load_contents>(0x10058fb0, "ContainerInfo::load_contents"),
    at<&save_contents>(0x10059030, "ContainerInfo::save_contents"), at<&load_suit_chick>(0x10059320, "BuildingInfo::load_suit_chick"), at<&save_suit_chick>(0x100592a0, "BuildingInfo::save_suit_chick"),
    at<&load_group>(0x10059930, "LeaderInfo::load_group"), at<&save_group>(0x100598c0, "LeaderInfo::save_group"), at<&load_ground>(0x1005d320, "GroundMap::load"), at<&save_ground>(0x1005d3a0, "GroundMap::save"),
    at<&load_params>(0x1002c550, "Player::load_params"), at<&save_params>(0x1002c610, "Player::save_params"), at<&load_selection>(0x1002c6b0, "Player::load_selection"),
    at<&save_selection>(0x1002c730, "Player::save_selection"),
    at<&load_cells>(0x10065f00, "KnowledgeMap::load_cells"), at<&save_cells>(0x10065f80, "KnowledgeMap::save_cells"),
    at<&load_object_member<KnowledgeMap, &KnowledgeMap::sectors>>(0x10065fe0, "KnowledgeMap::load_sectors"), at<&save_object_member<KnowledgeMap, &KnowledgeMap::sectors>>(0x10066000, "KnowledgeMap::save_sectors"),
    at<&load_object_member<Sectors, &Sectors::sectors>>(0x100654c0, "Sectors::load_sectors"), at<&save_object_member<Sectors, &Sectors::sectors>>(0x100654e0, "Sectors::save_sectors"),
    at<&load_object_member<Sectors, &Sectors::borders>>(0x10065500, "Sectors::load_borders"), at<&save_object_member<Sectors, &Sectors::borders>>(0x10065520, "Sectors::save_borders"),
    at<&load_object_member<Sectors, &Sectors::vertices>>(0x10065540, "Sectors::load_vertices"), at<&save_object_member<Sectors, &Sectors::vertices>>(0x10065560, "Sectors::save_vertices"),
    at<&load_side<&SectorBorder::left>>(0x10064950, "SectorBorder::load_left"), at<&save_side<&SectorBorder::left>>(0x10064920, "SectorBorder::save_left"),
    at<&load_side<&SectorBorder::right>>(0x10064c20, "SectorBorder::load_right"), at<&save_side<&SectorBorder::right>>(0x10064bf0, "SectorBorder::save_right"),
    at<&load_open>(0x10064a30, "SectorBorder::load_open"), at<&save_open>(0x100649a0, "SectorBorder::save_open"), at<&load_border_id>(0x10064b60, "SectorBorder::load_id"),
    at<&save_border_id>(0x10064ac0, "SectorBorder::save_id"), at<&load_borders>(0x10065070, "Sector::load_borders"), at<&save_borders>(0x10064fe0, "Sector::save_borders"),
    at<&skip_old_objects>(0x10065170, "Sector::skip_old_objects"), at<&connect_sectors>(0x10065b30, "Sectors::after_loading"),
    at<&load_nothing>(0x10026360, "Thing::loaded"), at<&load_nothing>(0x10004a80, "Building::loaded"), at<&after_loading_unit>(0x10010fe0, "Unit::loaded"), at<&after_loading_unit>(0x1001fc40, "TrainConductor::loaded"),
};
} // namespace
std::span<const port::Binding> saving_bindings() { return kTable; }
} // namespace hgn::logic
