// Texts that the developers could show for a thing.
#include "logic/describe.h"
#include "logic/characters.h"
#include "logic/world.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <format>

namespace hgn::logic {
namespace {
constexpr const char* kPlanNames[] = {            // in the order of Action, with the orders in between
    "unk", "cancel", "hold", "selection", "groupselection", "goto", "fuckoff", "gotothing", "attack", "shoot", "throw", "molotov", "pickup", "subthrow", "enter", "loot", "getmoney", "leave", "chant",
    "baricade", "get dope", "burgle", "bomb", "berserk", "flirt", "hijack", "rave", "patroll", "addtogroup", "spawn", "group", "flee", "panic", "bored", "arrested", "jailed", "buy unit", "give beer",
    "buy whore", "buy suit", "buy dope selection", "buy dope leader", "buy pleasure selection", "buy pleasure unit", "upgrade selection", "upgrade unit", "buy ammo", "ambient", "investigate",
    "invest unit", "cordon", "stand-by", "Charge", "assistance", "teargas", "arrest", "join rave", "run away!!!", "OrderPassOut", "positioned molotov", "turret", "bring in"
};
static_assert(std::size(kPlanNames) == size_t(Action::BringIn) + 1);
const char* text_of(const char* text) { return text ? text : "(null)"; }
// The original's library rounds halves away from zero, ours to an even digit: 0.125 is 0.13 there and 0.12 here.
template <int kDigits> std::string number(float v) {
    static constexpr long double kScale = kDigits == 2 ? 1e2L : kDigits == 3 ? 1e3L : 1e6L;
    char text[64];
    std::snprintf(text, sizeof text, "%.*f", kDigits, std::isfinite(v) ? double(std::round(v * kScale) / kScale) : double(v));
    return text;
}
void add(char* out, const std::string& text) { std::memcpy(out + std::strlen(out), text.c_str(), text.size() + 1); }
std::string line(const char* what, const Plan& p) { return std::format("-{}->{} mot={}, p1={},p2={}\n", what, kPlanNames[p.action], number<6>(p.motivation), p.target, p.detail); }
} // namespace

void write_text(char* out, const std::string& text) { std::memcpy(out, text.c_str(), text.size() + 1); }

// ---- units ----------------------------------------------------------------------------------------------
void describe_unit(const Unit* u, char* out) {
    std::string text = u->move ? line("current", *u->move) : "===NO MOVE?===\n";
    for (const Plan* p = &const_cast<Unit*>(u)->plan.current(); p && Action(p->action) != Action::None; p = p->next.get()) text += line("plan", *p);
    write_text(out, text);
}
void describe_police(const Police* u, char* out) {
    describe_unit(u, out);
    add(out, std::format(" -- plisie: thr:{}, worst:{}({}), cnt:{}\n", number<2>(u->threat), u->worst_unit, number<2>(u->worst_value), u->crimes));
}
void describe_chick(const Chick* u, char* out) {
    write_text(out, std::format("chick grade{} flirted {} of {}\n", u->clothes, u->flirts, u->most_flirts));
    describe_unit(u, out + std::strlen(out));
}
void describe_hooligan(const Hooligan* u, char* out) {
    const UnitInfo& i = u->unit();
    const char* const what = i.ammo != 0 ? text_of(things_world()->weapons->hit[int32_t(UnitKind::Hooligan)][i.weapon]->name.get()) : "throwing things";
    write_text(out, std::format("Hooligan with {} {}\n", i.ammo, what));
    describe_unit(u, out + std::strlen(out));
}

// ---- records --------------------------------------------------------------------------------------------
void describe_record(const ThingInfo* i, char* out) {
    port::virtual_call<void>(world()->thing(i->number), 82, out);
    Move* const m = static_cast<Move*>(i->action.get());
    add(out, std::format("thing{}, {}({}) hp={}, ({},{},{},{}) 0x{:08x}\naction={} {}/{}, type={} armor={}\n", i->number, text_of(picture_name(world(), i->picture)), i->picture, number<3>(i->health),
        i->x, i->y, i->z, i->direction, i->status, text_of(m->name.data.get()), i->step, m->duration(i->picture, i->direction) & 0xff, i->building_kind, number<3>(i->armour)));
}
void describe_unit_record(const UnitInfo* i, char* out) {
    describe_record(i, out);
    add(out, std::format("unit: f={} a={} st={} dope={} dr={} flirt={}\n", number<3>(i->fear), number<3>(i->anger), number<3>(i->stamina), number<3>(i->dope), number<3>(i->beer), number<6>(i->flirt)));
}
void describe_leader_record(const LeaderInfo* i, char* out) {
    describe_unit_record(i, out);
    add(out, std::format("leader {} gsize={}, dope={} ammo={}\n", text_of(i->name.get()), i->group_size, i->dope_doses, i->ammo));
}
void describe_container_record(const ContainerInfo* i, char* out) {
    describe_record(i, out);
    std::string text = std::format("door({},{}), cont({}od{}) ", i->exit_x, i->exit_y, i->contents.count, i->most);
    for (const int32_t number : i->contents) text += std::format(" {}", number);
    add(out, text + "\n");
}
void describe_building_record(const BuildingInfo* i, char* out) {
    describe_container_record(i, out);
    add(out, std::format("building: money={}\n", i->money));
}
void describe_pub_record(const PubInfo* i, char* out) {
    describe_building_record(i, out);
    add(out, std::format("PUB {}\n: owner={} beer={}\n {} rats, {} gabs, {} hools\n {} skins, {} biks, {} fats", text_of(i->name.get()), i->owner, i->supporter_beer, i->rats, i->ravers, i->hooligans, i->skins,
        i->bikers, i->bulches));
}
void describe_store_record(const ShackInfo* i, char* out) {
    describe_container_record(i, out);
    add(out, std::format("grade={} weapons={}, guns={} ammo={} molotovs={} dope={}\n", i->weapon_grade, i->weapon_count, i->guns, i->ammo, i->molotovs, i->dope));
}
} // namespace hgn::logic
