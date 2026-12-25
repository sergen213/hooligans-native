#include "play/running.h"
#include "base/random.h"
#include "play/effects.h"
#include "match/session.h"
#include "play/game.h"
#include "play/loading.h"
#include "play/panels.h"
#include "play/popup.h"
#include "play/shop_fronts.h"
#include "play/sounds.h"
#include "ui/cells.h"
#include "ui/fonts.h"

namespace hgn::play {
ViewPort* construct_view_port(ViewPort* p) {
    space::construct_object(p, tables::kSpaceObject);
    base::construct_list(kProgram, &p->things);
    use_table(p, tables::kViewPort);
    p->things.table = port::place("hooligans", tables::kViewPortList);
    shown_part().value = guest::to_guest(p);
    return p;
}
void destruct_view_port(ViewPort* p) {
    base::destruct_object(kProgram, static_cast<base::Object*>(&p->things));
    space::destruct_object(p);
}

namespace running {
namespace {
constexpr auto kC = port::Convention::Cdecl;
constexpr auto kThis = port::Convention::Thiscall;
using logic::OrderPackage;
// ---- orders, packed by the simulation
template <class... A> using Pack = port::Original<OrderPackage*(int32_t, A...)>; // the first number is that of the player
constexpr Pack<int32_t, bool, bool> pack_selection{"hooligans", 0x433d62, kC}, pack_goto_thing{"hooligans", 0x433dd4, kC}, pack_attack{"hooligans", 0x433dce, kC}, pack_throw_brick{"hooligans", 0x433dc8, kC},
    pack_loot{"hooligans", 0x433dc2, kC}, pack_shoot{"hooligans", 0x433dbc, kC}, pack_get_dope{"hooligans", 0x433db0, kC}, pack_flirt{"hooligans", 0x433daa, kC}, pack_molotov{"hooligans", 0x433d9e, kC},
    pack_burgle{"hooligans", 0x433d86, kC}, pack_enter{"hooligans", 0x433d7a, kC}, pack_leave{"hooligans", 0x433d6e, kC}, pack_throw_turret{"hooligans", 0x433d68, kC};
constexpr Pack<uint8_t, bool, bool> pack_group{"hooligans", 0x433d5c, kC};
constexpr Pack<int32_t, int32_t, bool, bool> pack_goto{"hooligans", 0x433d56, kC}, pack_bomb{"hooligans", 0x433da4, kC}, pack_tear_gas{"hooligans", 0x433d98, kC}, pack_molotov_at{"hooligans", 0x433d92, kC},
    pack_baricade{"hooligans", 0x433d8c, kC};
constexpr Pack<bool, bool> pack_chant{"hooligans", 0x433db6, kC}, pack_rave{"hooligans", 0x433d80, kC};
constexpr Pack<int32_t> pack_add_to_group{"hooligans", 0x433d74, kC};
constexpr port::Original<bool()> compute{"hooligans", 0x433d50, kC};
constexpr port::Original<void()> plan_reinforcements{"hooligans", 0x433d4a, kC};
// ---- the lesson of the first mission: it hears everything and says whether the player may do it
template <class... A> using Tell = port::Original<bool(XIIISprite*, A...)>;
constexpr port::Original<XIIISprite*(void*, int32_t)> construct_tutorial{"hooligans", 0x4329c0, kThis};
constexpr port::Original<void(XIIISprite*)> stop_tutorial{"hooligans", 0x432e20, kThis};
constexpr Tell<> tell_begin{"hooligans", 0x433390, kThis};
constexpr Tell<int32_t> tell_frame{"hooligans", 0x4333f0, kThis}, tell_money{"hooligans", 0x433640, kThis};
constexpr Tell<int32_t, int32_t> tell_scroll{"hooligans", 0x4335c0, kThis};
constexpr Tell<uint32_t, uint32_t> tell_key{"hooligans", 0x4336b0, kThis};
constexpr Tell<int32_t, Thing*, int32_t, bool> tell_order{"hooligans", 0x433730, kThis};
constexpr Tell<int32_t, int32_t, uint32_t> tell_walk{"hooligans", 0x4337b0, kThis};
constexpr Tell<Thing*> tell_hover{"hooligans", 0x433830, kThis};
constexpr Tell<Thing*, uint32_t> tell_select{"hooligans", 0x4338a0, kThis};
constexpr Tell<int32_t, int32_t, int32_t, int32_t> tell_box{"hooligans", 0x433910, kThis};
// ---- settings, and what else the menu does
template <class R> using Setting = port::Original<R(XIIILevel*)>;
constexpr Setting<bool> shadows{"hooligans", 0x429880, kThis}, gore_shown{"hooligans", 0x429890, kThis};
constexpr Setting<double> effects_volume{"hooligans", 0x4298a0, kThis};
constexpr Setting<int32_t> usual_scroll_speed{"hooligans", 0x4298c0, kThis}, usual_game_speed{"hooligans", 0x4298d0, kThis};
constexpr port::Original<void(XIIILevel*, bool)> leave_match{"hooligans", 0x42c270, kThis};
// ---- cheats, music
#pragma pack(push, 1)
struct Cheats : XIIIPage {                        // HGCheat
    char typed[260];
    bool allowed;
    uint32_t unused;
};
#pragma pack(pop)
static_assert(sizeof(Cheats) == 0x25f);
constexpr port::Original<void(Cheats*, uint32_t)> tell_cheats{"hooligans", 0x419d40, kThis};
Cheats* cheats() { return variable<Cheats>(0x5451f8).get(); }
constexpr port::Original<bool(uint32_t, uint32_t)> play_cd_audio{"xiiigame", 0x10018bb0, kC};
constexpr port::Original<bool()> stop_cd_audio{"xiiigame", 0x10018ec0, kC}, pause_cd_audio{"xiiigame", 0x10018f00, kC};
constexpr port::Original<uint32_t()> playing_cd_audio{"xiiigame", 0x10018f60, kC};
constexpr port::Original<bool(int32_t, char*)> get_folder_name{"xiiigame", 0x10016db0, kC};
constexpr port::Original<bool(const char*, const char*, char*)> append_to_path{"xiiigame", 0x10018450, kC};

int32_t player() { return files()->player; }
int32_t level_number() { return guest::ref<int32_t>(guest::to_guest(menu()) + 0x10c); }
void give(OrderPackage* p) { game::give_order(p); }
void select_nothing_in_panel() { panels::show_info(panels::info(), nullptr, false); }
void show_in_panel(Thing* t) {
    panels::show_info(panels::info(), t, false);
    panels::refresh_info(panels::info());
}
template <class T, class Construct> T* make(Construct construct, uint32_t size = sizeof(T)) {
    auto* const object = guest::ptr<T>(allocate(size));
    return object ? construct(object) : nullptr;
}
template <class T> T* make_sprite(addr table) {
    return make<T>([table](T* s) {
        sprite::construct(s);
        use_table(s, table);
        return s;
    });
}
XIIIList* make_list() { return make<XIIIList>([](XIIIList* l) { return construct_xiii_list(kProgram, l); }); }
void play_next_track(RunningMission* m) {
    m->track = m->tracks[m->next_track];
    ++m->next_track;
    play_cd_audio(m->track, m->track);
}
} // namespace

// ---- begin and end ---------------------------------------------------------------------------------------------
RunningMission* construct(RunningMission* m) {
    mission::construct(m);
    use_table(m, tables::kRunningMission);
    m->steps_waited = 0;
    m->hovered.value = 0;
    m->box.value = 0;
    m->panels_hovered = 0;
    m->has_lost_connection = m->extension_was_open = m->music_begins = m->menu_is_open = false;
    m->closes_window = m->minimap_was_open = m->info_was_open = true;
    return m;
}
void on_populate(RunningMission* m) {
    m->has_lost_connection = false;
    m->waits_for_others = m->starts_music = true;
    window_corner() = {0, 0};
    window_size() = {engine()->screen_width, engine()->screen_height};
    mission::on_populate(m);
    view().value = guest::to_guest(make<View>([](View* v) {
        const Point size{loading::width(files()) * kTileSize, loading::height(files()) * kTileSize};
        space::construct_bounds(v, {0, 0}, size, tables::kSpaceBounds);
        v->first.value = v->parent.value = v->halves[0].value = v->halves[1].value = 0; // next_object stays as it is
        use_table(v, tables::kView);
        ViewPort* const p = make<ViewPort>([](ViewPort* o) { return construct_view_port(o); });
        v->port.value = guest::to_guest(p);
        p->insert_below(v);
        return v;
    }));
    view_port::show_window(view().get(), 0, 0, window_size().x, window_size().y);
    guest::ref<int32_t>(kProgram.at(0x5320b8)) = 160; // smallest part of the view that is divided
    variable<XIIIList>(0x5451e4).value = guest::to_guest(make_list());
    m->all_hovered.value = guest::to_guest(make_list());
    XIIIFontNode* const digits = font::add(engine()->fonts.get(), program_text(0x529c20), 14, 6, 2, -1);
    m->digits.value = guest::to_guest(digits);
    font::load_plain(digits, '0', '9');
    for (const uint8_t letter : {':', 'K', 'M'}) font::load_plain(digits, letter, 0);
    mission::create_selector(m, loading::width(files()) * kTileSize, loading::height(files()) * kTileSize);

    const auto add = [](addr place, XIIIList* parent, auto* child) {
        variable<XIIIList>(place).value = guest::to_guest(child);
        parent->append(child);
        child->populate();
        return child;
    };
    auto* const minimap = make<MiniMap>([](MiniMap* n) { return panels::construct_minimap(n, 96, 96); });
    variable<MiniMap>(0x545240).value = guest::to_guest(minimap);
    panels::set_map(minimap, files()->minimap.get(), loading::width(files()) * 2, loading::height(files()) * 4);
    minimap->populate();
    add(0x5451ec, m, make<MessageWindow>([](MessageWindow* n) {
        construct_cell(kProgram, n);
        use_table(n, tables::kMessageWindow);
        n->unused = 0;
        return n;
    }));
    add(0x5451cc, m, make<ShortcutPanel>([](ShortcutPanel* p) {
        construct_cell(kProgram, p);
        p->is_open = true;
        p->font.value = p->opens.value = p->closes.value = 0;
        use_table(p, tables::kShortcutPanel);
        p->open_at = p->closed_at = {0, 0};
        p->open_width = 14;
        p->closed_width = 11;
        p->closed_height = p->open_height = 32;
        p->shortcuts.value = 0;
        return p;
    }));
    auto* const map_panel = add(0x5451d0, m, make<MiniMapPanel>([](MiniMapPanel* p) { return panels::construct_minimap_panel(p, nullptr); }));
    constexpr uint32_t kInfoPanel = 0x116;
    add(0x5451d8, m, make<XIIICell>([&](XIIICell* p) { return panels::construct_info(p, map_panel); }, kInfoPanel));
    auto* const extension = add(0x5451d4, m, make<ExtensionPanel>([&](ExtensionPanel* p) { return panels::construct_extension(p, nullptr, m->digits.get()); }));
    extension->close();
    shop_fronts::clear(shop_fronts::all());
    shop_fronts::make_signs(shop_fronts::all());
    add(0x5451f0, m, make<WaitWindow>([](WaitWindow* n) { return panels::construct_wait_window(n); }))->prevent_animation();
    auto* const mark = make_sprite<TargetMark>(tables::kTargetMark);
    variable<TargetMark>(0x5451c4).value = guest::to_guest(mark);
    layers::add_sprite(thing_layer().get(), mark);
    mark->populate();
    constexpr uint32_t kTutorial = 0xed;
    auto* const lesson = make<XIIISprite>([](XIIISprite* s) { return construct_tutorial(s, 1); }, kTutorial);
    variable<XIIISprite>(0x5451e8).value = guest::to_guest(lesson);
    desktop()->append(lesson);
    const bool is_first_mission = game::the()->alone && !level_number();
    if (is_first_mission && !*game::the()->saved_path) lesson->populate();

    auto* const cell = make<XIIICell>([](XIIICell* c) { return construct_cell(kProgram, c); });
    m->interface_cell.value = guest::to_guest(cell);
    m->append(cell);
    cell->populate();
    call(cell, XIIICell::kSetBounds, 0, 0, engine()->screen_width, engine()->screen_height);
    add(0x5451e0, cell, make<PopupMenu>([](PopupMenu* p) { return popup::construct(p); }));
    add(0x5451c8, cell, make_sprite<MousePointer>(tables::kMousePointer));
    auto* const box = make<BoxSelector>([](BoxSelector* b) {
        space::construct_object(b, tables::kSpaceObject);
        use_table(b, tables::kBoxSelector);
        b->mode = kOnly;
        return b;
    });
    m->box.value = guest::to_guest(box);
    box->insert_below(view().get());
    auto* const cheat = make<Cheats>([](Cheats* c) {
        construct_page(kProgram, c);
        use_table(c, tables::kCheats);
        c->allowed = true;
        c->typed[0] = 0;
        return c;
    });
    variable<Cheats>(0x5451f8).value = guest::to_guest(cheat);
    cell->append(cheat);
    const port::Temporary<Color> purple;
    *purple = {255, 0, 255};
    const int32_t width = engine()->screen_width;
    cheat->create(width - 200, 10, 200, 50, &*purple, font::add(engine()->fonts.get(), program_text(0x529c18), 9, 3, 1, -1), true);
    call(cheat->paper.get(), XIIIGraphicNode::kSetDefaultSourceKey);
    m->unknown_e2.value = guest::to_guest(make_list());
    auto* const counters = make<TeamCounters>([&](TeamCounters* t) { return panels::construct_counters(t, m->interface_cell.get()); });
    variable<TeamCounters>(0x5451dc).value = guest::to_guest(counters);
    panels::create_counters(counters);
    game::start_mission(game::the());

    m->next_track = 0;
    base::Random random(kProgram);
    for (int32_t i = 0; i < RunningMission::kTracks; ++i)
        do m->tracks[i] = uint32_t(random.between(5, 9)); while (i && m->tracks[i] == m->tracks[i - 1]);
    if (auto* const crowd = static_cast<XIIIMediaNode*>(m->sounds->add_loaded(program_text(0x529c10))); crowd && crowd->data) crowd->play(nullptr);
    tell_begin(panels::tutorial());
    if (is_first_mission && *game::the()->saved_path) plan_reinforcements();
    m->has_ended = 0;
}
void on_free(RunningMission* m) {
    mission::on_free(m);
    destroy(m->all_hovered);
    destroy(variable<XIIIList>(0x5451e4));
    destroy(view());
    destroy(m->unknown_e2);
    engine()->hide_cursor();
    for (const addr place : {0x5451c4u, 0x5451c8u, 0x5451ccu, 0x5451d0u, 0x5451d4u, 0x5451d8u, 0x5451e0u, 0x5451e8u}) variable<XIIIObject>(place).value = 0;
    m->steps_waited = 0;
    m->hovered.value = 0;
    m->box.value = 0;
    m->panels_hovered = 0;
    stop_cd_audio();
}
void on_pause_audio(RunningMission*) {
    MediaList::freeze(files()->sounds.get());
    pause_cd_audio();
}
bool create_engine() {
    constexpr uint32_t kSize = 0x253;
    auto* const e = make<XIIIEngine>([](XIIIEngine* n) {
        construct_engine(kProgram, n);
        use_table(n, tables::kEngine);
        return n;
    }, kSize);
    variable<XIIIEngine>(0x545210).value = guest::to_guest(e);
    return port::Original<bool(XIIIEngine*)>{"hooligans", 0x450ef0, kC}(e); // populate_list
}
bool destroy_engine() {
    const bool done = port::Original<bool()>{"hooligans", 0x450f10, kC}();
    variable<XIIIEngine>(0x545210).value = 0;
    return done;
}

// ---- each step ---------------------------------------------------------------------------------------------------
void do_select_frame(RunningMission* m) {
    const bool alone = game::the()->alone;
    if (!alone && m->has_lost_connection) {
        game::open_page(false, 1, 49, 22);
        m->has_lost_connection = false;
        return;
    }
    auto& music_begins = guest::ref<bool>(kProgram.at(0x5451b8));
    auto& steps_until_music = guest::ref<int32_t>(kProgram.at(0x5451bc));
    auto& steps_until_check = guest::ref<int32_t>(kProgram.at(0x5451c0));
    constexpr int32_t kCheck = 20;
    if (m->starts_music) {
        music_begins = true;
        steps_until_music = 0;
        steps_until_check = kCheck;
        m->starts_music = false;
    }
    WaitWindow* const window = panels::wait_window();
    if (!match::run_step(m->step)) {
        constexpr int32_t kPatience = 24;
        if (++m->steps_waited > kPatience && !window->is_waiting) panels::begin_waiting(window);
        if (m->waits_for_others) panels::begin_waiting(window);
        m->waits_for_others = false;
    } else {
        if (window->is_waiting) panels::end_waiting(window);
        m->steps_waited = 0;
        m->menu_is_open = popup::menu() && !popup::menu()->hidden;
        if (tell_frame(panels::tutorial(), m->step)) {
            if (alone) mission::run_opponents();
            mission::do_select_frame(m);
            ++guest::ref<int32_t>(kProgram.at(0x5451fc));
            compute();
            panels::step(panels::extension());
            const int32_t level = level_number();
            if (!alone || level == 3 || level == 5 || level == 9) {
                panels::show_counters(panels::counters());
                panels::refresh_counters(panels::counters());
                m->closes_window = true;
            }
        }
    }
    constexpr int32_t kSilence = 16;
    if (!music_begins) {
        if (steps_until_check >= 0) {
            --steps_until_check;
        } else {
            if (m->track != playing_cd_audio()) {
                play_next_track(m);
                if (m->next_track >= RunningMission::kTracks) m->next_track = 0;
            }
            steps_until_check = kCheck;
        }
    } else if (steps_until_music == kSilence) {
        m->music_begins = true;
        pause_cd_audio();
        play_next_track(m);
        ++steps_until_music;
        music_begins = false;
    } else {
        ++steps_until_music;
    }
    if (!m->has_ended || ++m->has_ended < 3) return;
    game::open_page(true, 2, 49, m->won ? 13 : 14);
    m->has_ended = 0;
}
void on_scrolled(RunningMission*, int32_t, int32_t) {
    panels::show_view(panels::minimap_panel(), view().get());
    popup::hide(popup::menu());
}
void look_at(RunningMission* m, int32_t x, int32_t y) {
    if (!tell_scroll(panels::tutorial(), x, y)) return;
    mission::look_at(m, x, y);
    on_scrolled(m, x, y);
}

// ---- mouse -------------------------------------------------------------------------------------------------------
namespace click {
constexpr uint32_t kLeft = 1, kRight = 2, kDown = 4, kShift = 8, kControl = 16, kAlt = 32, kDouble = 64, kFast = 128;
}
namespace {
void set_menu_to_mouse() {
    const Point p = cursor_position();
    popup::menu()->set_location(p.x, p.y);
}
} // namespace
bool click_ground(RunningMission* m, int32_t x, int32_t y, uint32_t flags) {
    if (m->menu_is_open || !(flags & click::kRight)) return false;
    PopupMenu* const menu = popup::menu();
    if (!menu->hidden) {
        popup::hide(menu);
        return false;
    }
    if (flags & click::kDown) {
        set_menu_to_mouse();
        const Point p = middle_of_cell(x, y);
        popup::open(menu, p.x, p.y, nullptr);
        return false;
    }
    if (loading::is_free(files(), uint32_t(x), uint32_t(y))) {
        if (!tell_walk(panels::tutorial(), x, y, flags)) return true;
        if (OrderPackage* const p = pack_goto(player(), x, y, bool(flags & click::kShift), bool(flags & click::kControl))) {
            target_mark::show(target_mark::the(), x, y);
            give(p);
            return true;
        }
    }
    popup::cancel(menu);
    return false;
}
void select_unit(RunningMission*, Thing* t, int32_t how) {
    const int32_t number = t ? int32_t(t->info->number) : 0;
    if (!t) how = kOnly;
    give(how >= kOnly && how <= kTakeAway ? pack_selection(player(), number, how != kOnly, how != kTakeAway) : nullptr);
}
namespace {
bool click_left(RunningMission* m, Thing* t, uint32_t flags) {
    if (flags & click::kDown) return false;
    const int32_t how = flags & click::kShift ? kAdd : flags & click::kControl ? kTakeAway : kOnly;
    if (!tell_select(panels::tutorial(), t, flags)) return true;
    if (const int32_t kind = t->building_kind()) {
        constexpr int32_t kNotShown = 8;
        if (kind != kNotShown) show_in_panel(t);
        return false;
    }
    const int32_t owner = t->info->owner;
    if (t->is_unit() && owner) {
        if (owner != player() || t->info->picture == 3) {
            show_in_panel(t);
            return true;
        }
        if (flags & (click::kDouble | click::kFast)) { // the whole group
            const auto group = uint8_t(thing::group_of(t));
            OrderPackage* const p = flags & click::kControl ? pack_group(player(), group, true, false) : pack_group(player(), group, bool(flags & click::kShift), true);
            if (!p) return false;
            give(p);
            select_nothing_in_panel();
            return true;
        }
        if (flags & click::kAlt) mission::look_at_thing(m, t);
        else select_unit(m, t, how);
        return true;
    }
    if (!t->is_vehicle()) return false;
    if (owner == player()) select_unit(m, thing::driver(t), how);
    show_in_panel(t);
    return false;
}
bool click_right(RunningMission* m, Thing* t, uint32_t flags) {
    if (flags & click::kDouble) return false;
    if (flags & click::kDown) {
        const bool is_object = !t->is_unit() && !t->building_kind() && !t->is_vehicle();
        constexpr int32_t kTurret = 14;
        if (is_object && !thing::usual_command(t) && !thing::can_be_target(t, kPush) && !thing::can_be_target(t, kAttack) && !thing::can_be_target(t, kPushBack) && t->info->building_kind != kTurret) {
            Point p = cursor_position();
            p.x += kCellWidth / 2 + tile_layer()->offset_x;
            p.y += kCellHeight / 2 + tile_layer()->offset_y;
            call<bool>(m, MissionLevel::kClickGround, p.x / kCellWidth, p.y / kCellHeight, flags);
            return false;
        }
        set_menu_to_mouse();
        popup::open(popup::menu(), 0, 0, t);
        return true;
    }
    if (!tell_select(panels::tutorial(), t, flags)) return true;
    const Command command = thing::usual_command(t);
    if (!command) return false;
    give_order(m, command, t, 0, 0, bool(flags & click::kShift), bool(flags & click::kControl), 0);
    popup::cancel(popup::menu());
    return true;
}
} // namespace
bool click_thing(RunningMission* m, Thing* t, uint32_t flags) {
    if (m->menu_is_open || t->is_out_of_play()) return false;
    if (flags & click::kRight) return click_right(m, t, flags);
    return flags & click::kLeft && click_left(m, t, flags);
}
void give_order(RunningMission*, int32_t command, Thing* target, int32_t x, int32_t y, bool later, bool fast, int32_t direction) {
    const int32_t who = player(), t = target ? int32_t(target->info->number) : 0;
    if (!tell_order(panels::tutorial(), command, target, later, fast)) return;
    x /= kCellWidth;
    y /= kCellHeight;
    constexpr int32_t kPolice = 3;
    give([&]() -> OrderPackage* {
        switch (command) {
        case kSelect: return pack_selection(who, t, later, true);
        case kGoTo: return pack_goto_thing(who, t, later, fast);
        case kAttack: return pack_attack(who, t, later, fast || target->is_unit());
        case kThrowBrick: return pack_throw_brick(who, t, later, fast);
        case kLoot: case kLootInside: return pack_loot(who, t, later, fast);
        case kShoot: return pack_shoot(who, t, later, fast);
        case kChant: return pack_chant(who, later, false);
        case kGetDope: return pack_get_dope(who, t, later, false);
        case kFlirt: return pack_flirt(who, t, later, false);
        case kBomb: return t ? pack_bomb(who, t, later, fast, false) : pack_bomb(who, x, y, later, fast); // the thing and `later` are taken for a place, a fault of the original
        case kMolotov: return t ? pack_molotov(who, t, later, fast) : who == kPolice ? pack_tear_gas(who, x, y, later, fast) : pack_molotov_at(who, x, y, later, fast);
        case kHijack: case kEnter: return pack_enter(who, t, later, fast);
        case kPush: return pack_baricade(who, t, direction, later, false);
        case kPushBack: return pack_baricade(who, t, 0, later, false);
        case kBurgle: return pack_burgle(who, t, later, fast);
        case kRave: return pack_rave(who, later, false);
        case kLeave: return pack_leave(who, t, later, fast);
        case kAddToGroup: return pack_add_to_group(who, t);
        case kRunOver: return pack_attack(who, t, later, false);
        case kThrowTurret: return pack_throw_turret(who, t, later, fast);
        default: return nullptr;
        }
    }());
}
bool hover(RunningMission* m, Thing* t, bool on) {
    const auto take_front = [m](Thing* other) { if (!m->hovered || m->hovered->info->y < other->info->y) m->hovered.value = guest::to_guest(other); };
    if (!on) {
        for (XIIINode *n = m->all_hovered->first.get(), *next; n; n = next) {
            next = n->next.get();
            if (panels::thing_of(n) == t) destroy_object(n);
        }
        if (m->hovered.get() == t) {
            m->hovered.value = 0;
            for (const XIIINode* n = m->all_hovered->first.get(); n; n = n->next.get()) take_front(panels::thing_of(n));
        }
    } else if (!t->is_out_of_play()) {
        XIIINode* const n = make<XIIINode>([](XIIINode* o) { return construct_xiii_node(kProgram, o); });
        m->all_hovered->append(n);
        call(n, XIIINode::kSetData, t);
        take_front(t);
    }
    if (m->panels_hovered || !panels::tutorial() || !tell_hover(panels::tutorial(), m->hovered.get())) return true;
    MousePointer* const p = pointer::the();
    Thing* const front = m->hovered.get();
    pointer::select(p, front ? thing::usual_command(front) : Command{});
    if (const int32_t money = front && front->is_building() ? int32_t(static_cast<const logic::BuildingInfo&>(*front->info).money) : 0) {
        struct Text { char text[32]; };
        const port::Temporary<Text> text;
        std::snprintf(text->text, sizeof(Text), "$%d", money);
        pointer::show_text(p, text->text);
        return true;
    }
    pointer::show_text(p, nullptr);
    return true;
}
void enter_panel(RunningMission* m) {
    if (!m->panels_hovered) pointer::select(pointer::the(), 0);
    ++m->panels_hovered;
}
void leave_panel(RunningMission* m) {
    if (--m->panels_hovered > 0) return;
    m->panels_hovered = 0;
    pointer::select(pointer::the(), m->hovered ? thing::usual_command(m->hovered.get()) : Command{});
}

// ---- the rectangle around people ------------------------------------------------------------------------------------
bool select_rectangle(RunningMission* m, int32_t left, int32_t top, int32_t width, int32_t height, uint32_t keys) {
    if (!tell_box(panels::tutorial(), left, top, width, height)) return true;
    BoxSelector* const box = m->box.get();
    set_box(box, left, top, width, height);
    box->mode = keys & click::kControl ? kTakeAway : keys & click::kShift ? kAdd : kOnly;
    if (box->node) box->node->root()->show_to(box);
    select_nothing_in_panel();
    return true;
}
void set_box(BoxSelector* b, int32_t left, int32_t top, int32_t width, int32_t height) {
    b->place = {left, top};
    b->size = {width, height};
    b->is_first = true;
}
bool see(BoxSelector* b, SpaceObject* o) {
    Thing* const t = object_cast<Thing>(o);
    if (!t || !t->is_unit() || t->container) return false;
    const Point at = middle_of_cell(t->info->x, t->info->y);
    if (b->place.x > at.x || b->place.x + b->size.x < at.x || b->place.y > at.y || b->place.y + b->size.y < at.y) return false;
    select_unit(mission(), t, b->mode ? b->mode : b->is_first ? kOnly : kAdd);
    if (!b->mode) b->is_first = false;
    return true;
}

// ---- keys --------------------------------------------------------------------------------------------------------------
namespace {
constexpr uint32_t kEscape = 0x1b, kSpace = 0x20, kLeftKey = 0x25, kUpKey = 0x26, kRightKey = 0x27, kDownKey = 0x28, kF2 = 0x71, kF3 = 0x72, kF8 = 0x77, kBackquote = 0xc0;
constexpr int32_t kKeyScroll = 4;                 // the keys have the upper bits of `scrolls`
int32_t direction_of(uint32_t key) { return kKeyScroll + (key == kLeftKey ? MissionLevel::kToLeft : key == kUpKey ? MissionLevel::kUp : key == kRightKey ? MissionLevel::kToRight : MissionLevel::kDown); }
void select_leader(RunningMission* m, int32_t place, uint32_t flags) { // of the own ones, from the left
    const XIIIObjects* const all = panels::shortcuts()->shortcuts.get();
    const auto* const s = place >= 0 && place < all->array.count ? static_cast<const Shortcut*>(static_cast<XIIIObject*>(all->items()[place].get())) : nullptr;
    Thing* const t = s ? s->thing.get() : nullptr;
    if (!t) return;
    const auto group = uint8_t(thing::group_of(t));
    if (!group) return;
    OrderPackage* p;
    if (flags & click::kAlt) {                    // the selected ones join his group
        give_order(m, kAddToGroup, t, 0, 0, false, false, 0);
        if (!(flags & (click::kDown | click::kShift))) return;
        p = pack_group(player(), group, bool(flags & click::kDown), true);
    } else if (flags & (click::kDown | click::kShift)) {
        p = pack_group(player(), group, true, bool(flags & click::kDown));
    } else {
        if (t->selection) mission::look_at_thing(m, t);
        p = pack_group(player(), group, false, true);
    }
    if (!p) return;
    give(p);
    select_nothing_in_panel();
}
void switch_panels(RunningMission* m) {
    Panel *const map = panels::minimap_panel(), *const info = static_cast<Panel*>(panels::info());
    ExtensionPanel* const extension = panels::extension();
    const bool is_extension_open = extension->is_open && !extension->opened_itself;
    if (map->is_open || info->is_open || is_extension_open) {
        m->minimap_was_open = map->is_open;
        m->info_was_open = info->is_open;
        m->extension_was_open = is_extension_open;
        map->close();
        info->close();
        extension->close();
        return;
    }
    const auto restore = [](Panel* p, bool was_open) { was_open ? p->open() : p->close(); };
    restore(map, m->minimap_was_open);
    restore(info, m->info_was_open);
    restore(extension, m->extension_was_open);
}
void load_quick_save() {
    struct Path { char text[260]; };
    const port::Temporary<Path> path;
    get_folder_name(1, path->text);
    append_to_path(path->text, program_text(0x52a004), path->text);
    game::load(game::the(), path->text);
}
} // namespace
bool on_key(RunningMission* m, uint32_t key, uint32_t flags, bool down) {
    const bool is_arrow = key >= kLeftKey && key <= kDownKey;
    if (!down) {
        if (is_arrow) call(m, MissionLevel::kStopScroll, direction_of(key));
        return is_arrow;
    }
    const bool alone = game::the()->alone;
    if (flags & click::kShift && alone) tell_cheats(cheats(), key);
    if (!tell_key(panels::tutorial(), key, flags)) return true;
    if (is_arrow) {
        call(m, MissionLevel::kStartScroll, direction_of(key));
        return true;
    }
    if (key >= '1' && key <= '9') {
        select_leader(m, int32_t(key - '1'), flags);
        return true;
    }
    switch (key) {
    case kEscape: leave_match(menu(), false); return true;
    case '0': if (flags & click::kDown) layers::switch_frames(thing_layer().get()); return true; // for developers
    case 'T': if (!(flags & (click::kDown | click::kShift | click::kAlt)) && !alone) panels::open_chat(panels::extension()); return true;
    case kF2: return true;                        // the original only puts a path together here
    case kF3: load_quick_save(); return true;
    case kSpace: switch_panels(m); return false;
    case kF8: stop_tutorial(panels::tutorial()); return false;
    case kBackquote: {                            // everybody, or nobody
        constexpr uint8_t kAll = 255;
        const bool takes_away = flags & (click::kControl | click::kLeft);
        if (OrderPackage* const p = pack_group(player(), kAll, takes_away, !takes_away)) {
            give(p);
            select_nothing_in_panel();
        }
        return false;
    }
    default: return false;
    }
}

// ---- numbers and settings -------------------------------------------------------------------------------------------
void set_money(RunningMission* m, int32_t money) {
    m->money = money;
    if (panels::tutorial()) tell_money(panels::tutorial(), money);
    if (panels::minimap_panel()) panels::show_money(panels::minimap_panel(), money);
}
void set_points(RunningMission*, int32_t points) { panels::show_points(panels::extension(), points); }
void set_lost_connection(RunningMission* m, bool lost) { m->has_lost_connection = lost; }
bool shows_shadows(RunningMission*) { return shadows(menu()); }
bool shows_gore(RunningMission*) { return gore_shown(menu()); }
double volume(RunningMission*) { return effects_volume(menu()); }
int32_t scroll_speed(RunningMission*) {
    const int32_t speed = usual_scroll_speed(menu());
    return scaled_scroll ? scaled_scroll(speed) : speed;
}
int32_t game_speed(RunningMission*) { return usual_game_speed(menu()); }
} // namespace running
} // namespace hgn::play
