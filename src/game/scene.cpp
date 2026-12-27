#include "game/scene.h"
#include "game/zoom.h"
#include "play/game.h"
#include "play/info.h"
#include "play/panels.h"
#include "play/picking.h"
#include "ui/selector.h"

namespace hgn::game {
namespace {
ui::selector::Outside g_box;
}
void take_over_box() { ui::selector::outside = &g_box; }

Scene scene() {
    Scene s;
    zoom::describe(s);
    const auto* const engine = play::engine();
    const auto* const mission = play::the_mission();
    s.page = !engine || engine->loading || !mission || engine->level.get() != mission;
    if (!s.page) s.places = play::picking::places();
    if (s.page || !g_box.active) return s;
    s.box = g_box.number;
    s.box_x = ui::sprite::x_on_screen(g_box.active, g_box.active->start_x);
    s.box_y = ui::sprite::y_on_screen(g_box.active, g_box.active->start_y);
    const std::array<const play::Panel*, 4> panels{play::panels::minimap_panel(), play::panels::shortcuts(), play::panels::extension(), play::info_panel::panel()};
    for (size_t i = 0; i < panels.size(); ++i)
        if (const auto* const p = panels[i]; p && p->animating) s.panels[i] = {p->left, p->top, p->width, p->height};
    return s;
}
} // namespace hgn::game
