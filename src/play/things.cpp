// HGThing, the view port and the visible part of the map.
#include "base/debug.h"
#include "play/sounds.h"
#include "play/world.h"
#include <algorithm>
#include <cstring>

namespace hgn::play {
int32_t Thing::building_kind() const { return thing::building_kind(this); }
bool Thing::is_out_of_play() const { return is_unit() && (!(info->health > 0.0f) || info->status & logic::status::kOutOfPlay); }

namespace thing {
Thing* construct(Thing* t, ThingInfo* info, ThingResource* resource) {
    space::construct_object(t, tables::kSpaceObject);
    construct_node(kProgram, static_cast<base::Node*>(t));
    t->shown = t->seen = false;
    use_table(static_cast<SpaceObject*>(t), tables::kThing);
    use_table(static_cast<base::Node*>(t), tables::kThingNode);
    t->info.value = guest::to_guest(info);
    auto* const contents = guest::ptr<XIIIList>(allocate(sizeof(XIIIList)));
    t->contents.value = guest::to_guest(contents ? construct_xiii_list(kProgram, contents) : nullptr);
    t->resource.value = guest::to_guest(resource);
    t->sprite.value = 0;
    t->place = middle_of_cell(info->x, info->y);
    t->size = {};
    if (resource) {
        t->place = {t->place.x + resource->min_x, t->place.y + resource->min_y};
        t->size = {resource->max_x - resource->min_x, resource->max_y - resource->min_y};
        create_sprite(t);
    }
    t->covered = false;
    t->container.value = t->selection.value = 0;
    t->beer_cost_or_customer_index = call<bool>(info, 32) ? 50 : 0;
    t->layer = info->z;
    t->leader_place = 0;
    if (t->is_leader() && info->owner == files()->player) t->leader_place = ++guest::ref<int32_t>(kProgram.at(0x546138));
    return t;
}
void destruct(Thing* t) {
    destruct_object(kProgram, static_cast<base::Node*>(t));
    space::destruct_object(t);
}
void on_free(Thing* t) { destroy(t->contents); }
void create_sprite(Thing* t) {
    if (t->sprite) return;
    if (!t->resource) return debug("(THG) Thing has no resource, no appearance possible\n");
    auto* const s = guest::ptr<Appearance>(allocate(sizeof(Appearance)));
    if (s) {
        sprite::construct(s);
        use_table(s, tables::kAppearance);
        s->thing.value = guest::to_guest(t);
        s->resource = t->resource;
        s->unknown_c4 = s->mark.value = s->shadow.value = s->sound.value = 0;
        s->step_x = s->step_y = 0;
        s->hovered = s->mouse_inside = false;
    }
    t->sprite.value = guest::to_guest(s);
    XIIIList* const cell = thing_layer().get();
    cell->append(s);
    t->sprite->populate();
    const Point middle = middle_of_cell(t->info->x, t->info->y);
    appearance::place(t->sprite.get(), middle.x, middle.y);
    cell->remove(t->sprite.get());
    appearance::order_parts(t->sprite.get());
    t->shown = true;
}

// ---- where it is ---------------------------------------------------------------------------------------
void set_shown(Thing* t, bool on) {
    if (t->shown == on) return;
    t->shown = on;
    base::List& list = shown_part()->things;
    if (on) list.append(t);
    else list.remove(t);
}
void show(Thing* t, bool on) {
    if (on == t->shown || (t->container && on)) return;
    set_shown(t, on);
    if (on) {
        layers::add_thing(thing_layer().get(), t);
    } else {
        layers::remove_thing(thing_layer().get(), t);
        call(the_mission(), MissionLevel::kHover, t, false);
    }
    appearance::show(t->sprite.get(), on);
}
void move_to(Thing* t, int32_t left, int32_t top, int32_t width, int32_t height) {
    t->place = {left, top};
    t->size = {width, height};
    SpaceNode* const old = t->node.get();
    t->SpaceObject::unlink();
    t->insert_from(old);
    t->show(t->touches(*view()->port));
}
void act(Thing* t, int32_t x, int32_t y, uint32_t direction, Move* action) {
    if (!action) return;
    Appearance* const s = t->sprite.get();
    const int32_t old = t->action;
    t->action = action->number;
    if (!s) return;
    if (s->sound && s->sound->repeats == -1) {
        if (old == action->number) appearance::move_sound(s, s->left, s->top);
        else appearance::stop_sound(s);
    }
    const int32_t dx = action->step_x(int32_t(direction)) * kCellWidth, dy = action->step_y(int32_t(direction)) * kCellHeight;
    const ThingResource* const r = t->resource.get();
    const Point middle = middle_of_cell(x, y);
    int32_t left = r->min_x + middle.x, top = r->min_y + middle.y, w = r->max_x - r->min_x, h = r->max_y - r->min_y;
    if (dx < 0) {
        left += dx;
        w -= dx;
    } else {
        w += dx;
    }
    // The original takes the wrong number here, so the rectangle is too low or too high while the thing moves up or down.
    if (dy < 0) {
        top += dx;
        h -= dy;
    } else {
        h += dx;
    }
    appearance::show_action(s, int8_t(t->info->step), x, y, direction, action);
    move_to(t, left, top, w, h);
    constexpr int32_t kChanting = 16;
    if (t->is_unit()) {
        if (action->number == kChanting) return sounds::begin_chant(sounds::chants(), t);
        if (old == kChanting) sounds::end_chant(sounds::chants(), t);
    }
    appearance::play_action_sound(s, action->number);
}
void set_covered(Thing* t, bool on) {
    if (on == t->covered) return;
    t->covered = on;
    const ThingInfo& i = *t->info;
    appearance::show_action(t->sprite.get(), i.step, i.x, i.y, i.direction, guest::ptr<Move>(i.action.value));
}
void set_container(Thing* t, Thing* container) {
    t->container.value = guest::to_guest(container);
    if (t->sprite) call(t->sprite.get(), XIIISprite::kSetInvisible, container != nullptr);
    if (XIIISprite* const mark = t->sprite->mark.get()) call(mark, XIIISprite::kSetInvisible, bool(t->container));
}
void add_content(Thing* t, Thing* content) {
    auto* node = guest::ptr<XIIINode>(allocate(sizeof(XIIINode)));
    if (node) construct_xiii_node(kProgram, node);
    t->contents->append(node);
    node->set_data(guest::to_guest(content));
}
void remove_content(Thing* t, Thing* content) {
    for (XIIINode* node = t->contents->first.get(); node;) {
        XIIINode* const next = node->next.get();
        if (node->data == guest::to_guest(content)) destroy_object(node);
        node = next;
    }
}
void set_selected(Thing* t, bool on) {
    XIIISprite* mark = t->sprite->mark.get();
    if (on) {
        if (mark) return;
        auto* const created = guest::ptr<SelectionMark>(allocate(sizeof(SelectionMark)));
        mark = created ? construct_selection_mark(kProgram, created, reinterpret_cast<base::Thing*>(t)) : nullptr;
        thing_layer()->append(mark);
        mark->populate();
        appearance::set_mark(t->sprite.get(), mark);
        call(mark, XIIISprite::kSetInvisible, bool(t->container));
    } else if (mark) {
        appearance::set_mark(t->sprite.get(), nullptr);
        if (t->shown) thing_layer()->remove(mark);
        destroy_object(mark);
    }
}

// ---- what it is ----------------------------------------------------------------------------------------
int32_t building_kind(const Thing* t) {
    const int32_t kind = t->info->building_kind;
    return kind == 10 || kind == 11 || kind == 14 ? 0 : kind;
}
uint32_t group_of(Thing* t) {
    for (; t && t->is_unit(); t = the_mission()->things->find(t->unit().leader))
        if (t->is_leader()) return static_cast<const logic::LeaderInfo&>(*t->info).group_id;
    return 0;
}
bool is_hard_core(const Thing* t) {
    using enum logic::UnitKind;
    switch (logic::UnitKind(int32_t(t->info->picture))) {
    case Rat: case Raver: case Biker: case Skin: case Bulch: case Leader: case Hooligan: return true;
    default: return false;
    }
}
bool has_guests(const Thing* t) {
    if (!t->contents) return false;
    for (const XIIINode* node = t->contents->first.get(); node; node = node->next.get())
        if (std::strncmp(resource_name(guest::ptr<Thing>(node->data)), "Hank", 4)) return true;
    return false;
}
Thing* driver(const Thing* t) {
    if (!t->is_vehicle()) return nullptr;
    const ThingArray* const things = the_mission()->things.get();
    return things ? things->find(static_cast<const logic::VehicleInfo&>(*t->info).driver) : nullptr;
}
uint32_t color(const Thing* t) {
    if (t->is_unit() || t->is_vehicle()) return uint32_t(t->info->owner);
    return t->resource && (t->resource->color_mode == 2 || t->resource->color_mode == 4) && t->covered;
}
const char* resource_name(const Thing* t) { return t->resource ? t->resource->name.get() : program_text(0x531ad4); }
const char* name(const Thing* t) {
    if (t->is_leader()) return static_cast<const logic::LeaderInfo&>(*t->info).name.get();
    constexpr int32_t kPub = 3;
    return t->building_kind() == kPub ? static_cast<const logic::PubInfo&>(*t->info).name.get() : resource_name(t);
}
bool draw(Thing* t, XIIIGraphicNode* map, float scale, int32_t axis_x, int32_t axis_y) {
    if (t->is_building()) map->pen_color = platform::get_color(0, 0, 255);
    if (t->is_unit()) map->pen_color = platform::get_color(255, 255, 0);
    return space::draw(t, map, scale, axis_x, axis_y);
}

// ---- what can be done with it --------------------------------------------------------------------------
namespace {
bool is_own(const Thing* t) { return t->info->owner == files()->player; }
uint8_t car_kind(const Thing* t) { return uint8_t(t->info->status >> 24 & 15); }
bool is_drivable(const Thing* t) { return car_kind(t) == 1 || car_kind(t) == 6 || car_kind(t) == 4 || car_kind(t) == 7; }
bool can_shoot(const Thing* t) { // has a weapon that needs ammunition, and is neither a policeman nor a chick
    constexpr int32_t kWithoutWeapon[] = {4, 11};
    return t->is_unit() && t->info->picture != kWithoutWeapon[0] && t->info->picture != kWithoutWeapon[1] && t->unit().weapon > 0;
}
bool is_outside(const Thing* t) { return !t->container || !t->container->is_vehicle(); }
int32_t loot(const Thing* t) { return t->is_building() ? int32_t(static_cast<const logic::BuildingInfo&>(*t->info).money) : 0; }
bool is_pushed_object(const Thing* t) { return t->info->building_kind == 10 || t->info->building_kind == 11; }
bool has_bricks(const Thing* t) { return port::Original<bool(logic::KnowledgeMap*, int32_t, int32_t)>{"hooligans", 0x478a20}(files()->cells.get(), t->info->x, t->info->y); } // where it stands
bool has_picture(const Thing* t, int32_t action) { return t->resource->at(action) != nullptr; }
constexpr int32_t kWrecked = 1, kDamaged = 2, kBurnt = 3; // actions of buildings and objects

bool can_be_attacked(const Thing* t) {
    if (!t->is_unit() && t->info->z != 0) return false;
    const int32_t kind = t->building_kind();
    if (kind) return kind != 12 && (has_picture(t, kWrecked) || has_picture(t, kDamaged));
    if (t->is_unit()) return true;
    if (t->is_vehicle() && has_picture(t, kWrecked) && t->action != kWrecked) return true;
    return t->is_object() && has_picture(t, kWrecked) && !is_pushed_object(t);
}
bool can_be_entered(const Thing* t) {
    const int32_t kind = t->building_kind();
    if (!kind) {
        const float health = t->info->health;
        return t->is_vehicle() && (health < 0.0f || health > 0.0f) && is_own(t) && is_drivable(t);
    }
    const bool is_open = t->action == kWrecked || t->action == kDamaged;
    switch (kind) {
    case 1: return t->contents && t->contents->count > 0;
    case 2: return is_open;
    case 3: return is_own(t) || t->info->owner == 0 || is_open;
    case 4: case 5: case 6: case 7: case 9: case 15: return true;
    default: return false;
    }
}
} // namespace
Command usual_command(const Thing* t) {
    if (t->is_unit()) return !is_own(t) ? kAttack : t->is_leader() ? kAddToGroup : kSelect;
    switch (t->building_kind()) {
    case 0:
        if (!t->is_vehicle() || !(t->info->health < 0.0f || t->info->health > 0.0f) || !is_drivable(t)) return Command{};
        return is_own(t) ? kEnter : t->info->owner ? kAttack : kHijack;
    case 1: return kBurgle;
    case 2: return loot(t) < 1 ? kAttack : kLoot;
    case 12: return kLootInside;
    default: return kEnter;
    }
}
bool can_do(const Thing* t, Command command) {
    constexpr int32_t kThrow = 14, kSing = 16, kTakeDope = 17, kFlirtMove = 21, kBreakIn = 22, kMoveBaricade = 23, kDance = 24, kLayBomb = 25, kRage = 26; // numbers of moves
    if (t->is_unit() && !(t->info->status & logic::status::kAwake)) return false;
    switch (command) {
    case kSelect: return is_own(t);
    case kGoTo: case kAttack: case kLoot: case kEnter: case kAddToGroup: return t->is_unit() && is_outside(t);
    case kThrowBrick: return t->is_unit() && has_picture(t, kThrow) && has_bricks(t) && is_outside(t);
    case kLootInside: return t->info->picture == 4;
    case kShoot: return (t->is_leader() && can_shoot(t) && t->ammo() > 0) || t->info->picture == 5;
    case kChant: return t->is_unit() && has_picture(t, kSing);
    case kGetDope: return t->is_unit() && has_picture(t, kTakeDope);
    case kFlirt: return has_picture(t, kFlirtMove);
    case kBomb: return has_picture(t, kLayBomb) && t->ammo() > 0;
    case kMolotov: return t->info->picture == 6 || (t->info->picture == 12 && t->ammo() > 0 && can_shoot(t));
    case kHijack: return t->info->picture == 7;
    case kPush: case kPushBack: return has_picture(t, kMoveBaricade) && is_outside(t);
    case kBurgle: return has_picture(t, kBreakIn);
    case kRave: return has_picture(t, kDance);
    case kGoBerserk: return has_picture(t, kRage);
    case kLeave: return t->is_unit() && t->container;
    case kRunOver: return t->container && t->container->is_vehicle() && driver(t->container.get()) == t;
    case kThrowTurret: return t->is_unit() && has_picture(t, kThrow) && is_outside(t);
    }
    return false;
}
bool can_be_target(const Thing* t, Command command) {
    switch (command) {
    case kAttack: case kThrowBrick: case kShoot: case kBomb: case kMolotov: return can_be_attacked(t);
    case kLoot: {
        const int32_t kind = t->building_kind();
        return kind >= 1 && kind <= 6 && !is_own(t) && t->action != kBurnt && (kind > 2 || loot(t) >= 1);
    }
    case kLootInside: return true;
    case kChant: case kRave: return t->is_unit();
    case kGetDope: return t->is_leader() && static_cast<const logic::LeaderInfo&>(*t->info).dope_doses && is_own(t);
    case kFlirt: return is_hard_core(t) && !is_own(t);
    case kHijack: {
        const float health = t->info->health;
        return t->is_vehicle() && (health < 0.0f || health > 0.0f) && !t->info->owner && (car_kind(t) == 1 || car_kind(t) == 6 || car_kind(t) == 4);
    }
    case kPush: return is_pushed_object(t) && has_picture(t, kDamaged);
    case kPushBack: return is_pushed_object(t) && !has_picture(t, kDamaged) && t->action != kWrecked;
    case kBurgle:
        if (t->building_kind() != 1) return false;
        if (t->contents) for (const XIIINode* node = t->contents->first.get(); node; node = node->next.get()) if (node->data && guest::ptr<Thing>(node->data)->info->owner) return false;
        return true;
    case kEnter: return can_be_entered(t);
    case kLeave: return t->is_vehicle() && t->contents && t->contents->count > 0;
    case kAddToGroup: return t->is_leader() && is_own(t);
    case kRunOver:
        switch (t->building_kind()) {
        case 1: case 3: case 4: case 5: case 6: return false;
        case 2: return t->action != kBurnt;
        default: return t->is_unit() && !is_own(t);
        }
    case kThrowTurret: return t->info->building_kind == 14;
    default: return false;
    }
}
} // namespace thing

// ---- the visible part of the map -----------------------------------------------------------------------
namespace view_port {
bool see(ViewPort*, SpaceObject* o) {
    auto* const seen = object_cast<ViewThing>(o);
    if (!seen) return false;
    if (const auto* const t = object_cast<Thing>(seen); t && t->container) return false;
    seen->seen = true;
    if (!seen->shown) seen->show(true);
    return true;
}
void insert(View* v, Thing* t) {
    t->insert_below(v);
    t->show(t->touches(*v->port));
}
namespace {
ViewThing* thing_of(base::Node* node) { return static_cast<ViewThing*>(node); } // null stays null
void move_window(View* v, Point place, Point size) {
    ViewPort* const port = v->port.get();
    for (ViewThing* t = thing_of(port->things.first.get()); t; t = thing_of(t->base::Node::next.get())) t->seen = false;
    const auto limit = [](int32_t at, int32_t part, int32_t all) { return all <= std::max(at, 0) + part ? all - part : std::max(at, 0); };
    port->place = {limit(place.x, size.x, v->size.x), limit(place.y, size.y, v->size.y)};
    port->size = size;
    SpaceNode* const old = port->node.get();
    port->unlink();
    port->insert_from(old);
    if (port->node) port->node->root()->show_to(port);
    for (ViewThing* t = thing_of(port->things.first.get()); t;) {
        ViewThing* const next = thing_of(t->base::Node::next.get());
        if (!t->seen) t->show(false);
        t = next;
    }
}
} // namespace
void show_window(View* v, int32_t left, int32_t top, int32_t width, int32_t height) { move_window(v, {left, top + top}, {width, height}); } // twice, a fault of the original; a mission begins at 0
void scroll_by(View* v, int32_t x, int32_t y) { move_window(v, {v->port->place.x + x, v->port->place.y + y}, v->port->size); }
void scroll_to(View* v, int32_t x, int32_t y) { move_window(v, {x, y}, v->port->size); }
void middle(View* v, int32_t* x, int32_t* y) {
    *x = v->port->place.x + v->port->size.x / 2;
    *y = v->port->place.y + v->port->size.y / 2;
}
} // namespace view_port
} // namespace hgn::play
