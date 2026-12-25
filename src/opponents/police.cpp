#include "opponents/tasks.h"

namespace hgn::opponents {
namespace { constexpr float kMinorCrime = 0.1f; }
void PoliceTask::notice(KnownUnit* u, Event e, int32_t who) {
    const auto n = int32_t(e);
    if ((n >= 9 && n <= 12) || (n >= 15 && n <= 17)) return;
    MasterMind* const m = master_mind();
    switch (e) {
    case Event::Attacked: {
        const KnownUnit* const attacker = m->unit(who);
        if (attacker && attacker->team() != team()) m->add_crime(attacker, 0.5f)->mark_as_seen();
        Own::notice(this, u, e, who);
        break;
    }
    case Event::Crime:
        if (Criminal* const c = m->criminal(who); c && c->crime > kMinorCrime) {
            KnownUnit* const suspect = m->unit(c->id);
            if (!suspect) break;                  // the original crashes
            m->add_crime(suspect, 0);             // only the time
            c->mark_as_seen();
            const float crime = c->crime;
            add_trouble(suspect->sector(), crime);
        }
        break;
    case Event::Burglary:
        if (KnownBuilding* const place = m->building(who)) add_trouble(place->sector(), 0.5f);
        break;
    case Event::Attack: case Event::Damage: {
        KnownUnit* const attacker = m->unit(who);
        if (!attacker || attacker->team() == team()) break;
        KnownSector* const s = attacker->sector();
        if (attacker->team() == kPolice) break;
        const bool damage = e == Event::Damage;
        m->add_crime(attacker, damage ? 0.2f : 0.1f);
        add_trouble(s, damage ? 0.5f : 0.1f);
        break;
    }
    default: Own::notice(this, u, e, who);
    }
}
} // namespace hgn::opponents
