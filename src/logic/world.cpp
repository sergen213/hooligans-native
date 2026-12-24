#include "logic/world.h"
#include "logic/map.h"
#include <bit>
#include "logic/classes.h"
#include "logic/units.h"

namespace hgn::logic {
namespace {
constexpr port::Original<void(Baricade*, int32_t)> connect_baricade{"logix", 0x10026b90};
constexpr port::Original<void(Fence*, int32_t)> connect_fence{"logix", 0x10027d20};
constexpr port::Original<GameObject*(void*)> construct_traffic{"logix", 0x1001a950};
constexpr port::Original<NodeList*(void*)> construct_listeners{"logix", 0x10062c70};
constexpr port::Original<void(Logic*, int32_t)> surrender_original{"logix", 0x10055900};
constexpr uint32_t kTrafficBytes = 0x28;

template <class T> Ptr<T> pointer(T* p) { return {guest::to_guest(p)}; }

// A listener that crashes was skipped by the original (catch (...)); ours is not expected to crash.
template <class... A> void tell(const Logic* l, uint32_t slot, A... args) {
    if (!l->listeners) return;
    for (Node* n = l->listeners->first.get(); n; n = n->next.get()) port::virtual_call<void>(n, slot, args...);
}
} // namespace

namespace notify {
void map(Logic* l, GameObject* cells) { tell(l, 56, cells); }
void created(Logic* l, ThingInfo* info, const char* name) {
    if (name && std::strcmp(name, "0") == 0) name = nullptr; // a thing without a picture
    tell(l, 57, info, name);
}
void action(Logic* l, int32_t thing, const MoveStep* step) { tell(l, 58, thing, step); }
void entered(Logic* l, int32_t thing, int32_t container) {
    Thing *const t = l->thing(thing), *const c = t ? l->thing(container) : nullptr;
    if (c) t->set_direction(c->info->direction & 7);
    tell(l, 59, thing, container);
}
void left(Logic* l, int32_t thing, int32_t container) { tell(l, 60, thing, container); }
void sign(Logic* l, int32_t player, int32_t thing, int32_t what, int32_t detail) { tell(l, 61, player, thing, what, detail); }
void selected(Logic* l, int32_t player, int32_t unit, bool on) { tell(l, 62, player, unit, int32_t(on)); }
void hit(Logic* l, int32_t x, int32_t y, float strength, int32_t kind) { tell(l, 63, x, y, strength, kind); }
void impact(Logic* l, int32_t x, int32_t y, float strength, int32_t kind) { tell(l, 64, x, y, strength, kind); }
void param(Logic* l, int32_t player, int32_t which, int32_t value) { tell(l, 65, player, which, value); }
void shot(Logic* l, int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, int32_t projectile) { tell(l, 66, from_x, from_y, to_x, to_y, projectile); }
void countdown(Logic* l, int32_t player, int32_t steps, const char* text) { tell(l, 68, player, steps, text); }
void data(Logic* l, int32_t bytes, const void* content) { tell(l, 69, bytes, content); }
void opponent_objective(Logic* l, int32_t first, int32_t second, int32_t third) { tell(l, 70, first, second, third); }
void opponent_task(Logic* l, int32_t first, const char* text) { tell(l, 71, first, text); }
} // namespace notify

GameObject* strategy(const Logic* l) { return l->map->strategy.get(); }

// ---- things ---------------------------------------------------------------------------------------------
Thing* thing_at(const Logic* l, int32_t x, int32_t y) {
    const int32_t number = number_at(l->map.get(), x, y);
    return number ? (*l->things)[number] : nullptr;
}
Thing* thing_with_origin(const Logic* l, int32_t x, int32_t y) {
    for (int32_t i = int32_t(free_number(l)); i >= 0; --i)
        if (Thing* const t = l->thing(i); t && t->info->x == x && t->info->y == y) return t;
    return nullptr;
}
uint32_t free_number(const Logic* l) {
    constexpr int32_t kMost = 4095;
    const int32_t size = l->things->size();
    for (int32_t i = 1; i < size; ++i)
        if (!(*l->things)[i]) return uint32_t(i);
    return size == 0 ? 1 : size > kMost ? 0 : uint32_t(size);
}
void register_thing(Logic* l, Thing* t) {
    ++l->thing_count;
    const int32_t number = t->info->number;
    if (l->things->size() < number + 1) l->things->items.reserve(number + 1, 4);
    l->things->begin()[number] = pointer(t);
    if (!t->container()) add_thing(l->map.get(), t);
}
void unregister_thing(Logic* l, Thing* t) {
    --l->thing_count;
    if (ContainerThing* const c = t->container()) c->leave(t);
    else if (!as<Car>(t)) clear_place(l->map.get(), t);
    if (t->owner() == 0) return;
    Unit* const u = as<Unit>(t);
    if (u && !(u->info->status & status::kOutOfPlay)) port::virtual_call<void>((*l->players)[t->owner()], 58, 0, u);
}
void destroy_thing(Logic* l, ThingInfo* info) {
    Thing* const t = (*l->things)[info->number];
    if (ContainerThing* const c = as<ContainerThing>(t))
        for (int32_t i = c->people->count - 1; i >= 0; --i)
            if (Thing* const inside = static_cast<Thing*>(c->people->at(i))) destroy_thing(l, inside->info.get());
    if (t->layer() > 4) leave(l, t->info.get(), -1, -1, 1, 0);
    if (info->number >= 0 && info->number < l->things->size()) l->things->begin()[info->number] = {};
    remove_thing(l->map.get(), t);
    base::destroy_object(t);
}
bool move_thing(Logic* l, ThingInfo* info, int32_t x, int32_t y, int32_t z, uint8_t direction) {
    Thing* const t = l->thing(info->number);
    if (!t) return false;
    remove_thing(l->map.get(), t);
    t->set_x(x);
    t->set_y(y);
    t->set_z(z);
    t->set_direction(direction);
    add_thing(l->map.get(), t);
    return true;
}
bool enter(Logic* l, ThingInfo* unit, ThingInfo* container) {
    Thing* const t = l->thing(unit->number);
    ContainerThing* const c = as<ContainerThing>(l->thing(container->number));
    if (!c || !c->admits(t)) return false;
    remove_thing(l->map.get(), t);
    c->enter(t);
    notify::entered(l, unit->number, container->number);
    return true;
}
bool leave(Logic* l, ThingInfo* unit, int32_t x, int32_t y, int32_t z, uint8_t direction) {
    Thing* const t = l->thing(unit->number);
    ContainerThing* const c = t ? t->container() : nullptr; // the original crashes without the thing
    if (!c || (z == 0 && number_at(l->map.get(), x, y) != 0)) return false;
    c->leave(t);
    t->set_x(x);
    t->set_y(y);
    t->set_z(z);
    t->set_direction(direction);
    add_thing(l->map.get(), t);
    notify::left(l, t->info->number, c->info->number);
    return true;
}
void take_from_map(Thing* t) {
    constexpr int32_t kNowhere = -6;
    t->die();
    t->set_x(kNowhere);
    t->set_y(kNowhere);
    t->set_z(kNowhere);
}
const char* picture_name(const Logic* l, int32_t picture) {
    struct Text { Ptr<char> data; int32_t capacity, length; };
    return picture >= 0 && picture < l->names.count ? reinterpret_cast<const Text*>(l->names.data.get())[picture].data.get() : nullptr;
}

// ---- players --------------------------------------------------------------------------------------------
Player* add_player(Logic* l, int32_t number) {
    constexpr int32_t kPolice = 3;
    Player* const p = number == kPolice ? make_police_player() : make_player();
    port::virtual_call<bool>(p, 56, number);
    if (l->players->size() < number + 1) l->players->items.reserve(number + 1, 4);
    l->players->begin()[number] = pointer(p);
    return p;
}
int32_t player_count(const Logic* l) { return l->players->size() - 1; }
void surrender(Logic* l, int32_t player) { surrender_original(l, player); }
void celebrate(Logic* l, int32_t player) {
    Plan* const song = make_plan(plans::kChant, 0, 0, 2, true); // never given back, as in the original
    for (int32_t i = 0; i < l->things->size(); ++i)
        if (Unit* const u = as<Unit>(l->thing(i)); u && u->owner() == player) u->set_plan(song->copy());
}
void alert_around(Logic* l, int32_t thing, uint32_t what, uint32_t how) {
    constexpr int32_t kDistance = 10, kFirstSpecial = 0xfff0; // numbers from here on are not things
    const port::Temporary<Numbers> near;
    initialize(*near);
    things_around(l->map.get(), (*l->things)[thing], kDistance, 0, &*near);
    for (int32_t i = 0; i < near->count; ++i)
        if (const int32_t n = (*near)[i]; n < kFirstSpecial)
            if (Unit* const u = as<Unit>((*l->things)[n])) notice(u, thing, what, std::bit_cast<float>(how));
    near->clear();
}
void alert(Logic* l, int32_t thing, int32_t unit, uint32_t what, uint32_t how) {
    if (Unit* const u = as<Unit>(l->thing(unit))) notice(u, thing, what, std::bit_cast<float>(how));
}
void show_sign(Logic* l, Thing* t, int32_t what, int32_t detail) { notify::sign(l, t->owner(), t->info->number, what, detail); }
void show_police_sign(Logic* l, Thing* t) { notify::sign(l, 3, t->info->number, 8, 0); }

// ---- beginning and end ----------------------------------------------------------------------------------
void add_listener(Logic* l, Node* listener) { l->listeners->append(listener); }
NodeList* move_listeners(Logic* l) {
    NodeList* const moved = construct_listeners(guest::ptr(base::allocate(sizeof(NodeList))));
    while (Node* const n = l->listeners->first.get()) {
        l->listeners->remove(n);
        moved->append(n);
    }
    return moved;
}
void connect_border(Logic* l, int32_t thing, int32_t border) {
    if (Baricade* const b = as<Baricade>(l->thing(thing))) connect_baricade(b, border);
    else if (Fence* const f = as<Fence>(l->thing(thing))) connect_fence(f, border);
}
void resize_map(Logic* l, uint32_t width, uint32_t height) {
    l->map->strategy->resize(width, height);
    for (int32_t i = 1; i < l->things->size(); ++i)
        if (Thing* const t = l->thing(i); t && t->layer() < 5 && t->info->z == 0) add_thing(l->map.get(), t);
    notify::map(l, strategy(l));
}
void create_map(Logic* l, int32_t width, int32_t height) {
    create_cells(l->map.get(), width, height);
    notify::map(l, strategy(l));
    GameObject* const traffic = construct_traffic(guest::ptr(base::allocate(kTrafficBytes)));
    base::Array& all = l->propagators->items;
    if (all.resize(all.count + 1, 4)) l->propagators->begin()[all.count - 1] = pointer(traffic);
}
void replace_sectors(Logic* l, GameObject* cells) {
    take_over_cells(l->map.get(), static_cast<KnowledgeMap*>(cells));
    notify::map(l, strategy(l));
}
void set_checkmark(Logic* l, int32_t goal, bool reached) {
    constexpr int32_t kCheckmark = 21;
    if (l->checkmarks.count <= goal) l->checkmarks.set_count(goal + 1);
    l->checkmarks[goal] = reached ? 2 : 1;
    notify::sign(l, 0, goal, kCheckmark, reached);
}
void announce_countdown(Logic* l) {
    const auto first_of = [](EventItem* e) {
        while (e && !port::virtual_call<bool>(e, 33)) e = e->next.get();
        return e;
    };
    EventItem* e = nullptr;
    for (const Ptr<EventItem> row : l->soon)
        if ((e = first_of(row.get()))) break;
    if (!e && !(e = first_of(l->later.get()))) return;
    struct Buffer { char text[256]; };
    const port::Temporary<Buffer> buffer;
    const char* const text = port::virtual_call<const char*>(e, 34, buffer->text);
    notify::countdown(l, 1, port::virtual_call<int32_t>(e, 35) - int32_t(l->time), text);
}
void announce_everything(Logic* l, NodeList* listeners) {
    l->listeners = pointer(listeners);
    notify::map(l, strategy(l));
    for (int32_t i = 1; i < l->things->size(); ++i)
        if (Thing* const t = l->thing(i); t && t->info->picture != 0) notify::created(l, t->info.get(), picture_name(l, t->info->picture));
    for (int32_t i = 1; i < l->things->size(); ++i)
        if (Thing* const t = l->thing(i))
            if (Thing* const c = t->container()) notify::entered(l, t->info->number, c->info->number);
    for (int32_t i = 1; i < l->players->size(); ++i)
        if (Player* const p = l->player(i)) announce(p);
    announce_countdown(l);
    for (int32_t i = 0; i < l->checkmarks.count; ++i)
        if (const int32_t state = l->checkmarks[i]; state == 1 || state == 2) set_checkmark(l, i, state == 2);
}
} // namespace hgn::logic
