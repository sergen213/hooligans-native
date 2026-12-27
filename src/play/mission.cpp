// HGHooliganzLevel: the level of a mission. It makes the layers and moves the part of the map that is on the screen.
#include "base/debug.h"
#include "play/arrays.h"
#include "play/effects.h"
#include "play/extras.h"
#include "play/sounds.h"
#include "play/tiles.h"
#include "play/world.h"
#include "ui/cells.h"
#include "ui/effects.h"
#include "ui/selector.h"
#include <cmath>

namespace hgn::play::mission {
#pragma pack(push, 1)
struct Selector : XIIISelector { uint32_t keys; }; // HGSelector: 8 Shift, 16 Control
#pragma pack(pop)
static_assert(sizeof(Selector) == 0xf6);
namespace {
constexpr port::Original<void(XIIIObject*)> step_mastermind{"hooligans", 0x47b9e0};
XIIIEngine* game() { return variable<XIIIEngine>(0x545210).get(); }

int32_t game_speed(MissionLevel* l) { return call<int32_t>(l, MissionLevel::kGameSpeed); }
template <class T, class Construct> T* create_with(addr table, Construct construct) {
    auto* const object = guest::ptr<T>(allocate(sizeof(T)));
    if (!object) return nullptr;
    construct(object);
    use_table(object, table);
    return object;
}
template <class T> T* create_sprite(addr table) { return create_with<T>(table, [](T* s) { sprite::construct(s); }); }
void create_gore(MissionLevel* l) {
    SpaceNode* const map = gore::create_map();
    l->gore.value = guest::to_guest(map);
    gore::set_size(map, files_width() * kTileSize, files_height() * kTileSize);
}
} // namespace
int32_t files_width() { return files()->map->width; }
int32_t files_height() { return files()->map->height; }
void set_game_speed(MissionLevel* l) {            // duration of a pulse in milliseconds
    const int32_t speed = game_speed(l);
    call(game(), XIIIEngine::kSetPulseDuration, speed < 50 ? (100 - speed) * 40 : speed > 55 ? 3760 - 32 * speed : 2000);
}

MissionLevel* construct(MissionLevel* l) {
    construct_level(kProgram, l);
    use_table(l, tables::kMissionLevel);
    l->unknown_94.value = l->unknown_98.value = 0;
    l->scrolls = 0;
    l->selector.value = 0;
    l->step = l->money = 0;
    variable<XIIIObject>(0x546138).value = 0;     // number of the own leaders
    auto* const things = guest::ptr<ThingArray>(allocate(sizeof(ThingArray)));
    if (things) arrays::construct<Thing>(things, 0, port::place("hooligans", 0x4363d0), 0);
    l->things.value = guest::to_guest(things);
    auto* const buildings = guest::ptr<base::List>(allocate(sizeof(base::List)));
    if (buildings) base::construct_list(kProgram, buildings);
    l->buildings.value = guest::to_guest(buildings);
    l->gore.value = l->effects.value = 0;
    l->unknown_b5 = 0;
    return l;
}
int32_t compare_things(const addr* a, const addr* b) { return int32_t(*a - *b) / int32_t(sizeof(Thing)); }
XIIIGraphicList* graphic_source(MissionLevel*) { return files()->all_graphics.get(); }
XIIISortedList* sound_source(MissionLevel*) { return files()->all_sounds.get(); }
void set_money(MissionLevel* l, int32_t money) { l->money = money; }

void on_populate(MissionLevel* l) {
    set_game_speed(l);
    auto* const screen = create_with<XIIIDesktop>(tables::kDesktop, [](XIIIDesktop* d) { ui::desktop::construct(d); });
    desktop().value = guest::to_guest(screen);
    l->append(screen);
    desktop()->populate();
    const Point corner = window_corner(), size = window_size();
    const auto add = [l](auto& variable, auto* layer) {
        l->append(layer);
        layer->populate();
        variable.value = guest::to_guest(layer);
    };
    add(tile_layer(), create_with<TileLayer>(tables::kTileLayer, [&](TileLayer* t) {
        layers::construct(t, corner.x, corner.y, size.x, size.y);
        t->graphic.value = t->map.value = 0;
    }));
    auto* const things = guest::ptr<ThingLayer>(allocate(sizeof(ThingLayer)));
    add(thing_layer(), things ? layers::construct_things(things, corner.x, corner.y, size.x, size.y) : nullptr);
    add(projectile_layer(), create_with<Layer>(tables::kProjectileLayer, [&](Layer* p) { layers::construct(p, corner.x, corner.y, size.x, size.y); }));
    for (Layer* const layer : {static_cast<Layer*>(tile_layer().get()), static_cast<Layer*>(thing_layer().get()), projectile_layer().get()})
        layers::set_size_in_tiles(layer, files_width(), files_height());
    layers::set_map(tile_layer().get(), files()->map.get());

    auto* const speech = create_sprite<Speech>(tables::kSpeech);
    variable<Speech>(0x5460d0).value = guest::to_guest(speech);
    speech->populate();
    const auto add_to_desktop = [](addr place, XIIISprite* s) {
        variable<XIIISprite>(place).value = guest::to_guest(s);
        desktop()->append(s);
        s->populate();
    };
    auto* const chants = create_sprite<Chants>(tables::kChants);
    if (chants) {
        chants->position = 0;
        chants->all_ended = false;
    }
    add_to_desktop(0x5460d4, chants);
    add_to_desktop(0x5460dc, create_sprite<XIIISprite>(tables::kCrowds));
    create_gore(l);
    emoticon::load_pictures();
    projectiles::load_pictures();
    auto* const effects = guest::ptr<HGEffectManager>(allocate(sizeof(HGEffectManager)));
    if (effects) {
        effect_manager::construct(effects, thing_layer().get(), 24);
        use_table(effects, tables::kEffects);
    }
    l->effects.value = guest::to_guest(effects);
}
namespace {
void silence_receivers(XIIIList* sounds) {
    for (XIIINode* n = sounds ? sounds->first.get() : nullptr; n; n = n->next.get()) {
        auto* const sound = static_cast<XIIIMediaNode*>(n);
        if (!sound->receiver) continue;
        call(sound, XIIIMediaNode::kSetReceiver, static_cast<XIIINode*>(nullptr));
        call(sound, XIIIMediaNode::kSetStarted, false);
        if (sound->data) call(sound, XIIIMediaNode::kDoStop);
    }
}
} // namespace
void on_free(MissionLevel* l) {
    // The sounds stay when the same map is loaded or restarted. The original lets them tell their end to people and to a tutorial that are
    // destroyed, which can crash the game (src/compare/crash_guards.cpp cures it there). When the files are gone, or those of another map
    // are next, the lists were destroyed before the mission.
    if (MissionFiles* const f = files(); f && f != game()->next_level.get()) {
        silence_receivers(l->sounds.get());
        silence_receivers(f->sounds.get());
    }
    extras::forget();
    l->unknown_98.value = l->unknown_94.value = 0;
    l->scrolls = 0;
    l->selector.value = 0;
    l->step = l->money = 0;
    if (l->things) {
        l->things->reserve(0, arrays::kSize);
        guest::free(l->things.value);
    }
    l->things.value = 0;
    if (l->buildings) l->buildings->delete_this();
    l->buildings.value = 0;
    destroy(l->gore);
    emoticon::destroy_pictures();
    projectiles::destroy_pictures();
    if (l->effects) l->effects->delete_this();
}
void do_clear(MissionLevel* l) {
    platform::stop_background();
    XIIIAnimator::Own::do_clear(l);
}
void on_pause(MissionLevel* l) {
    XIIILevel::Own::on_pause(l);
    MediaList::freeze(sounds::controller());
    l->scrolls = 0;
}
void on_resume(MissionLevel* l) {
    XIIILevel::Own::on_resume(l);
    MediaList::unfreeze(sounds::controller());
    const auto shows_gore = [l] { return call<bool>(l, MissionLevel::kShowsGore); };
    if (!shows_gore() && l->gore) {
        destroy(l->gore);
        tiles::draw(tile_layer()->graphic.get());
    } else if (shows_gore() && !l->gore) {
        create_gore(l);
    }
    set_game_speed(l);
}

// ---- every picture ---------------------------------------------------------------------------------------
void run_opponents() {
    if (files()->mastermind) step_mastermind(files()->mastermind.get());
    if (!files()->bots) return;
    constexpr uint32_t kStep = 64;
    for (XIIINode* bot = files()->bots->first.get(); bot; bot = bot->next.get()) if (bot->id != files()->player) call(bot, kStep);
}
void move_view(MissionLevel* l, int32_t x, int32_t y) {
    SoundController* const c = sounds::controller();
    sounds::set_ear(c, c->ear_x + x, c->ear_y + y);
    call(tile_layer().get(), XIIICell::kXIIICellSlots, x, y);
    call(thing_layer().get(), XIIICell::kXIIICellSlots, x, y);
    call(projectile_layer().get(), XIIICell::kXIIICellSlots, x, y);
    view_port::scroll_by(view().get(), x, y);
    call(l, MissionLevel::kEmpty, x, y);
}
void do_select_frame(MissionLevel* l) {
    if (l->step == -1) write_error_text("(INT) Game took more than 0 seconds, you were too slow.");
    else ++l->step;
    sounds::check(sounds::controller());
    for (base::Node* node = l->buildings->first.get(); node; node = node->next.get()) {
        auto* const b = guest::ptr<Building>(static_cast<base::DataNode*>(node)->data);
        Thing* const t = b->thing.get();
        thing::set_covered(t, b->node && b->node->root()->show_to(b));
    }
    scroll(l);
    effect_manager::advance(static_cast<HGEffectManager*>(l->effects.get()));
}
void scroll(MissionLevel* l) {
    const auto is_on = [l](int32_t way) { return l->scrolls & 0x11 << way; };
    const auto speed = [] { return 2 * call<int32_t>(the_mission(), MissionLevel::kScrollSpeed); };
    int32_t x = 0, y = 0;
    if (is_on(MissionLevel::kUp)) y = -speed();
    if (is_on(MissionLevel::kDown)) y += speed();
    if (is_on(MissionLevel::kToLeft)) x = -speed();
    if (is_on(MissionLevel::kToRight)) x += speed();
    if (x || y) {
        const Point place = view()->port->place, size = window_size();
        if (place.x + x < 0) x = -place.x;
        if (place.y + y < 0) y = -place.y;
        const TileLayer* const ground = tile_layer().get();
        if (place.x + x + size.x > ground->virtual_width) x = ground->virtual_width - place.x - size.x;
        if (place.y + y + size.y > ground->virtual_height) y = ground->virtual_height - place.y - size.y;
        if (way.in_parts) way.left = {x, y};
        else if (x || y) move_view(l, x, y);
    }
}
void start_scroll(MissionLevel* l, int32_t way) { l->scrolls |= uint8_t(1 << (way & 31)); }
void stop_scroll(MissionLevel* l, int32_t way) { l->scrolls &= uint8_t(~(1 << (way & 31))); }
void look_at(MissionLevel*, int32_t x, int32_t y) {
    if (looks_at) looks_at(x, y);
    way.left = {};
    const Point size = window_size(), half{size.x / 2, size.y / 2};
    const TileLayer* const ground = tile_layer().get();
    x = std::max(x - half.x, 0);
    y = std::max(y - half.y, 0);
    if (x + size.x > ground->virtual_width) x = ground->virtual_width - size.x;
    if (y + size.y > ground->virtual_height) y = ground->virtual_height - size.y;
    sounds::set_ear(sounds::controller(), x + half.x, y + half.y);
    view_port::scroll_to(view().get(), x, y);
    constexpr uint32_t kScrollTo = XIIICell::kXIIICellSlots + 1;
    call(tile_layer().get(), kScrollTo, x, y);
    call(thing_layer().get(), kScrollTo, x, y);
    call(projectile_layer().get(), kScrollTo, x, y);
}
void look_at_thing(MissionLevel* l, Thing* t) {
    const Point p = middle_of_cell(t->info->x, t->info->y);
    call(l, MissionLevel::kLookAt, p.x, p.y);
}
XIIIGraphicNode* draw_screen(MissionLevel* l) {
    const port::Temporary<Color> black;
    *black = {0, 0, 0};
    XIIIGraphicNode* const picture = l->graphics->add_filled(the_engine()->screen_width, the_engine()->screen_height, &*black, false, 0);
    layers::copy_to(tile_layer().get(), picture);
    layers::copy_to(thing_layer().get(), picture);
    layers::copy_to(projectile_layer().get(), picture);
    return picture;
}

// ---- what is added ---------------------------------------------------------------------------------------
Thing* find_thing(MissionLevel* l, int32_t number) {
    return number < l->things->count ? arrays::at<Thing>(*l->things, number) : nullptr;
}
void add_thing(MissionLevel* l, Thing* t) {
    const int32_t number = t->info->number;
    if (number >= l->things->count) l->things->reserve(number + 1, arrays::kSize);
    addr& place = guest::ref<addr>(l->things->data.value + uint32_t(number) * arrays::kSize);
    if (place) debug("(INT) Replaced thing {}\n", number);
    if (number >= 0 && number < l->things->count) place = guest::to_guest(t);
    if (t->sprite) {
        layers::add_thing(thing_layer().get(), t);
        layers::add_thing(thing_layer().get(), t); // the second time nothing happens
        view_port::insert(view().get(), t);
    }
    if (!t->resource || (t->resource->color_mode != 2 && t->resource->color_mode != 4)) return;
    auto* const b = guest::ptr<Building>(allocate(sizeof(Building)));
    if (b) construct_building(b, t);
    b->insert_below(view().get());
    auto* const node = guest::ptr<base::DataNode>(allocate(sizeof(base::DataNode)));
    if (node) construct_data_node(kProgram, node);
    call(node, base::Object::kObjectSlots, b);
    l->buildings->append(node);
}
void add_projectile(MissionLevel*, int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, int32_t kind) {
    const int32_t dx = from_x - to_x, dy = from_y - to_y;
    auto* const p = create_sprite<Projectile>(tables::kProjectile);
    if (p) p->kind = kind;
    projectile_layer()->append(p);
    p->populate();
    const Point from = middle_of_cell(from_x, from_y);
    if (!dx && !dy) {
        projectiles::begin(p, -1, 0, 0);
        p->set_location(from.x, from.y);
    } else {
        const int32_t steps = truncate(std::sqrt(double(int32_t(uint32_t(dy) * uint32_t(dy) + uint32_t(dx) * uint32_t(dx)))));
        p->set_location(from.x, from.y);
        const Point to = middle_of_cell(to_x, to_y);
        projectiles::begin(p, steps, float(to.x - from.x), float(to.y - from.y));
    }
    p->start_animation();
}
void add_effect(MissionLevel* l, int32_t x, int32_t y, uint32_t, int32_t kind) {
    const Point p = middle_of_cell(x, y);
    HGEffect* const e = effect_manager::add(static_cast<HGEffectManager*>(l->effects.get()), kind, p.x, p.y);
    if (e) layers::add_effect(thing_layer().get(), e);
}

// ---- the rectangle to select people ------------------------------------------------------------------------
void create_selector(MissionLevel* l, int32_t width, int32_t height) {
    auto* const s = guest::ptr<Selector>(allocate(sizeof(Selector)));
    if (s) {
        ui::selector::construct(s);
        use_table(s, tables::kSelector);
        s->keys = 0;
    }
    l->selector.value = guest::to_guest(s);
    tile_layer()->append(s);
    const port::Temporary<Color> white;
    *white = {255, 255, 255};
    ui::selector::set_up(s, 0, 0, width, height, &*white);
    ui::selector::allow(s);
    s->start_animation();
    call(s->list->next.get(), XIIINode::kMoveAfter, the_mission()->last.get());
}
void on_populate_selector(XIIISprite* s) { call(s, XIIISprite::kSetInput, true); }
void on_select(XIIISprite* s, int32_t left, int32_t top, int32_t width, int32_t height) {
    if (width > 3 && height > 3) call(the_mission(), MissionLevel::kSelectRectangle, left, top, width, height, static_cast<Selector*>(s)->keys);
}
namespace {
constexpr uint32_t kShift = 0x10, kControl = 0x11;
}
bool on_selector_key_down(XIIISprite* s, Input* input) {
    auto& keys = static_cast<Selector*>(s)->keys;
    if (input->key == kShift) keys |= 8;
    if (input->key == kControl) keys |= 16;
    return false;
}
bool on_selector_key_up(XIIISprite* s, Input* input) {
    auto& keys = static_cast<Selector*>(s)->keys;
    if (input->key == kShift) keys &= ~8u;
    if (input->key == kControl) keys &= ~16u;
    return false;
}

// ---- buildings with somebody behind them -------------------------------------------------------------------
Building* construct_building(Building* b, Thing* t) {
    space::construct_bounds(b, {0, 0}, {0, 0}, tables::kSpaceBounds);
    use_table(b, tables::kBuilding);
    b->node.value = b->next.value = b->previous.value = 0;
    b->thing.value = guest::to_guest(t);
    b->place = t->place;
    b->size = {std::max<int32_t>(t->size.x, 0), std::max<int32_t>(t->size.y, 0)};
    return b;
}
bool see(Building* b, SpaceObject* o) {
    const Thing* const t = object_cast<Thing>(o);
    if (!t || t->info->owner <= 0 || (!t->is_unit() && !t->is_vehicle())) return false;
    if (t->is_out_of_play()) return false;
    const Thing* const house = b->thing.get();
    if (t->info->z >= house->info->z && t->info->y >= house->info->y) return false;
    if (!house->sprite || !t->sprite) return false;
    const uint32_t x = uint32_t(int32_t(t->sprite->left));
    const int32_t y = t->sprite->top;
    return !appearance::is_transparent(house->sprite.get(), x, y) || !appearance::is_transparent(house->sprite.get(), x + 1, y);
}
bool draw(Building* b, XIIIGraphicNode* map, float scale, int32_t axis_x, int32_t axis_y) {
    map->pen_color = platform::get_color(0, 255, 0);
    return space::draw(b, map, scale, axis_x, axis_y);
}
} // namespace hgn::play::mission
