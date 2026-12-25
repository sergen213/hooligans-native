#include "ui/calls.h"

namespace hgn::ui {
Point cursor_position() {
    port::Temporary<Point> place;
    platform::get_cursor_position(&place->x, &place->y);
    return *place;
}
XIIIFontNode* label_font() {
    const XIIIEngine* const engine = the_engine();
    return guest::ptr<XIIIFontNode>(engine->system_font ? engine->system_font.value : engine->font.value);
}
void populate(XIIIList* list) {
    call(list, XIIIList::kDoPopulate);
    call(list, XIIIList::kOnPopulate);
}
void activate(XIIIList* list) {
    call(list, XIIIList::kOnActivate);
    call(list, XIIIList::kDoActivate);
}
long double sine(double angle) { long double v = angle; asm("fsin" : "+t"(v) : : "cc"); return v; }
long double cosine(double angle) { long double v = angle; asm("fcos" : "+t"(v) : : "cc"); return v; }
double times(long double exact, double factor) {
    static constexpr uint16_t kDoublePrecision = 0x27f;
    uint16_t before;
    asm("fnstcw %1\n\tfldcw %2\n\tfmulp\n\tfldcw %1" : "+t"(exact), "=m"(before) : "m"(kDoublePrecision), "u"(static_cast<long double>(factor)) : "st(1)");
    return double(exact);
}
} // namespace hgn::ui
