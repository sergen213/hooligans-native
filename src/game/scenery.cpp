#include "game/scenery.h"
#include "play/world.h"

namespace hgn::game {
// Buildings, benches and fences now and then play the short idle action 14, and most have no picture for it. During play the
// old picture simply stays. After loading there is no old one: the piece stays invisible until it leaves the view and returns.
// With this option it takes the picture of action 0 when the action has none and nothing is shown yet. It only chooses a picture,
// so the simulation and the saved games stay as they are (docs/save-compatibility.md, section 5).
void install_scenery(const Settings& s) { play::appearance::repairs_scenery = s.repair_scenery; }
} // namespace hgn::game
