// Leaders and the men who follow them (part of HLUnitLeader).
#include "logic/classes.h"

namespace hgn::logic {
bool Leader::adopt(Unit* u) {
    LeaderInfo& l = leader();
    if (l.group_size >= std::size(l.group) - 1) return false;
    for (int32_t i = 0; i < l.group_size; ++i)
        if (l.group[i] == u->info->number) return true;
    if (!as<HardCore>(u) || as<Leader>(u)) return false;
    l.group[l.group_size++] = u->info->number;
    u->set_leader(l.number);
    return true;
}
void Leader::forget(const Unit* u) {
    LeaderInfo& l = leader();
    int32_t i = 0;
    while (i < l.group_size && l.group[i] != u->info->number) ++i;
    if (i == l.group_size) return;
    --l.group_size;
    for (; i < l.group_size; ++i) l.group[i] = l.group[i + 1];
}
bool Leader::hand_out_dope(Unit* to) {
    if (to->owner() != owner() || leader().dope_doses == 0) return false;
    --leader().dope_doses;
    return true;
}
void Leader::add_dope(int32_t doses) {
    const int32_t sum = doses + leader().dope_doses;
    leader().dope_doses = uint8_t(sum < 100 ? sum : 99);
}
} // namespace hgn::logic
