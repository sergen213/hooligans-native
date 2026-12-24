// What the level editor inside the program can add to a mission.
#include "triggers/custom_trigger.h"
#include "triggers/arrivals.h"
#include "triggers/score.h"
#include "triggers/town.h"

namespace hgn::triggers {
namespace {
Event* create_event(int32_t type) {
    switch (type) {
    case 3: return create<SpawnInBuildingTrigger>();
    case 4: return create<SpawnLeaderTrigger>();
    case 5: return create<PlayerBusTrigger>();
    case 6: return create<TrainTrigger>();
    case 7: return create<TramTrigger>();
    case 8: return create<StrategicScore>();
    case 9: return create<GameOverTrigger>();
    case 10: return create<OpponentsBeatenTrigger>();
    case 11: return create<MenInsideTrigger>();
    case 12: return create<TimeLimitTrigger>();
    case 13: return create<TechLevelEvent>();
    case 14: return create<CustomTrigger>();
    case 15: return create<TargetScore>();
    case 16: return create<StadiumScore>();
    case 17: return create<NoRepairTrigger>();
    case 18: return create<ShoppingEndsTrigger>();
    default: return create<Event>();
    }
}
} // namespace
Event* create_trigger(int32_t type) {
    Event* const e = create_event(type);
    e->time = logic::world()->time + 31;
    return e;
}
} // namespace hgn::triggers
