// The inside of a pub, a weapon shop, a dope house, a brothel and a hotel in the info panel.
#include "logic/info.h"
#include "play/info_parts.h"

namespace hgn::play::shops {
using namespace info_parts;
using namespace info_panel;
using info_parts::put;
namespace {
constexpr auto kThis = port::Convention::Thiscall;
template <class... A> using Tell = port::Original<bool(XIIISprite*, A...)>;
constexpr Tell<Thing*, int32_t> tell_beer_cost{"hooligans", 0x433990, kThis}, tell_round{"hooligans", 0x433a00, kThis}, tell_choose_man{"hooligans", 0x433a70, kThis}, tell_buy_man{"hooligans", 0x433ae0, kThis};
constexpr Tell<Thing*> tell_leave_house{"hooligans", 0x433bc0, kThis};
Ptr<XIIIButton>& back_button() { return variable<XIIIButton>(0x545b30); }
Labels& left_line() { return variable<XIIISprite>(0x545b34); }
Labels& right_line() { return variable<XIIISprite>(0x545b38); }

void leave() { show(panel(), shown_thing(panel()), false); }
void write(XIIIPage* p, const char* format, int32_t value) {
    clear(p);
    print(p, format, value);
    p->force_animation();
}
bool is_own_leader(const Thing* t) { return t->is_leader(); }
Thing* shown_pub() {                              // null when another page is shown
    Thing* const t = shown_thing(panel());
    return t && t->building_kind() == 3 ? t : nullptr;
}
int32_t count_waiting(const Thing* house, int32_t kind) {
    constexpr uint32_t kIsPub = 32;
    return call<bool>(house->info.get(), kIsPub) ? logic::count_waiting(static_cast<const logic::PubInfo*>(house->info.get()), kind) : 0;
}
} // namespace

// ---- what all have ---------------------------------------------------------------------------------------------------
void on_execute_back(XIIIButton*) {
    if (!tell_leave_house(panels::tutorial(), shown_thing(panel()))) return;
    leave();
    refresh(panel());
}
void create_house(InfoPage* b) {
    set_up(put(b, back_button(), make_button(tables::kBackButton)), 244, 94, true, {"ifbttshopa", "ifbttshopb", "ifbttshopc", nullptr, "bttlarge"});
    add_picture_at(b, left_line(), 105, 19, "linevert");
    add_picture_at(b, right_line(), 218, 19, "linevert");
}
void refresh_house(InfoPage*) { force(back_button().get(), left_line().get(), right_line().get()); }

// ---- pub: men who wait there, and beer for all ---------------------------------------------------------------------------
void create_pub(PubInside* p) {
    InfoPage* const b = &p->base;
    add_page(b, p->beer_cost, 277, 36, 36, 14, kWhite9);
    add_label(b, p->beer_label, 226, 75, "IFBIPHANDOUTBEER");
    add_label(b, p->round_label, 278, 26, "IFBIPROUND");
    set_up(put(b, p->buy, make_button(tables::kBuyMan)), 16, 36, true, {"BTTreca", "BTTrecb", "BTTrecc", nullptr, "bttlarge"});
    const auto add_part = [b](const Look& look) {
        auto* const o = make<ui::ScrollButton>([](ui::ScrollButton* s) { return scroll_button::construct(s); });
        info_panel::put(b, o);
        set_up(o, 0, 0, true, look);
        return o;
    };
    ui::ScrollButton* const less = add_part({"brslglea", "brslgleb", "brslglea", "brslgleb", "bttsmall"});
    ui::ScrollButton* const more = add_part({"brslglfa", "brslglfb", "brslglfa", "brslglfb", "bttsmall"});
    ui::ScrollButton* const thumb = add_part({"beerslBT", "beerslBT", "beerslBT", nullptr, "bttsmall"});
    constexpr uint32_t kSetBevelWidth = 124;      // of the engine, for new controls
    const int32_t before = engine()->bevel_width;
    call(engine(), kSetBevelWidth, 0);
    auto* const slider = make<BeerSlider>([](BeerSlider* s) {
        scroll_bar::construct(s);
        use_table(s, tables::kBeerSlider);
        s->beers = -1;
        return s;
    });
    put(b, p->slider, slider);
    scroll_bar::set_up_plain(slider, 236, 57, 82, 90, 10, 10, true, less, more, thumb, true);
    call(engine(), kSetBevelWidth, before);
    auto* const bell = make_button<RoundBell>(tables::kRoundBell);
    bell->sound.value = 0;
    set_up(put(b, p->bell, bell), 245, 20, true, {"bella", "bellb", "bellc", nullptr, "bell"});
    slider->bell.value = guest::to_guest(bell);
    constexpr struct { UnitKind kind; int32_t x, y; } kIcons[5] = {{UnitKind::Rat, 119, 27}, {UnitKind::Raver, 153, 27}, {UnitKind::Hooligan, 188, 27}, {UnitKind::Biker, 133, 69}, {UnitKind::Bulch, 174, 69}};
    for (int32_t i = 0; i < 5; ++i) {
        auto* const o = make_button<PubIcon>(tables::kPubIcon);
        o->kind = int32_t(kIcons[i].kind);
        set_up(put(b, p->icons[i], o), kIcons[i].x, kIcons[i].y, true, {});
    }
    add_sprite(b, p->face, 72, 27);
    add_label(b, p->none_label, 9, 43, "IFBIPNONESELECTED");
    add_label(b, p->attack_label, 8, 73, "IFBIPATTACK");
    add_page(b, p->attack, 56, 74, 40, 9, kWhite7);
    add_label(b, p->armour_label, 8, 83, "IFBIPDEFENSE");
    add_page(b, p->armour, 56, 84, 40, 9, kWhite7);
    add_label(b, p->special_label, 8, 93, "IFBIPSPECIAL");
    add_label(b, p->special, 57, 93, nullptr);
    for (const char* const file : {"IFBIPSPECBREAKIN", "IFBIPSPECRAVE", static_cast<const char*>(nullptr), "IFBIPSPECBOMB", "IFBIPSPECARREST", "IFBIPSPECTEARGASS", "IFBIPSPECDRIVE", "IFBIPSPECBERSERK", "IFBIPSPECCLEAR",
             "IFBIPSPECDOPE", "IFBIPSPECFLIRT", "IFBIPSPECMOLOTOV"})
        add_picture(p->special.get(), file);
    add_page(b, p->cost, 73, 59, 30, 14, kWhite9);
}
void refresh_pub(PubInside* p) {
    InfoPage* const b = &p->base;
    refresh_house(b);
    Thing* const pub = b->thing.get();
    if (pub->building_kind() == 3) {
        p->none_label->force_animation();
        show_middle_title(b, "IFBIPTITMID");
        write(p->beer_cost.get(), "$%d", pub->beer_cost_or_customer_index);
        force(p->round_label.get(), p->beer_label.get());
        for (const auto& o : p->icons) {
            o->force_animation();
            set_enabled(o.get(), o->kind != p->chosen);
        }
        force(p->slider.get(), p->bell.get(), p->beer_cost.get());
        set_beer_cost(p->slider.get(), pub->beer_cost_or_customer_index, true);
    }
    const int32_t kind = p->chosen;
    if (kind <= 0 || kind >= InfoPanel::kUnits) {
        p->none_label->force_animation();
        prevent(p->buy.get(), left_title().get(), p->attack_label.get(), p->attack.get(), p->armour_label.get(), p->armour.get(), p->special_label.get(), p->special.get(), p->cost.get(), p->face.get());
        return;
    }
    p->none_label->prevent_animation();
    p->buy->force_animation();
    call(p->buy.get(), XIIISprite::kOnSelectFrame);
    show_left_title(b, title_of_kind(kind));
    force(p->attack_label.get(), p->attack.get());
    clear(p->attack.get());
    print(p->attack.get(), "%d/%d", percent(logic::weapon_health_damage(kind, 0)), percent(logic::weapon_consciousness_damage(kind, 0)));
    force(p->armour_label.get(), p->armour.get());
    clear(p->armour.get());
    print(p->armour.get(), "%d", percent(logic::unit_armour(kind)));
    force(p->special_label.get(), p->special.get());
    show_picture(p->special.get(), kind);
    p->cost->force_animation();
    clear(p->cost.get());
    print(p->cost.get(), "$%d", logic::unit_cost(kind));
    p->face->select_sequence(face_of_kind(panel(), kind, false));
    p->face->force_animation();
}
void choose_man(PubInside* p, int32_t kind) {
    p->chosen = kind;
    call(&p->base, InfoPage::kRefresh);
}
namespace {
constexpr int32_t kBeerStep = 50, kPixels = 10;   // of money, and of the slider for it
} // namespace
void on_populate_slider(BeerSlider* s) {
    Sequence* const q = sprite::add_sequence(s, kStepsPerPulse, -1);
    sequence::add_file(q, Name("beersl"), 1);
    for (const uint32_t slot : {XIIIButton::kSetUp, XIIIButton::kSetDown, XIIIButton::kSetHilited}) call(s, slot, q);
}
void do_select_frame_slider(BeerSlider* s) {
    const int32_t beers = (s->location + kPixels / 2) / kPixels + 1;
    if (beers != s->beers) {
        s->beers = beers;
        shown_thing(panel())->beer_cost_or_customer_index = beers * kBeerStep;
        call(&panel()->pub_inside->base, InfoPage::kRefresh);
    }
    call(s->bell.get(), XIIISprite::kOnSelectFrame);
}
void set_beer_cost(BeerSlider* s, int32_t cost, bool) {
    s->beers = cost / kBeerStep;
    if (s->beers < 1) s->beers = 1;
    if (s->beers > s->maximum + 1) s->beers = s->maximum + 1;
    scroll_bar::set_location(s, (s->beers - 1) * kPixels);
    tell_beer_cost(panels::tutorial(), shown_thing(panel()), cost);
}
void on_populate_pub_icon(PubIcon* s) {
    XIIIPage* const p = make_page();
    s->number.value = guest::to_guest(p);
    s->cell()->append(p);
    body::attach(s->body.get(), p);
    create_page(p, s->left, s->top + 31, 29, 9, font_of(kWhite7));
    s->shown = -1;
    call(s, XIIIButton::kSetUp, face_of_kind(panel(), s->kind, false));
    call(s, XIIIButton::kSetDimmed, face_of_kind(panel(), s->kind, true));
}
void do_select_frame_pub_icon(PubIcon* s) {
    const Thing* const pub = shown_pub();
    if (!pub) return;
    const int32_t n = count_waiting(pub, s->kind);
    if (n == s->shown) return;
    XIIIPage* const p = s->number.get();
    s->shown = n;
    clear(p);
    if (n > 99) print(p, "99+");
    else print_centered(p, "%02d", n);
}
void on_execute_pub_icon(PubIcon* s) {
    if (tell_choose_man(panels::tutorial(), shown_thing(panel()), s->kind)) choose_man(panel()->pub_inside.get(), s->kind);
}
void on_populate_bell(RoundBell* s) {             // the sound is heard when the round is paid, not with every click
    s->sound = s->click_sound;
    call(s, XIIIButton::kSetClickSound, 0);
}
void do_select_frame_bell(RoundBell* s) {
    const Thing* const pub = shown_thing(panel());
    const bool can = pub && panel()->pub_inside->chosen && pub->beer_cost_or_customer_index <= money();
    if (bool(s->enabled) != can) set_enabled(s, can);
}
bool on_press_bell(RoundBell* s, Input*) {
    if (!s->enabled) return false;
    if (Thing* const pub = shown_pub()) {
        const int32_t cost = pub->beer_cost_or_customer_index;
        if (tell_round(panels::tutorial(), pub, cost)) give_trade_order(logic::OrderKind::GiveBeer, pub, cost);
    }
    if (s->sound) s->sound->play(nullptr);
    return true;
}
bool on_press_buy(XIIIButton*, Input*) {
    const PubInside* const p = panel()->pub_inside.get();
    Thing* const pub = p->base.thing.get();
    if (pub && tell_buy_man(panels::tutorial(), pub, p->chosen)) give_trade_order(logic::OrderKind::Buy, pub, panel()->pub_inside->chosen);
    return true;
}
void do_select_frame_buy(XIIIButton* s) {
    const Thing* const pub = shown_thing(panel());
    const int32_t kind = panel()->pub_inside->chosen;
    const bool can = pub && kind && money() >= logic::unit_cost(kind) && count_waiting(pub, kind) > 0;
    if (bool(s->enabled) != can) set_enabled(s, can);
}

// ---- weapon shop: a better weapon and ammunition for one man ---------------------------------------------------------------
void create_weapons(WeaponInside* p) {
    InfoPage* const b = &p->base;
    p->men.value = guest::to_guest(make_list());
    add_label(b, p->ammo_label, 221, 51, "IFBIWAMMO");
    constexpr int32_t kTops[3] = {52, 72, 82};
    for (int32_t i = 0; i < 3; ++i) add_page(b, p->unused_pages[i], 274, kTops[i], 40, 7, kWhite7);
    set_up(put(b, p->buy, make_button(tables::kBuyWeapon)), 15, 27, true, {"ifwbttbuya", "ifwbttbuyb", "ifwbttbuyc", nullptr, "bttlarge"});
    set_up(put(b, p->buy_ammo, make_button(tables::kBuyAmmo)), 15, 53, true, {"ifwbttamma", "ifwbttammb", "ifwbttammc", nullptr, "ifwbttamm"});
    put(b, p->weapon, make_sprite(0))->set_location(62, 26);
    add_label(b, p->grade_label, 221, 32, "IFBIWCURRENTLVL");
    add_label(b, p->grade, 221, 40, nullptr);
    for (int32_t i = 1; i < 4; ++i) add_picture(p->grade.get(), nullptr);
    for (int32_t kind = 1; kind < InfoPanel::kUnits; ++kind) {
        add_picture(p->grade.get(), "IFBIWGRADE000");
        for (int32_t grade = 1; grade < 4; ++grade) add_picture(p->grade.get(), Name("IFBIWGRADE%02d%1d", kind, grade));
    }
    add_label(b, p->ammo_count_label, 221, 51, "IFBIWAMMOLABEL");
    add_page(b, p->ammo, 274, 52, 50, 9, kOrange7);
    add_label(b, p->attack_label, 8, 81, "IFBIWATTACKDAMAGE");
    add_label(b, p->health_label, 8, 92, "IFBIWHEALTH");
    add_label(b, p->consciousness_label, 8, 102, "IFBIWCONSC");
    add_page(b, p->health, 59, 93, 20, 9, kWhite7);
    add_page(b, p->consciousness, 59, 103, 20, 9, kWhite7);
    add_page(b, p->cost, 16, 44, 45, 10, kWhite9);
    add_page(b, p->ammo_cost, 16, 70, 45, 11, kWhite9);
}
void refresh_weapons(WeaponInside* p) {
    InfoPage* const b = &p->base;
    p->scroll.men = p->men;
    place_scroll_buttons(b, false);
    collect_guests(p->men.get(), b->thing.get(), thing::is_hard_core);
    if (!p->scroll.men->count) return leave();
    refresh_house(b);
    refresh_scroll(&p->scroll);
    force(p->buy.get(), p->buy_ammo.get());
    control::disable(p->buy_ammo.get());
    show_middle_title(b, "IFBIWTITMID");
    Thing* const t = p->scroll.thing.get();
    p->customer = p->scroll.thing;
    if (!t) return refresh_unit_data(&p->unit);
    p->unit.thing = p->customer;
    const int32_t kind = t->info->picture, grade = grade_of(t), next = grade + 1;
    p->shown_grade = grade;
    p->grade_label->force_animation();
    show_picture(p->grade.get(), kind * InfoPanel::kGrades + grade);
    p->grade->force_animation();
    if (next <= tech_level()) {
        force(p->attack_label.get(), p->health_label.get(), p->consciousness_label.get());
        write(p->health.get(), "%d", percent(logic::weapon_health_damage(kind, next)));
        write(p->consciousness.get(), "%d", percent(logic::weapon_consciousness_damage(kind, next)));
        const int32_t cost = logic::weapon_cost(kind, grade, next);
        write(p->cost.get(), "$%d", cost);
        p->ammo_cost->force_animation();
        const bool is_known = kind >= 0 && next >= 0 && kind < InfoPanel::kUnits && next < InfoPanel::kGrades;
        p->weapon->select_sequence(is_known ? panel()->weapons.get()[kind * InfoPanel::kGrades + next].get() : nullptr);
        p->weapon->force_animation();
        show_left_title(b, Name("IFBIWTITLEFT%02d%1d", kind, next));
        set_enabled(p->buy.get(), cost <= money());
    } else {
        prevent(p->attack_label.get(), p->health_label.get(), p->consciousness_label.get(), p->health.get(), p->consciousness.get(), p->cost.get(), p->ammo_cost.get(), p->weapon.get());
        show_left_title(b, nullptr);
        control::disable(p->buy.get());
    }
    const int32_t cost = t->is_leader() || kind_of(t) == UnitKind::Hooligan ? logic::ammo_cost(t->info->number) : 0;
    if (cost && cost <= money() && grade_of(t) > 0) {
        control::enable(p->buy_ammo.get());
        write(p->ammo_cost.get(), "$%d", cost);
        p->ammo_count_label->force_animation();
        clear(p->ammo.get());
        print(p->ammo.get(), "%d(%d max)", t->ammo(), t->is_leader() ? 6 : 3);
        p->ammo->force_animation();
    } else {
        control::disable(p->buy_ammo.get());
        prevent(p->ammo_cost.get(), p->ammo_count_label.get(), p->ammo.get());
    }
    refresh_unit_data(&p->unit);
}
void step_weapons(WeaponInside* p) {
    if (p->customer.get() != p->scroll.thing.get()) call(&p->base, InfoPage::kRefresh);
    if (p->customer && p->shown_grade != grade_of(p->customer.get())) call(&p->base, InfoPage::kRefresh);
}
namespace {
bool buy_for_customer(logic::OrderKind k) {
    const WeaponInside* const p = panel()->weapon_inside.get();
    if (p->scroll.thing && p->base.thing) give_trade_order(k, p->base.thing.get(), p->scroll.thing->info->number);
    return true;
}
} // namespace
bool on_press_buy_weapon(XIIIButton*, Input*) { return buy_for_customer(logic::OrderKind::UpgradeUnit); }
bool on_press_buy_ammo(XIIIButton*, Input*) { return buy_for_customer(logic::OrderKind::BuyAmmo); }

// ---- dope house: for one leader --------------------------------------------------------------------------------------------
void create_dope(DopeInside* p) {
    InfoPage* const b = &p->base;
    p->leaders.value = guest::to_guest(make_list());
    constexpr int32_t kLeft[3] = {10, 43, 77};
    for (int32_t i = 0; i < 3; ++i) {
        auto* const o = make_button<DopeButton>(tables::kDopeButton);
        o->doses = (i + 1) * 10;
        o->number.value = 0;
        // The name of the sound stands where the original expects the picture of the pressed button, so they are silent.
        set_up(put(b, p->amounts[i], o), kLeft[i], 79, true, {Name("ifddope%da", i + 1), Name("ifddope%db", i + 1), Name("ifddope%db", i + 1), "bttlarge", nullptr});
    }
    add_label(b, p->amount_label, 8, 68, "IFBIDSELAMOUNT");
    add_label(b, p->doses_label, 220, 37, "IFBIDCURPOSSESSION");
    add_label(b, p->most_label, 251, 45, "IFBIDDOPEMAX");
    add_page(b, p->doses, 239, 46, 12, 9, kOrange7);
    set_up(put(b, p->buy, make_button(tables::kBuyDope)), 15, 27, true, {"ifwbttbuya", "ifwbttbuyb", "ifwbttbuyc", nullptr, "bttlarge"});
    add_page(b, p->cost, 26, 53, 50, 11, kWhite9);
    add_sprite(b, p->picture, 72, 34);
}
void refresh_dope(DopeInside* p) {
    InfoPage* const b = &p->base;
    collect_guests(p->leaders.get(), b->thing.get(), is_own_leader);
    p->scroll.men = p->leaders;
    place_scroll_buttons(b, false);
    if (!p->scroll.men->count) return leave();
    refresh_house(b);
    refresh_scroll(&p->scroll);
    p->customer = p->scroll.thing;
    if (const Thing* const t = p->customer.get()) {
        show_middle_title(b, "IFBIDTITMID");
        p->unit.thing = p->customer;
        p->doses_label->force_animation();
        clear(p->doses.get());
        p->shown_doses = doses_of_leader(t);
        print(p->doses.get(), "%d", p->shown_doses);
        force(p->doses.get(), p->most_label.get());
    }
    show_left_title(b, "IFBIDTITLEFT");
    for (const auto& o : p->amounts) o->force_animation();
    p->buy->force_animation();
    if (const DopeButton* const chosen = p->chosen.get()) {
        constexpr int32_t kMost = 99;
        p->picture->select_sequence(chosen->up.get());
        p->picture->force_animation();
        const int32_t cost = logic::dope_cost(chosen_doses(p));
        clear(p->cost.get());
        print(p->cost.get(), "$%d", cost);
        set_enabled(p->buy.get(), cost <= money() && doses_of_leader(p->customer.get()) < kMost);
        p->cost->force_animation();
    } else {
        control::disable(p->buy.get());
    }
    p->amount_label->force_animation();
    refresh_unit_data(&p->unit);
}
void step_dope(DopeInside* p) {
    if (p->customer.get() != p->scroll.thing.get()) call(&p->base, InfoPage::kRefresh);
    if (p->customer && p->shown_doses != doses_of_leader(p->customer.get())) call(&p->base, InfoPage::kRefresh);
}
void choose_doses(DopeInside* p, DopeButton* b) {
    p->chosen.value = guest::to_guest(b);
    call(&p->base, InfoPage::kRefresh);
}
int32_t chosen_doses(const DopeInside* p) { return p->chosen ? doses_of(p->chosen.get()) : 0; }
int32_t doses_of(const DopeButton* b) { return b->doses; }
void on_populate_dope_button(DopeButton* s) {
    XIIIPage* const p = make_page();
    s->number.value = guest::to_guest(p);
    s->cell()->append(p);
    create_page(p, s->left, s->top + 24, 27, 9, font_of(kWhite7));
    print_centered(p, "%d", s->doses);
    body::attach(s->body.get(), p);
}
bool on_press_dope_button(DopeButton* s, Input*) {
    choose_doses(panel()->dope_inside.get(), s);
    return true;
}
bool on_press_buy_dope(XIIIButton* s, Input*) {
    if (!s->enabled) return false;
    const DopeInside* const p = panel()->dope_inside.get();
    give(logic::pack_leader_dope_order(player(), shown_thing(panel())->info->number, p->scroll.thing->info->number, chosen_doses(p)));
    return true;
}

// ---- brothel: a visit, or a girl who works for the player ----------------------------------------------------------------------
GirlScrollButton* construct_girl_button(GirlScrollButton* s, SexInside* inside, int32_t step) {
    button::construct(s);
    s->inside.value = guest::to_guest(inside);
    use_table(s, tables::kGirlScrollButton);
    s->step = step;
    return s;
}
void on_execute_girl_button(GirlScrollButton* s) { scroll_girls(s->inside.get(), s->step); }
void create_sex(SexInside* p) {
    InfoPage* const b = &p->base;
    p->men.value = guest::to_guest(make_list());
    set_up(put(b, p->back, make_button(tables::kBackButton)), 244, 94, true, {"ifbttcluba", "ifbttclubb", nullptr, nullptr, "bttlarge"});
    for (auto& g : p->girls) put(b, g, make_sprite(0));
    set_up(put(b, p->visit, make_button(tables::kVisitButton)), 153, 94, true, {"ifsbttfcka", "ifsbttfckb", "ifsbttfckc", nullptr, "ifsbttfuck"});
    print_centered(add_page(b, p->visit_cost, 152, 84, 30, 10, kWhite9), "$25");
    for (int32_t i = 0; i < SexInside::kGirls; ++i) {
        XIIISprite* const s = p->girls[i].get();
        s->populate();
        set_key(sequence::add_file(sprite::add_sequence(s, kStepsPerPulse, -1), Name("ifup11%c", 'a' + i), 1)->graphic());
        s->set_location(63, 25);
    }
    p->girl = 0;
    const auto add_scroll = [&](Ptr<GirlScrollButton>& place, int32_t step, int32_t x, const Look& look) {
        set_up(put(b, place, make<GirlScrollButton>([&](GirlScrollButton* s) { return construct_girl_button(s, p, step); })), x, 94, true, look);
    };
    add_scroll(p->previous, -1, 11, {"ifwscrlla", "ifwscrllb", "ifwscrllc", nullptr, "bttsmall"});
    add_scroll(p->next, 1, 40, {"ifwscrlra", "ifwscrlrb", "ifwscrlrc", nullptr, "bttsmall"});
    set_up(put(b, p->hire, make_button(tables::kHireButton)), 14, 29, true, {"bttreca", "bttrecb", "bttrecc", nullptr, "bttlarge"});
    print_centered(add_page(b, p->hire_cost, 16, 45, 40, 10, kWhite9), "$50");
    add_page(b, p->quality, 31, 57, 25, 10, kWhite7);
    add_label(b, p->quality_label, 7, 64, "IFBIHQUALITY");
    add_label(b, p->flirts_label, 7, 74, "IFBIHFLIRTS");
    add_page(b, p->flirts, 51, 74, 6, 10, kWhite7);
    add_label(b, p->endurance_label, 7, 84, "IFBIHENDURANCE");
    add_page(b, p->endurance, 51, 83, 12, 10, kWhite7);
    constexpr struct { int32_t stat; addr file; } kStats[SexInside::kStats] = { // IFBIHSTATHEALTH, CONSC, FEAR, ANGER, LOYALTY, STAMINA
        {0, 0x52c6e4}, {1, 0x52c6d4}, {2, 0x52c6c4}, {3, 0x52c6b4}, {6, 0x52c6a0}, {7, 0x52c68c}};
    for (int32_t i = 0; i < SexInside::kStats; ++i) add_stat(b, p->stats[i], kStats[i].stat, kStats[i].file, 230, 30 + i * 10);
}
void refresh_sex(SexInside* p) {
    constexpr int32_t kCheapestGirl = 300, kVisitCost = 50; // the pages show 200 and 25
    InfoPage* const b = &p->base;
    Thing* const house = b->thing.get();
    refresh_house(b);
    collect_guests(p->men.get(), house, thing::is_hard_core);
    p->scroll.men = p->men;
    place_scroll_buttons(b, true);
    refresh_scroll(&p->scroll);
    show_left_title(b, "IFBIHTITLEFT");
    show_middle_title(b, "IFBIHTITMID");
    force(p->visit.get(), p->visit_cost.get(), p->hire.get());
    set_enabled(p->hire.get(), money() >= kCheapestGirl);
    p->customer = p->scroll.thing;
    Thing* const t = p->customer.get();
    if (t) {
        show_right_title(b, thing::name(t));
        for (const auto& s : p->stats) {
            set_stat(s.get(), t);
            s->force_animation();
        }
    } else {
        show_right_title(b, nullptr);
        for (const auto& s : p->stats) s->prevent_animation();
        control::disable(p->visit.get());
    }
    set_enabled(p->visit.get(), t && money() >= kVisitCost);
    force(p->back.get(), p->hire_cost.get(), p->quality_label.get(), p->flirts_label.get(), p->endurance_label.get(), p->quality.get());
    write(p->quality.get(), "%d/5", static_cast<const logic::BuildingInfo&>(*house->info).suit_chick);
    constexpr struct { int32_t cost, flirts, endurance; } kGirls[SexInside::kGirls] = {{200, 2, 30}, {500, 4, 45}, {1000, 8, 60}};
    const auto& girl = kGirls[p->girl];
    clear(p->hire_cost.get());
    print_centered(p->hire_cost.get(), "$%d", girl.cost);
    p->hire_cost->force_animation();
    write(p->flirts.get(), "%d", girl.flirts);
    write(p->endurance.get(), "%d", girl.endurance);
    for (const auto& g : p->girls) g->prevent_animation();
    p->girls[p->girl]->force_animation();
    for (XIIIButton* const o : {p->previous.get(), p->next.get()}) {
        control::enable(o);
        o->force_animation();
    }
    if (p->girl == 0) control::disable(p->previous.get());
    if (p->girl == SexInside::kGirls - 1) control::disable(p->next.get());
}
void scroll_girls(SexInside* p, int32_t step) {
    p->girl += step;
    if (p->girl >= SexInside::kGirls) p->girl = SexInside::kGirls - 1;
    if (p->girl < 0) p->girl = 0;
    call(&p->base, InfoPage::kRefresh);
}
bool on_press_hire(XIIIButton*, Input*) {
    const SexInside* const p = panel()->sex_inside.get();
    if (p->base.thing) give_trade_order(logic::OrderKind::BuyWhore, p->base.thing.get(), p->girl);
    return true;
}
bool on_press_visit(XIIIButton*, Input*) {
    const SexInside* const p = panel()->sex_inside.get();
    if (p->base.thing) give_trade_order(logic::OrderKind::BuyPleasureUnit, p->base.thing.get(), p->scroll.thing->info->number);
    return true;
}

// ---- hotel: men with bombs -----------------------------------------------------------------------------------------------------
void create_hotel(HotelInside* p) {
    InfoPage* const b = &p->base;
    set_up(put(b, p->back, make_button(tables::kBackButton)), 244, 94, true, {"ifbtthotela", "ifbtthotelb", nullptr, nullptr, "bttlarge"});
    add_picture_at(b, p->picture, 45, 35, "HI04");
    add_picture_at(b, p->man, 166, 18, "ifup04", true);
    add_picture_at(b, p->case_picture, 242, 29, "bombcase");
    print(add_page(b, p->cost, 44, 91, 50, 10, kWhite9), "$%d", logic::unit_cost(int32_t(UnitKind::Suit)));
    add_label(b, p->label, 110, 44, "IFBISCURAVAILABLE");
    add_page(b, p->number, 139, 75, 25, 10, kWhite9);
    set_up(put(b, p->recruit, make_button(tables::kRecruitButton)), 35, 73, true, {"BTTReca", "BTTRecb", "BTTRecc", nullptr, "bttlarge"});
}
void refresh_hotel(HotelInside* p) {
    InfoPage* const b = &p->base;
    refresh_house(b);
    show_left_title(b, "IFBISTITLEFT");
    force(p->picture.get(), p->man.get(), p->case_picture.get(), p->cost.get(), p->recruit.get());
    const int32_t men = static_cast<const logic::BuildingInfo&>(*b->thing->info).suit_chick;
    set_enabled(p->recruit.get(), money() >= logic::unit_cost(int32_t(UnitKind::Suit)) && men);
    p->label->force_animation();
    write(p->number.get(), "%d/5", men);
    p->back->force_animation();
}
bool on_press_recruit(XIIIButton* s, Input*) {
    const HotelInside* const p = panel()->hotel_inside.get();
    if (s->enabled && p->base.thing) give_house_order(logic::OrderKind::BuySuit, p->base.thing.get());
    return true;
}
} // namespace hgn::play::shops
