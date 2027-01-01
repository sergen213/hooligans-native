#include "ui/cells.h"
#include "base/array.h"
#include "ui/sprite.h"
#include "ui/tables.h"
#include <algorithm>
#include <bit>
#include <cstdlib>

namespace hgn::ui {
void pop_up_at(XIIIItem* item, int32_t x, int32_t y) {
    call(item, XIIIItem::kSetPlace, x, y);
    call(item, XIIIItem::kShow);
}

namespace complex_cell {
XIIIComplexCell* construct(XIIIComplexCell* cell) {
    construct_cell(kProgram, cell);
    use_table(cell, tables::kComplexCell);
    cell->menu.value = cell->selector.value = 0;
    cell->free_left = cell->free_top = cell->free_width = cell->free_height; // whatever was in the memory, until find_free_room()
    return cell;
}
void do_clear(XIIIComplexCell* cell) {
    destroy(cell->menu);
    XIIICell::Own::do_clear(cell);
}
void do_abort_reference_to(XIIIComplexCell* cell, XIIIObject* object) {
    XIIICell::Own::do_abort_reference_to(cell, object);
    forget(cell->menu, object) || forget(cell->selector, object);
}
void do_attach(XIIIComplexCell* cell, XIIINode* node) {
    XIIICell::Own::do_attach(cell, node);
    if (const addr selector = part_of_class(node, ".?AVXIIISelector@@")) call<addr>(cell, XIIIComplexCell::kSetSelector, selector);
}
void set_bounds(XIIIComplexCell* cell, int32_t left, int32_t top, int32_t width, int32_t height) {
    XIIICell::Own::set_bounds(cell, left, top, width, height);
    call(cell, XIIIComplexCell::kFindFreeRoom);
}
XIIIItem* set_menu(XIIIComplexCell* cell, XIIIItem* menu) {
    cell->end_reference_to(cell->menu.get());
    cell->menu.value = menu && !menu->is_popup ? guest::to_guest(menu) : 0;
    if (cell->menu) {
        cell->refer_to(cell->menu.get());
        call(cell, XIIIComplexCell::kFindFreeRoom);
    }
    return cell->menu.get();
}
XIIISprite* set_selector(XIIIComplexCell* cell, XIIISprite* selector) { return change_reference(cell, cell->selector, selector); }
void find_free_room(XIIIComplexCell* cell) {
    int32_t left = 0, top = 0, width = cell->width, height = cell->height;
    const auto take_away = [&](int32_t side, int32_t size) {
        switch (side - 1) {
        case XIIIControl::kLeft: left += size; width -= size; break;
        case XIIIControl::kTop: top += size; height -= size; break;
        case XIIIControl::kRight: width -= size; break;
        case XIIIControl::kBottom: height -= size; break;
        }
    };
    if (const XIIIItem* const menu = cell->menu.get(); menu && menu->first && menu->side >= 1 && menu->side <= 4) {
        const XIIIPage* const entry = static_cast<const XIIIItem*>(menu->first.get())->control.get();
        const bool beside = menu->side - 1 == XIIIControl::kLeft || menu->side - 1 == XIIIControl::kRight;
        take_away(menu->side, (beside ? entry->paper->width : entry->paper->height) + 2 * entry->bevel_width);
    }
    for (const XIIINode* node = cell->controls->first.get(); node; node = node->next.get()) {
        const auto* const control = guest::ptr<XIIIControl>(node->data);
        if (control && !object_cast<XIIIOption>(control)) take_away(control->side_of_cell, control->thickness + 2 * control->bevel_width);
    }
    cell->free_left = left;
    cell->free_top = top;
    cell->free_width = width;
    cell->free_height = height;
}
} // namespace complex_cell

namespace desktop {
XIIIDesktop* construct(XIIIDesktop* cell) {
    complex_cell::construct(cell);
    use_table(cell, tables::kDesktop);
    cell->background.value = cell->modal_cell.value = 0;
    return cell;
}
void do_abort_reference_to(XIIIDesktop* cell, XIIIObject* object) {
    complex_cell::do_abort_reference_to(cell, object);
    forget(cell->background, object) || forget(cell->modal_cell, object);
}
XIIISprite* set_selector(XIIIDesktop* cell, XIIISprite* selector) {
    complex_cell::set_selector(cell, selector);
    cell->background.value = part_of_class(cell->selector.get(), ".?AVXIIIBackground@@");
    return cell->selector.get();
}
XIIISprite* set_background(XIIIDesktop* cell, XIIISprite* background) {
    call<addr>(cell, XIIIComplexCell::kSetSelector, background);
    return cell->background.get();
}
void fill_screen(XIIICell* cell) { call(cell, XIIICell::kSetBounds, 0, 0, int32_t(the_engine()->screen_width), int32_t(the_engine()->screen_height)); }
void do_activate(XIIIDesktop* cell) {
    XIIICell::Own::do_activate(cell);
    cell->modal_cell.value = guest::to_guest(create<XIIIModalCell, modal_cell::construct>());
    if (!cell->list->append(cell->modal_cell.get())) return;
    cell->refer_to(cell->modal_cell.get());
    cell->modal_cell->populate();
}
} // namespace desktop

namespace modal_cell {
XIIIModalCell* construct(XIIIModalCell* cell) {
    complex_cell::construct(cell);
    use_table(cell, tables::kModalCell);
    cell->shade.value = 0;
    return cell;
}
void do_abort_reference_to(XIIIModalCell* cell, XIIIObject* object) {
    complex_cell::do_abort_reference_to(cell, object);
    forget(cell->shade, object);
}
namespace {
// The array of the original in which the modal sprites are collected; the game's heap sees its block.
struct Sprites {
    Array array{.destroy = 0, .compare = 0, .compare_key = 0, .data = {}, .capacity = 0, .count = 0, .step = 16};

    void add(XIIISprite* sprite) { if (array.resize(array.count + 1, 4)) items()[array.count - 1] = guest::to_guest(sprite); }
    XIIISprite* at(int32_t index) { return guest::ptr<XIIISprite>(items()[index]); }
    ~Sprites() { array.reserve(0, 4); }
private:
    addr* items() { return reinterpret_cast<addr*>(array.data.get()); }
};
} // namespace
void do_populate(XIIIModalCell* cell) {
    desktop::fill_screen(cell);
    XIIIDesktop* desktop = nullptr;
    for (XIIINode* node = cell->list->first.get(); node && !desktop; node = node->next.get()) desktop = object_cast<XIIIDesktop>(node);
    if (!desktop) return;
    XIIISprite* const shade = create<XIIISprite, sprite::construct>();
    cell->shade.value = guest::to_guest(shade);
    cell->append(shade);
    cell->shade->populate();
    call(cell->shade.get(), XIIISprite::kSetInput, true); // nothing behind it gets events
    call(cell->shade.get(), XIIISprite::kSetDefaultInputResult, true);
    sequence::add_empty(sprite::add_sequence(cell->shade.get(), 0, -1), cell->width, cell->height, 1);
    cell->shade->prevent_animation();
    Sprites modal;
    for (XIIINode* node = desktop->last.get(); node; node = node->previous.get()) if (auto* const sprite = static_cast<XIIISprite*>(node); sprite->modal) modal.add(sprite);
    for (int32_t i = modal.array.count; i--;) sprite::change_cell(modal.at(i), cell);
}
} // namespace modal_cell

namespace gauge {
Gauge* construct(Gauge* g) {
    construct_cell(kProgram, g);
    use_table(g, tables::kGauge);
    g->bar.value = g->picture = 0;
    g->minimum = g->scaled_minimum = g->value = g->scaled_value = 0;
    g->maximum = g->scaled_maximum = 100;
    g->direction = Gauge::kToRight;
    return g;
}
int32_t scale(int32_t value, int32_t from, int32_t to) {
    const auto [low, high] = std::minmax({from, to});
    value = std::clamp(value, low, high);
    const int bits = std::max(std::bit_width(uint32_t(low)), std::bit_width(uint32_t(high)));
    if (bits <= 15) return value;
    const int32_t scaled = std::abs(value) >> (bits - 15);
    return value < 0 ? -scaled : scaled;
}
int32_t set_minimum(Gauge* g, int32_t minimum) {
    if (minimum < g->maximum) {
        g->minimum = g->value = minimum;
        g->scaled_minimum = g->scaled_value = scale(minimum, minimum, g->maximum);
    }
    return g->minimum;
}
int32_t set_maximum(Gauge* g, int32_t maximum) {
    if (maximum > g->minimum) {
        g->maximum = maximum;
        g->value = g->minimum;
        g->scaled_maximum = scale(maximum, g->minimum, maximum);
        g->scaled_minimum = g->scaled_value = scale(g->minimum, g->minimum, maximum);
    }
    return g->maximum;
}
int32_t set_value(Gauge* g, int32_t value) {
    if (value < g->minimum) value = g->minimum;
    else if (value > g->maximum) value = g->maximum;
    if (value != g->value) {
        g->value = value;
        g->scaled_value = scale(value, g->minimum, g->maximum);
    }
    return g->value;
}
void set_direction(Gauge* g, int32_t direction) { g->direction = direction; }
void do_select_frame(Gauge* g) {
    XIIICell::Own::do_select_frame(g);
    if (g->direction >= Gauge::kToRight && g->direction <= Gauge::kUp) call(g, Gauge::kShow + uint32_t(g->direction));
}
template <Gauge::Direction Direction> void show(Gauge* g) {
    if (!g->bar) return;
    constexpr bool kFlat = Direction == Gauge::kToRight || Direction == Gauge::kToLeft;
    const int32_t size = kFlat ? g->width : g->height;
    const int32_t percent = platform::matrix_int(g->scaled_value - g->scaled_minimum, 100, g->scaled_maximum - g->scaled_minimum), hidden = size - percent * size / 100;
    const int32_t place = Direction == Gauge::kToRight || Direction == Gauge::kDown ? -hidden : hidden;
    g->bar->set_location(kFlat ? place : 0, kFlat ? 0 : place);
}
template void show<Gauge::kToRight>(Gauge*);
template void show<Gauge::kToLeft>(Gauge*);
template void show<Gauge::kDown>(Gauge*);
template void show<Gauge::kUp>(Gauge*);
void set_up(Gauge* g, int32_t left, int32_t top, int32_t minimum, int32_t maximum, const char* file, int32_t direction) {
    ListPopulation population(g);
    population.begin();
    XIIIGraphicNode* const picture = the_engine()->level->graphics->add_file(file);
    if (!picture) return;
    call(g, XIIICell::kSetBounds, left, top, int32_t(picture->width), int32_t(picture->height));
    set_minimum(g, minimum);
    set_maximum(g, maximum);
    call(g, Gauge::kSetDirection, direction);
    XIIISprite* const bar = g->add_sprite(0, 0);
    g->bar.value = guest::to_guest(bar);
    g->picture = sequence::add_graphic(sprite::add_sequence(bar, 1, -1), picture, 0, 0, 1)->data;
    population.finish();
}
} // namespace gauge
} // namespace hgn::ui
