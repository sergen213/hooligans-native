#include "triggers/town.h"
#include <cstdio>

namespace hgn::triggers {
void PubMoneyTrigger::construct() {
    ConditionTrigger::construct_every(12);
    begin(this, kTable);
}
void PubMoneyTrigger::execute(Logic* l) {
    constexpr int32_t kPubs = 12, kMoneyForPub = 5, kScoreForPub = -250; // the score of each euro is taken back again
    const int32_t last = l->players->size() - 1;
    for (int32_t i = 1; i <= last; ++i) {
        Player* const p = i == kPolice ? nullptr : l->player(i);
        if (!p) continue;
        p->add(Param::Money, p->param(kPubs) * kMoneyForPub);
        p->add(Param::Debt, p->param(kPubs) * kScoreForPub);
    }
}
void PubMoneyTrigger::describe(char* text) const { std::sprintf(text, "%3d: money makin pub", time); }

void NoRepairTrigger::construct() {
    ConditionTrigger::construct();
    begin(this, kTable);
    logic::initialize(buildings);
}
void NoRepairTrigger::on_delete() {
    buildings.clear();
    end_base(this);
}
void NoRepairTrigger::execute(Logic* l) {
    constexpr int32_t kBeingRepaired = 2;
    for (int32_t i = 0; i < buildings.count; ++i) {
        ContainerThing* const b = find_building(l, buildings[i]);
        if (!b) buildings.erase(i--);
        else if (kind_of_action(b) == kBeingRepaired) b->info->health = 0;
    }
}
void NoRepairTrigger::describe(char* text) const { std::strcpy(text, "don't repair"); }
void NoRepairTrigger::list_properties() {
    ConditionTrigger::list_properties();
    PropertyList::of_editor().add("build#", buildings, "bid[%d]");
}
int32_t NoRepairTrigger::set_property(int32_t place, const char* text) {
    place = Event::set_property(place, text);
    if (place == 0) frequency = uint32_t(to_number(text));
    if (place == 1) {
        buildings.set_count(to_number(text));
        return -1;
    }
    place -= 2;
    if (place >= 0 && place < buildings.count) buildings[place] = to_number(text);
    return place - buildings.count;
}

void ShoppingEndsTrigger::construct() {
    ConditionTrigger::construct();
    begin(this, kTable);
    shopping = false;
}
void ShoppingEndsTrigger::execute(Logic* l) {
    for (int32_t i = 0; i < l->thing_count; ++i)
        if (Unit* const u = find_unit(l, i)) u->info->status |= status::kDoneShopping;
}
void ShoppingEndsTrigger::describe(char* text) const { std::strcpy(text, "stop shopping"); }
} // namespace hgn::triggers
