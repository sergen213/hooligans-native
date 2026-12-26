#pragma once
// What the pages of the info panel share: its fonts and pictures, and helpers that create them.
#include "logic/orders.h"
#include "logic/weapons.h"
#include "play/game.h"
#include "play/info.h"
#include "play/parts.h"
#include "ui/body.h"

namespace hgn::play::info_parts {
using namespace parts;
using logic::UnitKind;
enum Font : addr { kOrange9 = 0x545bcc, kWhite9 = 0x545bd0, kOrange7 = 0x545bd4, kWhite7 = 0x545bd8 };
inline XIIIFontNode* font_of(Font f) { return variable<XIIIFontNode>(f).get(); }

// ---- variables of the program that the pages use together
using Labels = Ptr<XIIISprite>;
inline Labels& left_title() { return variable<XIIISprite>(0x545bdc); }
inline Labels& middle_title() { return variable<XIIISprite>(0x545be0); }
inline Labels& right_title() { return variable<XIIISprite>(0x545be4); }
inline Ptr<XIIIPage>& group_label() { return variable<XIIIPage>(0x545a74); }
inline Ptr<XIIIButton>& select_all() { return variable<XIIIButton>(0x545a78); }
inline Ptr<ScrollFacesButton>& scroll_left() { return variable<ScrollFacesButton>(0x545a7c); }
inline Ptr<ScrollFacesButton>& scroll_right() { return variable<ScrollFacesButton>(0x545a80); }
inline Ptr<HouseIcon>& house_icon() { return variable<HouseIcon>(0x545abc); }

// ---- things
inline int32_t player() { return files()->player; }
inline int32_t money() { return the_mission()->money; }
inline UnitKind kind_of(const Thing* t) { return UnitKind(t->info->picture); }
inline bool has_no_weapon(const Thing* t) { return kind_of(t) == UnitKind::Suit || kind_of(t) == UnitKind::Chick; }
inline int32_t grade_of(const Thing* t) { return t->is_unit() && !has_no_weapon(t) ? t->unit().weapon : 0; }
inline bool has_status(const Thing* t, uint32_t bit) { return t->is_unit() && t->info->status & bit; }
inline int32_t doses_of_leader(const Thing* t) { return t->is_leader() ? static_cast<const logic::LeaderInfo&>(*t->info).dope_doses : 0; }
inline bool is_in_shown_house(const Thing* t) { return t->container.get() == info_panel::shown_thing(info_panel::panel()); }
inline const char* title_of_kind(int32_t kind) {
    constexpr const char* kTitles[InfoPanel::kUnits] = {"", "IFBIPTITLEFTRAT", "IFBIPTITLEFTRAVER", "IFBIPTITLEFTSUPPORTER", "IFBIPTITLEFTSUIT", "IFBIPTITLEFTPOLICE", "IFBIPTITLEFTRIOTSQUAD",
        "IFBIPTITLEFTBIKER", "IFBIPTITLEFTSKINHEAD", "IFBIPTITLEFTBULCH", "IFBIPTITLEFTLEADER", "IFBIPTITLEFTCHICK", "IFBIPTITLEFTHOOLIGAN"};
    return kTitles[kind];
}
inline int32_t tech_level() { return port::Original<int32_t()>{"hooligans", 0x433dfe, port::Convention::Cdecl}(); }
inline int32_t percent(double v) { return truncate(v * 100); }
inline void give(logic::OrderPackage* p) { game::give_order(p); }
inline void give_house_order(logic::OrderKind k, const Thing* house) { give(logic::pack_house_order(k, player(), house->info->number)); }
inline void give_trade_order(logic::OrderKind k, const Thing* house, int32_t what) { give(logic::pack_trade_order(k, player(), house->info->number, what)); }
template <class F> void each_man(const XIIIList* men, F f) {
    for (const XIIINode* n = men->first.get(); n; n = n->next.get()) f(panels::thing_of(n));
}
inline void add_node(XIIIList* men, Thing* t) {
    auto* const n = make<XIIINode>([](XIIINode* o) { return construct_xiii_node(kProgram, o); });
    men->append(n);
    call(n, XIIINode::kSetData, t);
}
template <class Wanted> void collect_guests(XIIIList* men, const Thing* house, Wanted wanted) { // own ones who can do something
    men->clear();
    each_man(house->contents.get(), [&](Thing* t) {
        if (t && t->info->owner == player() && wanted(t) && !t->is_out_of_play() && !has_status(t, logic::status::kArrested)) add_node(men, t);
    });
}

// ---- creating
inline XIIIList* make_list() { return make<XIIIList>([](XIIIList* l) { return construct_xiii_list(kProgram, l); }); }
template <class T> T* put(InfoPage* b, Ptr<T>& place, T* object) {
    place.value = guest::to_guest(object);
    info_panel::put(b, object);
    return object;
}
inline XIIISprite* add_label(InfoPage* b, Labels& place, int32_t x, int32_t y, const char* file) {
    XIIISprite* const s = put(b, place, make_sprite(tables::kInfoLabel));
    info_panel::create_label(s, x, y, file);
    return s;
}
inline XIIISprite* add_sprite(InfoPage* b, Labels& place, int32_t x, int32_t y) {
    XIIISprite* const s = put(b, place, make_sprite(0));
    s->populate();
    s->set_location(x, y);
    return s;
}
inline XIIISprite* add_picture_at(InfoPage* b, Labels& place, int32_t x, int32_t y, const char* file, bool has_key = false) {
    XIIISprite* const s = put(b, place, make_sprite(0));
    s->populate();
    Sequence* const q = sprite::add_sequence(s, kStepsPerPulse, -1);
    const Frame* const f = sequence::add_file(q, Name(file), 1);
    if (has_key) set_key(f->graphic());
    s->set_location(x, y);
    return s;
}
inline void create_page(XIIIPage* p, int32_t x, int32_t y, int32_t width, int32_t height, XIIIFontNode* font, bool is_transparent = false) {
    const port::Temporary<Color> color;
    *color = is_transparent ? kPurple : kBlack;
    p->create(x, y, width, height, &*color, font, true);
    if (is_transparent) set_key(p->paper.get());
}
inline XIIIPage* add_page(InfoPage* b, Ptr<XIIIPage>& place, int32_t x, int32_t y, int32_t width, int32_t height, Font font, bool is_transparent = false) {
    XIIIPage* const p = put(b, place, make_page());
    create_page(p, x, y, width, height, font_of(font), is_transparent);
    return p;
}
struct Look { const char *up, *hilited, *dimmed, *down, *sound; };
inline void set_up(XIIIButton* b, int32_t x, int32_t y, bool enabled, const Look& l) {
    const Name up(l.up), hilited(l.hilited), dimmed(l.dimmed), down(l.down), sound(l.sound);
    button::set_up(b, x, y, enabled, up, hilited, dimmed, down, sound, nullptr);
}
inline StatBar* add_stat(InfoPage* b, Ptr<StatBar>& place, int32_t stat, addr file, int32_t x, int32_t y) {
    auto* const s = make_sprite<StatBar>(tables::kStatBar);
    s->stat = stat;
    s->file.value = kProgram.at(file);
    s->thing.value = s->label.value = 0;
    put(b, place, s);
    s->populate();
    s->set_location(x, y);
    return s;
}
// ---- showing
template <class... S> void force(S*... all) { (all->force_animation(), ...); }
template <class... S> void prevent(S*... all) { (all->prevent_animation(), ...); }
inline void set_enabled(XIIIControl* c, bool on) { on ? control::enable(c) : control::disable(c); }
inline void show_meter(XIIISprite* s, float value, const InfoPanel::Pictures& meter, int32_t count) { // 0 to 1
    const int32_t i = truncate(double(value) * (count - 1));
    s->select_sequence(meter.get()[i < 0 ? 0 : i < count ? i : count - 1].get());
}
} // namespace hgn::play::info_parts
