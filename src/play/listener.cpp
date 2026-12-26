// HGEventListener: what happens in the simulation is shown on the screen.
#include "play/listener.h"
#include "play/info.h"
#include "base/debug.h"
#include "play/game.h"
#include "play/loading.h"
#include "play/panels.h"
#include "play/resources.h"
#include "play/running.h"
#include "play/shop_fronts.h"
#include "play/sounds.h"
#include <cstdlib>

namespace hgn::play::listener {
namespace {
constexpr int32_t kPub = 3;                       // Thing::building_kind()
constexpr port::Original<void(XIIILevel*, int32_t, int32_t)> set_objectives{"hooligans", 0x42fc30};
bool is_own(const Thing* t) { return t->info->owner == files()->player; }
logic::GroundMap* ground(const Thing* t) { return t->info->ground.get(); }
Thing* find(int32_t number) { return mission::find_thing(the_mission(), number); }
void say(Thing* t, sounds::What what) { sounds::say(sounds::speech(), t, what); }
void refresh_when_shown(const Thing* container) {
    if (!info_panel::panel()->chosen || info_panel::panel()->chosen.get() == container) info_panel::refresh(info_panel::panel());
}
void mark_pub(const Thing* t) { shop_fronts::add(shop_fronts::all(), t->info->x, t->info->y, t->info->owner, t->info->direction); }
} // namespace
XIIINode* construct(XIIINode* n) {
    construct_xiii_node(kProgram, n);
    use_table(n, tables::kListenerBase);
    XIIINode::Own::set_name(n, program_text(0x528b28));
    use_table(n, tables::kListener);
    XIIINode::Own::set_name(n, program_text(0x528b10));
    return n;
}
void on_map(XIIINode*, logic::KnowledgeMap* cells) { loading::set_cells(files(), cells); }
void on_thing(XIIINode*, ThingInfo* info, const char* resource) {
    ++guest::ref<int32_t>(kProgram.at(0x5450c0));
    ThingResource* const r = resources::use(resources::of_mission(), resource);
    if (!r) return debug("(INT) Couldn't find resource {}\n", resource);
    auto* const t = guest::ptr<Thing>(allocate(sizeof(Thing)));
    if (t) thing::construct(t, info, r);
    const int32_t x = t->info->x, y = t->info->y;
    const uint8_t direction = t->info->direction;
    const uint32_t color = thing::color(t);
    mission::add_thing(the_mission(), t);
    t->show(false);
    thing::act(t, x, y, direction, guest::ptr<Move>(t->info->action.value));
    if (int32_t(color) > 0) panels::add_to_minimap(panels::minimap(), x, y, direction, ground(t), color);
    if (t->is_leader() && is_own(t) && panels::shortcuts()) panels::add_shortcut(panels::shortcuts(), t);
    if (panels::tutorial()) panels::tutorial_arrived(panels::tutorial(), t);
    if (t->building_kind() == kPub && t->info->owner) mark_pub(t);
}
void on_action(XIIINode*, int32_t number, const logic::MoveStep* step) {
    Thing* const t = find(number);
    if (!t) return debug("(INT)(EventAction) Thing {} not found\n", number);
    const int32_t color = int32_t(thing::color(t));
    auto* const move = guest::ptr<Move>(step->move.value);
    const Point to{step->x, step->y};
    const uint8_t direction = uint8_t(step->direction);
    const ThingInfo* const i = t->info.get();
    if (color >= 0) panels::remove_from_minimap(panels::minimap(), i->x, i->y, i->direction, ground(t));
    thing::act(t, i->x, i->y, i->direction, move);
    if (color >= 0 && (i->health < 0.0f || i->health > 0.0f)) panels::add_to_minimap(panels::minimap(), to.x, to.y, direction, ground(t), uint32_t(color));
    if (info_panel::panel()->chosen.get() == t) info_panel::refresh(info_panel::panel());
    constexpr int32_t kFall = 15, kTakeDope = 17, kBurn = 2;
    if (t->is_unit()) {
        if (move->number == kFall && !(i->health > 0.0f)) say(t, sounds::kDies);
        if (move->number == kTakeDope) say(t, sounds::kTakesDope);
    }
    if (t->building_kind() == kPub && move->number == kBurn) shop_fronts::remove(shop_fronts::all(), i->x, i->y, i->owner);
    if (panels::tutorial()) panels::tutorial_moved(panels::tutorial(), t, step);
}
void on_enter(XIIINode*, int32_t number, int32_t container) {
    Thing* const t = find(number);
    if (!t) return debug("(INT)(EventEnter)Thing {} not found\n", number);
    Thing* const to = find(container);
    if (!to) return debug("(INT)(EventEnter)Container {} not found\n", container);
    if (to->building_kind() == kPub) mark_pub(to);
    constexpr int32_t kEntering = 9;
    if (!thing::has_guests(to) && t->action == kEntering && !(t->is_unit() && t->info->status & logic::status::kArrested)) say(t, sounds::kEnters);
    thing::add_content(to, t);
    thing::set_container(t, to);
    t->show(false);
    refresh_when_shown(to);
    if (panels::tutorial()) panels::tutorial_entered(panels::tutorial(), t, to, true);
}
void on_exit(XIIINode*, int32_t number, int32_t container) {
    Thing* const t = find(number);
    if (!t) return debug("(INT)(EventExit)Thing {} not found\n", number);
    Thing* const from = find(container);
    if (!from) return debug("(INT)(EventExit)Container {} not found\n", container);
    thing::remove_content(from, t);
    thing::set_container(t, nullptr);
    t->show(true);
    refresh_when_shown(from);
    if (panels::tutorial()) panels::tutorial_entered(panels::tutorial(), t, from, false);
    if (t->selection) info_panel::refresh(info_panel::panel());
}
void on_speech(XIIINode*, int32_t, int32_t number, int32_t what, int32_t value) {
    constexpr int32_t kPlan = 3, kAlarm = 8, kText = 20, kObjective = 21;
    if (what == kText) return panels::show_speech(panels::extension(), value);
    if (what == kObjective) return set_objectives(menu(), number, value);
    Thing* const t = find(number);
    if (!t) return;
    if (what == kPlan && is_own(t)) switch (value) {
        case 5: say(t, sounds::kMoves); break;
        case 8: say(t, sounds::kFights); break;
        case 10: say(t, sounds::kThrows); break;
        case 15: say(t, sounds::kLoots); break;
    }
    if (what != kAlarm) return;
    auto* const alarm = static_cast<Sound2D*>(files()->sounds->add_loaded(program_text(0x528e08)));
    if (alarm) alarm->play_at(t->info->x * kCellWidth, t->info->y * kCellHeight, 1, nullptr);
}
void on_selection(XIIINode*, int32_t player, int32_t number, bool on) {
    if (player != files()->player) return;
    Thing* const t = find(number);
    if (!t) return debug("(INT) Selected unknown unit {}\n", number);
    thing::set_selected(t, on);
    if (on) {
        if (!t->selection) {
            auto* const n = guest::ptr<XIIINode>(allocate(sizeof(XIIINode)));
            if (n) construct_xiii_node(kProgram, n);
            call(n, XIIINode::kSetData, t);
            panels::selected()->append(n);
            t->selection.value = guest::to_guest(n);
        }
        say(t, sounds::kSelected);
    } else if (XIIINode* const n = t->selection.get()) {
        panels::selected()->remove(n);
        destroy_object(n);
        t->selection.value = 0;
    }
    if (!info_panel::panel()) return;
    if ((!t->container || info_panel::panel()->chosen.get() != t->container.get()) && (!t->is_out_of_play() || on)) info_panel::show(info_panel::panel(), nullptr, false);
    info_panel::refresh(info_panel::panel());
}
void on_blood(XIIINode*, int32_t x, int32_t y, float part, int16_t sort) { gore::add(the_mission(), x, y, sort, part); }
void on_effect(XIIINode*, int32_t x, int32_t y, uint32_t strength, int32_t kind) { mission::add_effect(the_mission(), x, y, strength, kind); }
void on_value(XIIINode*, int32_t player, int32_t which, int32_t value) {
    if (player != files()->player) return;
    switch (which) {
    case 1:
        call(the_mission(), MissionLevel::kSetMoney, value);
        if (info_panel::panel()->chosen && info_panel::panel()->chosen->building_kind()) info_panel::refresh(info_panel::panel());
        break;
    case 2: panels::show_points(panels::extension(), value); break;
    case 18: panels::show_value(panels::extension(), value); break;
    }
}
void on_throw(XIIINode*, int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y, int32_t kind) { mission::add_projectile(the_mission(), from_x, from_y, to_x, to_y, kind); }
void on_end(XIIINode*, int32_t player, bool won, int32_t) {
    if (player != game::the()->own_number) return;
    if (game::the()->alone) {
        game::open_page(true, 2, 49, won ? 13 : 14);
        return;
    }
    auto* const m = running::mission();
    m->has_ended = 1;
    m->won = won;
}
void on_goals(XIIINode*, int32_t, int32_t goals, int32_t) { panels::set_goals(panels::extension(), goals); }
void on_script(XIIINode*, int32_t, const char* text) { // orders of the mission file: S1_..., P..., C...
    switch (*text) {
    case 'S': panels::show_message(panels::extension(), text + 4, text[2] - '0'); break;
    case 'P':
        if (game::the()->own_number == 1) game::open_page(true, 2, 49, 8);
        else panels::pause(panels::wait_window());
        break;
    case 'C': call(variable<XIIIEngine>(0x545210).get(), XIIIEngine::kSelectLevel, the_mission()); break;
    }
}
} // namespace hgn::play::listener
