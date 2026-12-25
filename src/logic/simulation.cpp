// The simulation from the start of a mission to its end: one step after the other.
#include "logic/simulation.h"
#include "base/debug.h"
#include "base/stream.h"
#include "logic/create.h"
#include "logic/info.h"
#include "logic/moves.h"
#include "logic/objects.h"
#include "logic/record.h"
#include "logic/things.h"
#include "logic/weapons.h"
#include "logic/world.h"
#include <algorithm>
#include <string_view>

namespace hgn::logic {
namespace {
constexpr int32_t kPolicePlayer = 3;
constexpr int32_t kSight = 20;                    // cells
constexpr uint32_t kThinkEvery = 12;              // steps; not all units in the same one

template <class T> Ptr<T> pointer(T* p) { return {guest::to_guest(p)}; }
constexpr port::Original<void(Logic*)> run_due_events{"logix", 0x10055590};

void make_moves() {
    make_thing_moves();
    make_unit_moves();
    make_building_moves();
    make_car_moves();
}
void make_rules(Logic* l) {
    l->weapons = pointer(construct(allocate<WeaponTable>()));
    l->prices = pointer(construct(allocate<PriceList>()));
    fill(l->prices.get(), "config.txt");
}
template <class F> void for_each_event(const Logic* l, F f) {
    for (const Ptr<EventItem>& first : l->soon)
        for (EventItem* e = first.get(); e; e = e->next.get()) f(e);
    for (EventItem* e = l->later.get(); e; e = e->next.get()) f(e);
}
} // namespace

bool start(Logic* l) {
    l->later = {};
    l->players = make_objects<Player>(true);
    l->things = make_objects<Thing>(true);
    l->propagators = make_objects<GameObject>(false);
    l->listeners = pointer(base::construct_xiii_list(base::kLogic, allocate<NodeList>()));
    l->weapons = pointer(construct(allocate<WeaponTable>()));
    l->running = true;
    l->thing_count = 0;
    l->time = 0;
    l->prices = pointer(construct(allocate<PriceList>()));
    fill(l->prices.get(), "config.txt");
    l->map = pointer(make<Map>());
    use_world(l->map.get(), l);
    add_player(l, kPolicePlayer);
    make_moves();
    return true;
}
void clear(Logic* l) {
    l->running = false;
    l->time = 0;
    base::destroy_object(l->players.get());
    base::destroy_object(l->things.get());
    base::destroy_object(l->propagators.get());
    while (base::XIIINode* const first = l->listeners->first.get()) l->listeners->remove(first); // they belong to others
    base::destroy_object(l->listeners.get());
    const auto end_events = [](Ptr<EventItem>& e) {
        if (e) port::virtual_call<void>(e.get(), 2, 1);
        e = {};
    };
    for (Ptr<EventItem>& e : l->soon) end_events(e);
    end_events(l->later);
    if (l->prices) port::virtual_call<void>(l->prices.get(), 0, 1);
    l->prices = {};
    base::destroy_object(l->map.get());
    l->map = {};
    end(l->weapons.get());
    guest::free(l->weapons.value);                // the pointer stays behind
}
bool after_loading(Logic* l, void*) {
    use_world(l->map.get(), l);
    set_world(l);
    make_rules(l);
    make_moves();
    Player* const police = l->players->size() > kPolicePlayer ? (*l->players)[kPolicePlayer] : nullptr;
    if (!as<PolicePlayer>(police)) {              // files of early versions
        PolicePlayer* const better = make_police_player();
        copy(better, police);
        base::destroy_object(police);
        l->players->begin()[kPolicePlayer] = pointer(static_cast<Player*>(better));
    }
    for (int32_t i = 1; i < l->things->size(); ++i) {
        Thing* const t = (*l->things)[i];
        if (!t) continue;
        t->info->number = i;
        base::XIIINode::Own::set_id(t, i);
        if (const Fence* const f = t->layer() < 5 ? as<Fence>(t) : nullptr; t->layer() < 5 && (!f || f->info->status & status::kAlive)) add_thing(l->map.get(), t);
        const int32_t owner = t->owner();
        if (Unit* const u = owner > 0 ? as<Unit>(t) : nullptr) {
            const auto count = [&](bool joins) { port::virtual_call<void>(l->player(owner), 58, uint32_t(joins), u); };
            count(true);
            if (!(u->info->status & status::kAlive) || u->info->status & status::kOutOfPlay) count(false); // only its place as a leader counts
        }
        if (Cup* const cup = as<Cup>(t)) l->cup = pointer(static_cast<Thing*>(cup));
    }
    for (int32_t i = 1; i < l->things->size(); ++i)
        if (Thing* const t = (*l->things)[i]) port::virtual_call<void>(t, 56);
    for_each_event(l, [](EventItem* e) { port::virtual_call<void>(e, 36); });
    return true;
}

void forget_sight(Brain* b) {
    b->in_sight.clear();
    b->reserved_3d = 0;
    b->unused.clear();
}
namespace {
void look(Logic* l, Unit* u, Numbers& near) {
    Brain& b = u->brain;
    forget_sight(&b);
    if (u->container()) {                         // it sees only those who are inside as well
        for (int32_t i = 0; i < u->container()->people->count; ++i) b.in_sight.append(occupant_number(u->container(), i));
    } else {
        things_around(l->map.get(), u, kSight, 0, &near);
        for (int32_t i = 0; i < near.count; ++i) b.in_sight.append(near[i]);
    }
    port::virtual_call<void>(&b, 1);
}
void spread(Logic* l) {
    for (int32_t i = 0; i < l->propagators->size();) {
        GameObject* const p = (*l->propagators)[i];
        if (port::virtual_call<bool>(p, 27, l)) {
            ++i;
            continue;
        }
        if (Fire* const f = as<Fire>(p)) mark_fire(f, l->map.get(), false);
        base::destroy_object((*l->propagators)[i]);
        l->propagators->items.remove(i, 1, 4);
    }
}
} // namespace
bool step(Logic* l) {
    if (!l->running) return true; // the original says so when the mission is over, too
    run_due_events(l);
    {
        NumberList near;
        for (int32_t i = 1; i < l->things->size(); ++i) {
            Thing* const t = (*l->things)[i];
            if (!t) continue;
            if ((l->time + uint32_t(i)) % kThinkEvery == 0)
                if (Unit* const u = as<Unit>(t); u && u->info->status & status::kAlive) look(l, u, near);
            port::virtual_call<void>(t, 57);
        }
        spread(l);
        ++l->time;
    }
    return true;
}

// ---- the object -----------------------------------------------------------------------------------------
template <> Logic* construct_thing(Logic* l) {
    static constexpr const char* kUnitPictures[] = {"not_used", "UnitRat", "UnitRaver", "UnitSupporter", "UnitSuit", "UnitPolice", "UnitRiotsquad", "UnitBiker", "UnitSkin", "UnitBulch", "UnitLeader",
        "UnitChick", "UnitHooligan", "Innocent1", "Innocent2", "Innocent3"};
    constexpr int32_t kBytes = sizeof(base::Text), kStep = 16, kBestWeapons = 3;
    base::construct_xiii_object(base::kLogic, l);
    l->names = {};
    l->names.destroy = port::place("logix", 0x1005e8e0);
    l->names.compare = port::place("logix", 0x1005e940);
    l->names.step = kStep;
    initialize(l->checkmarks);
    l->table = table(Table::Logic);
    l->map = {};
    l->running = false;
    l->time = 0;
    std::ranges::fill(l->soon, Ptr<EventItem>{});
    l->later = {};
    l->listeners = {};
    l->cup = {};
    l->with_goals = true;
    guest::ref<int32_t>(port::place("logix", 0x100b9e6c)) = kBestWeapons; // what shops sell, see WeaponShop::tech
    for (const char* const name : kUnitPictures) {
        const port::Temporary<base::Text> text;
        text->construct();
        text->assign(name);
        if (l->names.resize(l->names.count + 1, kBytes)) reinterpret_cast<base::Text*>(l->names.data.get())[l->names.count - 1].assign(*text);
        text->clear();
    }
    l->weapons = {};
    return l;
}

// ---- file -----------------------------------------------------------------------------------------------
namespace {
base::Text* names(const Logic* l) { return reinterpret_cast<base::Text*>(l->names.data.get()); }
// A byte in front of each object says whether there is one.
template <class T> bool save_optional(base::XIIIStream* s, const Ptr<T>& object) {
    return s->write_byte(object ? 1 : 0) && (!object || base::save_object(base::kLogic, object.get(), s, 0));
}
} // namespace
bool save_names(Logic* l, base::XIIIStream* s) {
    if (!s->write_integer(uint32_t(l->names.count))) return false;
    for (int32_t i = 0; i < l->names.count; ++i)
        if (!s->write_text(names(l)[i])) return false;
    return true;
}
namespace {
struct Buffer { char text[256]; };
// Early files have the classes of the computer players in front of the names, which nobody knows any more. Returns where the names begin.
int32_t find_names(base::XIIIStream* s) {
    constexpr int32_t kBlock = 240, kOverlap = 248, kLengths = 8;
    constexpr std::string_view kFirstName = "not_used";
    const port::Temporary<Buffer> b;
    int32_t at = s->tell();
    s->read_chars(b->text, kOverlap);
    for (int32_t i = 0;;) {
        while (b->text[i] != 'n' && i < kBlock) ++i;
        if (i >= kBlock) {
            at += kBlock;
            s->seek(at);
            s->read_chars(b->text, kOverlap);
            i = 0;
        } else if (begins_with({b->text + i, kFirstName.size()}, kFirstName)) {
            at += i - kLengths;
            s->seek(at);
            s->read_chars(b->text, 20);
            return at;
        } else ++i;
    }
}
} // namespace
bool load_names(Logic* l, base::XIIIStream* s) {
    const int32_t start = s->tell();
    int32_t first = start;
    {
        const port::Temporary<Buffer> unused;
        const port::Temporary<uint32_t> mark;
        const port::Temporary<Ptr<char>> name;
        s->read_chars(unused->text, 50);
        s->seek(start);
        s->read_bool(reinterpret_cast<bool*>(&*mark));
        s->read_header();
        s->read_text(&*name);
        if (*name && begins_with(name->get(), "HLPoliceBot")) first = find_names(s); // the text is never given back
        s->seek(first);
    }
    const port::Temporary<int32_t> count;
    if (!s->read_integer(&*count)) return false;
    l->names.reserve(*count, sizeof(base::Text));
    for (int32_t i = 0; i < *count; ++i)
        if (!s->read_text(&names(l)[i])) return false;
    return true;
}
bool save_propagators(Logic* l, base::XIIIStream* s) {
    if (!s->write_integer(uint32_t(l->propagators->size()))) return false;
    for (int32_t i = 0; i < l->propagators->size(); ++i)
        if (!save_optional(s, l->propagators->begin()[i])) return false;
    return true;
}
bool load_propagators(Logic* l, base::XIIIStream* s) {
    const port::Temporary<int32_t> count;
    if (!s->read_integer(&*count)) return true;
    l->propagators = make_objects<GameObject>(false);
    l->propagators->items.reserve(*count, 4);
    const port::Temporary<uint32_t> exists;
    for (int32_t i = 0; i < *count; ++i) {
        if (!s->read_bool(reinterpret_cast<bool*>(&*exists))) return false;
        if (!*exists) continue;
        l->propagators->begin()[i] = pointer(static_cast<GameObject*>(base::load_object(base::kLogic, s, nullptr)));
        if (!l->propagators->begin()[i]) return false;
    }
    return true;
}
bool save_checkmarks(Logic* l, base::XIIIStream* s) {
    write_label(s, "vinkjes:");
    s->write_integer(uint32_t(l->checkmarks.count));
    for (int32_t i = 0; i < l->checkmarks.count; ++i) s->write_integer(uint32_t(l->checkmarks[i]));
    return true;
}
bool load_checkmarks(Logic* l, base::XIIIStream* s) {
    if (!read_label(s, "vinkjes:")) return true;
    const port::Temporary<int32_t> count;
    s->read_integer(&*count);
    l->checkmarks.set_count(*count);
    for (int32_t i = 0; i < *count; ++i) s->read_integer(&l->checkmarks[i]);
    return true;
}
bool save_soon(Logic* l, base::XIIIStream* s) {
    if (!s->write_integer(Logic::kSoon)) return false;
    return std::ranges::all_of(l->soon, [&](const Ptr<EventItem>& e) { return save_optional(s, e); });
}
bool load_soon(Logic* l, base::XIIIStream* s) {
    const port::Temporary<int32_t> count;
    if (!s->read_integer(&*count)) return false;
    if (*count != int32_t(Logic::kSoon)) base::debug("CLogic::LoadPlan : LogicPlanSize not same as loaded game\n");
    const port::Temporary<uint32_t> exists;
    for (int32_t i = 0; i < *count; ++i) {
        if (!s->read_bool(reinterpret_cast<bool*>(&*exists))) return false;
        if (*exists) l->soon[uint32_t(i) % Logic::kSoon] = pointer(static_cast<EventItem*>(static_cast<GameObject*>(base::load_object(base::kLogic, s, nullptr))));
    }
    return true;
}
bool save_map(Map* m, base::XIIIStream* s) {
    if (!s->write_integer(uint32_t(m->thing_sectors))) return false;
    for (int32_t i = 0; i < m->thing_sectors; ++i)
        if (!base::save_object(base::kLogic, m->things.get()[i].get(), s, 0)) return false;
    return true;
}
bool load_map(Map* m, base::XIIIStream* s) {
    if (!s->read_integer(&m->thing_sectors)) return false;
    m->things = {base::allocate(uint32_t(m->thing_sectors) * sizeof(Ptr<ThingSector>))};
    for (int32_t i = 0; i < m->thing_sectors; ++i) {
        m->things.get()[i] = pointer(static_cast<ThingSector*>(static_cast<GameObject*>(base::load_object(base::kLogic, s, nullptr))));
        if (!m->things.get()[i]) return false;
    }
    return true;
}
void release(Map* m) {
    for (int32_t i = m->thing_sectors - 1; i >= 0; --i)
        if (ThingSector* const s = m->things.get()[i].get()) s->delete_this();
    guest::free(m->things.value);
    if (m->finder) port::virtual_call<void>(m->finder.get(), 0, 1);
    base::destroy_object(m->strategy.get());
}

// ---- the exported interface -----------------------------------------------------------------------------
bool save_world(base::XIIIStream* s) { return base::save_object(base::kLogic, world(), s, 0); }
bool load_world(base::XIIIStream* s) {
    NodeList* const listeners = move_listeners(world());
    base::destroy_object(world());
    Logic* const l = static_cast<Logic*>(static_cast<GameObject*>(base::load_object(base::kLogic, s, nullptr)));
    set_world(l);
    if (!l) return false;
    announce_everything(l, listeners);
    return true;
}
bool begin_world() {
    if (world()) clear(world());
    else set_world(make<Logic>());
    return start(world());
}
bool end_world() {
    if (!world()) return true;
    base::destroy_object(world());
    set_world(nullptr);
    return true;
}
bool compute() {
    const auto now = [] { return guest::call(guest::ref<addr>(port::place("logix", 0x100c623c)), {}); }; // the clock of the program
    const uint32_t before = now();
    const bool running = step(world());
    guest::ref<uint32_t>(port::place("logix", 0x100c418c)) = now() - before; // how long it took
    return running;
}
} // namespace hgn::logic
