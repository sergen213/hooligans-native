#include "play/info.h"
#include "base/list.h"
#include "play/info_parts.h"
#include "play/running.h"

namespace hgn::play::info_panel {
using namespace info_parts;
namespace {
constexpr auto kThis = port::Convention::Thiscall;
template <class... A> using Tell = port::Original<bool(XIIISprite*, A...)>;
constexpr Tell<Thing*> tell_click_house{"hooligans", 0x433b50, kThis};
constexpr Tell<int32_t, Thing*> tell_select_all{"hooligans", 0x433c30, kThis};
constexpr Tell<int32_t, int32_t, Thing*> tell_select_grade{"hooligans", 0x433ca0, kThis};
constexpr uint32_t kShift = 4, kControl = 8, kAlt = 32; // of Input::flags
enum How : int32_t { kOnly, kAdd, kRemove };      // what a click does with the men that it is for

auto& icons() { return guest::ref<Ptr<UnitIcon>[SelectionPart::kIcons]>(kProgram.at(0x545a10)); }
auto& groups() { return guest::ref<Ptr<GroupIcon>[SelectionPart::kGroups]>(kProgram.at(0x545a50)); }
auto& faces() { return guest::ref<Ptr<Face>[3]>(kProgram.at(0x545a84)); } // the one in the middle is the customer
Labels& line() { return variable<XIIISprite>(0x545aa0); }
Labels& money_label() { return variable<XIIISprite>(0x545aa4); }
Labels& state() { return variable<XIIISprite>(0x545aa8); }
Labels& state_label() { return variable<XIIISprite>(0x545aac); }
Labels& house_label() { return variable<XIIISprite>(0x545ab0); }
Ptr<XIIIPage>& money_page() { return variable<XIIIPage>(0x545ab4); }
Ptr<XIIIPage>& name_page() { return variable<XIIIPage>(0x545ab8); }
Ptr<XIIIPage>& unused_page() { return variable<XIIIPage>(0x545ac0); }
Labels& health_label() { return variable<XIIISprite>(0x545b70); }
Labels& damage_label() { return variable<XIIISprite>(0x545b74); }
Labels& armour_label() { return variable<XIIISprite>(0x545b78); }
Ptr<XIIIPage>& damage_page() { return variable<XIIIPage>(0x545b7c); }
Ptr<XIIIPage>& armour_page() { return variable<XIIIPage>(0x545b80); }
Ptr<XIIIPage>& customer_page() { return variable<XIIIPage>(0x545b84); }
Ptr<HealthBar>& customer_health() { return variable<HealthBar>(0x545b88); }
Ptr<InfoPanel>& owner() { return variable<InfoPanel>(0x545bc8); }

void select(Thing* t, How how) { running::select_unit(running::mission(), t, how); }
void select_nobody() { select(nullptr, kOnly); }
How how_of(uint32_t flags) { return flags & kShift ? kAdd : flags & kControl ? kRemove : kOnly; }
void attach_page(XIIISprite* s, XIIIPage* p) { body::attach(s->body.get(), p); }
XIIIPage* add_icon_picture(XIIISprite* s, Ptr<XIIIPage>& place, int32_t x, int32_t y, const char* file) { // hidden until it is needed
    XIIIPage* const p = make_page();
    place.value = guest::to_guest(p);
    s->cell()->append(p);
    p->create_from_picture(x, y, Name(file), nullptr, true);
    set_key(p->paper.get());
    attach_page(s, p);
    return p;
}
XIIISprite* add_icon_health(XIIISprite* s, Ptr<XIIISprite>& place) {
    XIIISprite* const health = make_sprite(0);
    place.value = guest::to_guest(health);
    s->cell()->append(health);
    health->populate();
    body::attach(s->body.get(), health);
    return health;
}
void set_visible(XIIIAnimator* s, bool on) { on ? s->force_animation() : s->prevent_animation(); }
} // namespace

// ---- helpers of the pages ------------------------------------------------------------------------------------------
void put(InfoPage*, XIIINode* n) { owner()->append(n); }
void add_picture(XIIISprite* label, const char* file) {
    Sequence* const q = sprite::add_sequence(label, kStepsPerPulse, -1);
    if (file) sequence::add_file(q, Name(file), 1);
}
void create_label(XIIISprite* s, int32_t x, int32_t y, const char* file) {
    s->set_location(x, y);
    add_picture(s, file);
}
void show_picture(XIIISprite* label, int32_t i) { label->select_sequence(static_cast<Sequence*>(label->at(i))); }
namespace {
void show_title(XIIISprite* s, const char* file) {
    if (!file) return s->prevent_animation();
    s->select_sequence(nullptr);
    s->clear();
    add_picture(s, file);
    s->force_animation();
}
} // namespace
void show_left_title(InfoPage*, const char* file) { show_title(left_title().get(), file); }
void show_middle_title(InfoPage*, const char* file) { show_title(middle_title().get(), file); }
void show_right_title(InfoPage*, const char* file) { show_title(right_title().get(), file); }
void create(InfoPage* b) { call(b, InfoPage::kCreate); }
void create_filler(InfoPage* b) {
    const auto add = [](Font f, addr name, int32_t height, int32_t space) {
        XIIIFontNode* const font = panels::add_font(program_text(name), height, space, 1);
        variable<XIIIFontNode>(f).value = guest::to_guest(font);
        font::load_plain(font, '!', 0x60);
    };
    add(kOrange9, 0x52c89c, 9, 4);
    add(kWhite9, 0x529c18, 9, 3);
    add(kWhite7, 0x52a80c, 7, 3);
    add(kOrange7, 0x52a804, 7, 3);
    for (int32_t c = 'a'; c <= 'z'; ++c)          // these fonts have only capital letters
        for (const Font f : {kOrange9, kWhite9, kOrange7, kWhite7}) call(font_of(f), font::kSetLetter, c, font_of(f)->letters[c - 'a' + 'A'].get());
    for (const auto& [title, x] : {std::pair{&left_title(), 7}, {&middle_title(), 108}, {&right_title(), 221}}) add_sprite(b, *title, x, 14);
}

// ---- icon of a man -------------------------------------------------------------------------------------------------
void on_populate_icon(UnitIcon* s) {
    call(s, XIIISprite::kSetInput, true);
    add_icon_health(s, s->health)->set_location(30, 0);
    add_icon_picture(s, s->arrest, 0, 0, "siarrest");
    s->is_arrested = false;
    XIIIFontNode* const font = panels::add_font(Name("IGFF8ZW"), 9, 3, 1);
    font::load_plain(font, '!', '_');
    XIIIPage* const grade = make_page();
    s->grade.value = guest::to_guest(grade);
    s->cell()->append(grade);
    create_page(grade, 0, 0, 10, 10, font, true);
    attach_page(s, grade);
    grade->set_location(0, 0);
    s->shown_grade = 0;
    add_icon_picture(s, s->cup, 16, 11, "sicup");
    s->has_cup = false;
    add_icon_picture(s, s->flirt, 0, 19, "siflirt");
    s->can_flirt = false;
    s->prevent_animation();
}
bool on_click_icon(UnitIcon* s, Input* i) {       // left: orders for him; right: all of his kind
    const auto is_kind = [s](const Thing* t) { return t && t->info->picture == s->thing->info->picture; };
    if (i->key & 1) {
        call(the_mission(), MissionLevel::kClickThing, s->thing.get(), (i->flags & (kShift | kControl)) << 1 | (i->flags & kAlt) | 1);
        return true;
    }
    if (!(i->key & 2)) return true;
    const Thing* const house = shown_thing(panel());
    const XIIIList* const men = house ? house->contents.get() : panels::selected();
    if (i->flags & kControl) each_man(men, [&](Thing* t) { if (t && t->selection && is_kind(t)) select(t, kRemove); });
    else if (i->flags & kShift) each_man(men, [&](Thing* t) { if (t && !t->selection && is_kind(t)) select(t, kAdd); });
    else {
        select_nobody();
        each_man(men, [&](Thing* t) { if (is_kind(t)) select(t, kAdd); });
    }
    return true;
}
void set_thing(UnitIcon* s, Thing* t) {
    if (s->thing.get() == t && s->shown_grade == grade_of(t)) return;
    s->thing.value = guest::to_guest(t);
    s->shown_grade = grade_of(t);
    if (!s->thing) return s->stop_animation();
    XIIIPage* const p = s->grade.get();
    clear(p);
    set_x(p, s->shown_grade == 1 ? 3 : 2);
    if (kind_of(t) != UnitKind::Chick && s->shown_grade) print(p, "%d", s->shown_grade);
    s->select_sequence(face_of(static_cast<InfoPanel*>(s->cell()), t, false));
    if (s->sequence) s->force_animation();
}
void do_select_frame_icon(UnitIcon* s) {
    if (!s->thing || s->invisible) return;
    auto* const p = static_cast<InfoPanel*>(s->cell());
    XIIISprite* const health = s->health.get();
    call(health, XIIISprite::kSetInvisible, false);
    show_meter(health, s->thing->info->health, p->vertical, p->vertical_count);
    if (health->sequence) health->start_animation();
    Sequence* const face = face_of(p, s->thing.get(), s->thing->selection && s->marks_selected);
    if (s->sequence.get() != face) s->select_sequence(face);
    s->is_arrested = has_status(s->thing.get(), logic::status::kArrested);
    set_visible(s->arrest.get(), s->is_arrested);
    s->has_cup = has_status(s->thing.get(), logic::status::kHasCup);
    set_visible(s->cup.get(), s->has_cup);
    constexpr uint32_t kFlirts = 1u << 20;
    s->can_flirt = has_status(s->thing.get(), kFlirts);
    set_visible(s->flirt.get(), s->can_flirt);
}
void set_marks_selected(UnitIcon* s, bool on) { s->marks_selected = on; }

// ---- icon of a group -------------------------------------------------------------------------------------------------
void on_populate_group(GroupIcon* s) {
    call(s, XIIISprite::kSetInput, true);
    XIIIPage* const p = make_page();
    s->numbers.value = guest::to_guest(p);
    s->cell()->append(p);
    attach_page(s, p);
    create_page(p, 0, 31, 29, 12, font_of(kWhite7));
    s->men.value = guest::to_guest(make_list());
    s->select_sequence(face_of_kind(static_cast<InfoPanel*>(s->cell()), s->kind, false));
    add_icon_picture(s, s->cup, 0, 9, "cupicn")->prevent_animation();
    s->has_cup = false;
}
void on_free_group(GroupIcon* s) { base::destroy_object(s->men.get()); }
namespace {
class Men {                                       // remembers them while the list of the selected changes
    port::Temporary<base::List> list_;
public:
    Men() { base::construct_list(kProgram, &*list_); }
    ~Men() {
        list_->clear();
        base::destruct_object(kProgram, &*list_);
    }
    Men(const Men&) = delete;
    Men& operator=(const Men&) = delete;
    void add(Thing* t) {
        constexpr uint32_t kSetData = base::Object::kObjectSlots;
        auto* const n = make<base::DataNode>([](base::DataNode* o) { return base::construct_data_node(kProgram, o); });
        list_->append(n);
        call(n, kSetData, t);
    }
    void clear() { list_->clear(); }
    template <class F> void each(F f) const {
        for (const base::Node* n = list_->first.get(); n; n = n->next.get())
            if (auto* const t = guest::ptr<Thing>(static_cast<const base::DataNode*>(n)->data)) f(t);
    }
};
} // namespace
bool on_click_group(GroupIcon* s, Input* i) {     // left: one man more or less; right: all of them
    Men men;
    const XIIIList* const all = s->men.get();
    if (!(i->key & 1)) {
        each_man(all, [&](Thing* t) { men.add(t); });
        if (i->flags & kControl) men.each([](Thing* t) { if (t->selection) select(t, kRemove); });
        else if (i->flags & kShift) men.each([](Thing* t) { if (!t->selection) select(t, kAdd); });
        else if (i->key & 2) {
            select_nobody();
            men.each([](Thing* t) { select(t, kAdd); });
        }
        return true;
    }
    const auto find = [all](auto wanted) -> Thing* {
        for (const XIIINode* n = all->first.get(); n; n = n->next.get()) if (Thing* const t = panels::thing_of(n); t && wanted(t)) return t;
        return nullptr;
    };
    if (i->flags & kControl) {
        if (Thing* const t = find([](const Thing* o) { return bool(o->selection); })) select(t, kRemove);
    } else if (i->flags & kShift) {
        Thing* last = nullptr;
        each_man(all, [&](Thing* t) { if (t && !t->selection) last = t; });
        if (last) select(last, kAdd);
    } else if (Thing* const next = find([](const Thing* o) { return !o->selection; })) {
        each_man(all, [&](Thing* t) { if (t && t->selection) men.add(t); });
        select_nobody();
        men.each([](Thing* t) { select(t, kAdd); });
        men.clear();
        select(next, kAdd);
    } else if (all->first && panels::thing_of(all->first.get())) {
        select(panels::thing_of(all->first.get()), kOnly);
    }
    return true;
}
void do_select_frame_group(GroupIcon* s) {
    int32_t chosen = 0;
    bool has_cup = false;
    each_man(s->men.get(), [&](const Thing* t) {
        if (!t || !t->selection) return;
        ++chosen;
        has_cup |= has_status(t, logic::status::kHasCup);
    });
    s->has_cup = has_cup;
    set_visible(s->cup.get(), has_cup);
    const int32_t count = s->men->count;
    if (count == s->shown_count && chosen == s->shown_selected) return;
    s->shown_selected = chosen;
    s->shown_count = count;
    XIIIPage* const p = s->numbers.get();
    clear(p);
    const bool counts = s->counts_selected && chosen;
    s->select_sequence(face_of_kind(static_cast<InfoPanel*>(s->cell()), s->kind, counts));
    if (counts) print_centered(p, "%d/%d", chosen, count);
    else print_centered(p, "%d", count);
}
void begin_group(GroupIcon* s, bool counts_selected) {
    s->shown_count = -1;
    s->counts_selected = counts_selected;
}
void empty_group(GroupIcon* s) { s->men->clear(); }
void add_to_group(GroupIcon* s, Thing* t) { add_node(s->men.get(), t); }

// ---- the men -----------------------------------------------------------------------------------------------------------
void create_selection(SelectionPart* p) {
    InfoPage* const b = base_of(p);
    info_parts::put(b, group_label(), make_page())->create_from_picture(70, 79, Name("IFSMULTI"), font_of(kWhite9), true);
    set_up(info_parts::put(b, select_all(), make_button(tables::kSelectAll)), 256, 60, false, {"BTTSela", "BTTSelb", "BTTSelc", nullptr, "bttlarge"});
    for (int32_t i = 0; i < SelectionPart::kIcons; ++i) {
        auto* const s = make_sprite<UnitIcon>(tables::kUnitIcon);
        s->thing.value = s->health.value = 0;
        s->marks_selected = false;
        info_parts::put(b, icons()[i], s);
        s->populate();
        s->set_location(8 + i % 8 * 39, i < 8 ? 21 : 66);
    }
    constexpr int32_t kNoKind = 18;               // no man has this kind; so other ones are missing in a large group
    constexpr int32_t kKinds[SelectionPart::kGroups] = {10, 7, 12, 9, 2, kNoKind, 1, 11, 4};
    for (int32_t i = 0; i < SelectionPart::kGroups; ++i) {
        auto* const s = make_sprite<GroupIcon>(tables::kGroupIcon);
        s->kind = kKinds[i];
        s->men.value = 0;
        s->shown_selected = 0;
        info_parts::put(b, groups()[i], s);
        s->populate();
    }
    p->most = 16;
    p->can_be_unit = true;
    p->shows_inside = false;
}
void refresh_selection(SelectionPart* p) {
    const XIIIList* men = panels::selected();
    if (const Thing* const house = p->shows_inside ? shown_thing(panel()) : nullptr) men = house->contents.get();
    int32_t left = men->count;                    // who can still get orders
    const auto each_unit = [men](auto f) {
        for (const XIIINode* n = men->first.get(); n; n = n->next.get()) if (auto* const t = object_cast<Thing>(guest::ptr(n->data))) f(t);
    };
    if (p->most < left) {
        for (const auto& g : groups()) {
            empty_group(g.get());
            g->prevent_animation();
            begin_group(g.get(), !p->can_be_unit);
        }
        each_unit([&](Thing* t) {
            if (!t->is_unit()) return;
            if (!t->info->owner || t->is_out_of_play()) return void(--left);
            for (const auto& g : groups()) if (g->kind == t->info->picture) add_to_group(g.get(), t);
        });
        int32_t x = 9;
        for (const auto& g : groups()) {
            if (!g->men->count) continue;
            g->force_animation();
            g->set_location(x, 16);
            begin_group(g.get(), p->shows_inside);
            x += 31;
        }
        if (p->can_be_unit) group_label()->force_animation();
    } else if (!p->can_be_unit || left != 1) {
        const Ptr<UnitIcon>* icon = icons();
        each_unit([&](Thing* t) {
            if (!t->is_unit()) return;
            if (!t->info->owner) return void(--left);
            if (kind_of(t) == UnitKind::Supporter || t->is_out_of_play() || !(t->selection || p->shows_inside)) return;
            set_thing(icon->get(), t);
            icon->get()->force_animation();
            set_marks_selected(icon->get(), p->shows_inside);
            ++icon;
        });
    } else {
        call(panel()->unit.get(), InfoPage::kRefresh);
    }
    set_enabled(select_all().get(), left >= 1);
}

// ---- the customer ------------------------------------------------------------------------------------------------------
namespace {
bool scroll_faces(const ScrollFacesButton* b) {
    auto* const p = object_cast<ScrollPart>(panel()->page.get());
    if (!p) return false;                         // the shop was left while the button was still pressed; the original reads from address 4 then
    set_place(p, p->place + (b->forward ? 1 : -1));
    return true;
}
} // namespace
void on_execute_scroll(ScrollFacesButton* b) { if (!b->moved) scroll_faces(b); }
void do_select_frame_scroll(ScrollFacesButton* b) { b->moved = b->pressed && scroll_faces(b); }
void on_populate_face(Face* s) {
    call(s, XIIISprite::kSetInput, true);
    s->prevent_animation();
    s->is_selected = false;
}
void set_face(Face* s, Thing* t) {
    if (s->thing.get() == t) return;
    s->thing.value = guest::to_guest(t);
    if (!t) return s->stop_animation();
    s->select_sequence(face_of(static_cast<InfoPanel*>(s->cell()), t, s->is_selected));
    if (s->sequence) s->force_animation();
}
void create_scroll(ScrollPart* p) {
    InfoPage* const b = base_of(p);
    const auto add = [b](Ptr<ScrollFacesButton>& place, bool forward, int32_t x, const Look& look) {
        auto* const o = make_button<ScrollFacesButton>(tables::kScrollFaces);
        o->forward = forward;
        o->moved = false;
        set_up(info_parts::put(b, place, o), x, 94, true, look);
    };
    add(scroll_left(), false, 137, {"ifwscrlla", "ifwscrllb", "ifwscrllc", nullptr, "bttsmall"});
    add(scroll_right(), true, 166, {"ifwscrlra", "ifwscrlrb", "ifwscrlrc", nullptr, "bttsmall"});
    for (int32_t i = 0; i < 3; ++i) {
        auto* const s = make_sprite<Face>(tables::kFace);
        s->thing.value = 0;
        s->is_selected = false;
        info_parts::put(b, faces()[i], s);
        s->populate();
        s->set_location(117 + i * 33, 45);
    }
}
void set_place(ScrollPart* p, int32_t place) {
    p->place = place;
    call(base_of(p), InfoPage::kRefresh);
}
void refresh_scroll(ScrollPart* p) {
    Thing* const house = base_of(p)->thing.get();
    if (house) house->beer_cost_or_customer_index = p->place;
    if (!house || !p->men) {
        for (const auto& f : faces()) f->prevent_animation();
        control::disable(scroll_left().get());
        control::disable(scroll_right().get());
        p->thing.value = 0;
        return;
    }
    if (p->men->count <= p->place) p->place = p->men->count - 1;
    if (p->place < 0) p->place = 0;
    force(scroll_left().get(), scroll_right().get());
    if (const XIIINode* const n = p->men->at(p->place)) {
        set_face(faces()[1].get(), panels::thing_of(n));
        faces()[1]->force_animation();
        const auto show = [](Face* f, const XIIINode* man, XIIIButton* b) {
            set_face(f, man ? panels::thing_of(man) : nullptr);
            set_visible(f, man);
            set_enabled(b, man);
        };
        show(faces()[0].get(), n->previous.get(), scroll_left().get());
        show(faces()[2].get(), n->next.get(), scroll_right().get());
    }
    p->thing = faces()[1]->thing;
}
void place_scroll_buttons(InfoPage*, bool wide) {
    scroll_left()->set_location(wide ? 124 : 137, 94);
    scroll_right()->set_location(wide ? 179 : 166, 94);
}

// ---- icon of a house ---------------------------------------------------------------------------------------------------
namespace {
int32_t picture_of_house(Thing* t) { return t->is_vehicle() ? 0 : t->building_kind(); }
} // namespace
void on_execute_house(HouseIcon* s) {
    if (!tell_click_house(panels::tutorial(), s->thing.get())) return;
    if (s->sound) s->sound->play(nullptr);
    show(panel(), s->thing.get(), true);
    s->select_sequence(s->pictures.get()[picture_of_house(s->thing.get())].get());
    refresh(panel());
}
void on_populate_house(HouseIcon* s) {
    call(s, XIIISprite::kSetInput, true);
    XIIISprite* const health = add_icon_health(s, s->health);
    health->set_location(s->left + 7, s->top + 42);
    s->prevent_animation();
    s->pictures.value = allocate(2 * HouseIcon::kKinds * sizeof(addr));
    s->sounds.value = allocate(HouseIcon::kKinds * sizeof(addr));
    const auto load = [s](int32_t i, addr name) { // the number is written into the text of the program
        Sequence* const q = make<Sequence>([](Sequence* o) { return sequence::construct(o); });
        s->pictures.get()[i].value = guest::to_guest(q);
        s->append(q);
        call(q, Sequence::kSetFramesPerPulse, kStepsPerPulse);
        call(q, Sequence::kSetRepeats, -1);
        char* const digits = guest::ptr<char>(kProgram.at(name)) + 4;
        digits[0] = char('0' + i % HouseIcon::kKinds / 10);
        digits[1] = char('0' + i % HouseIcon::kKinds % 10);
        return sequence::add_file(q, program_text(name), 1);
    };
    constexpr addr kUsual = 0x52ba64, kUnderMouse = 0x52ba5c; // "IFBI00", "IFBI00S"
    for (int32_t i = 0; i < HouseIcon::kKinds; ++i) {
        set_key(load(i, kUsual)->graphic());
        auto* const sounds = static_cast<XIIILevel*>(guest::ptr<XIIIList>(s->cell()->list.value))->sounds.get();
        s->sounds.get()[i].value = guest::to_guest(sounds->add_loaded(program_text(kUsual)));
        if (XIIIMediaNode* const m = s->sounds.get()[i].get()) call(m, XIIIMediaNode::kSetRepeats, 1);
    }
    for (int32_t i = 0; i < HouseIcon::kKinds; ++i) {
        const int32_t place = i + HouseIcon::kKinds;
        XIIIGraphicNode* const g = load(place, kUnderMouse)->graphic();
        if (g && g->data) {
            set_key(g);
            continue;
        }
        base::destroy_object(s->pictures.get()[place].get());
        s->pictures.get()[place] = s->pictures.get()[i];
    }
}
void set_house(HouseIcon* s, Thing* t) {
    s->thing.value = guest::to_guest(t);
    if (!t) return s->stop_animation();
    call(s, XIIIButton::kSetUp, s->pictures.get()[picture_of_house(t)].get());
    call(s, XIIIButton::kSetHilited, s->pictures.get()[t->is_vehicle() ? 0 : HouseIcon::kKinds + t->building_kind()].get());
    if (t->is_vehicle()) s->sound.value = 0;
    else s->sound = s->sounds.get()[t->building_kind()];
    s->force_animation();
}
void do_select_frame_house(HouseIcon* s) {
    if (!s->thing || s->invisible) return;
    const auto* const p = static_cast<InfoPanel*>(s->cell());
    XIIISprite* const health = s->health.get();
    call(health, XIIISprite::kSetInvisible, false);
    show_meter(health, s->thing->info->health, p->horizontal, p->horizontal_count);
    if (health->sequence) health->start_animation();
}

// ---- houses --------------------------------------------------------------------------------------------------------------
void create_house(SelectionPart* p) {
    InfoPage* const b = base_of(p);
    add_label(b, house_label(), 11, 68, nullptr);
    for (const char* const file : {"IFBIBUILDINGRESIDENTIAL", "IFBIBUILDINGCOMMERCIAL", "IFBIBUILDINGPUB", "IFBIBUILDINGDOPEHOUSE", "IFBIBUILDINGWEAPONSHOP", "IFBIBUILDINGWHOREHOUSE",
             "IFBIBUILDINGHOTEL", "IFBIBUILDINGSTRUCTURE", "IFBIBUILDINGPUBLIC", static_cast<const char*>(nullptr), static_cast<const char*>(nullptr), "IFBIBUILDINGBANK", "IFBIBUILDINGPOLICE",
             static_cast<const char*>(nullptr), "IFBIBUILDINGSHACK", "IFBIBUILDINGVEHICLE"})
        add_picture(house_label().get(), file);
    add_page(b, name_page(), 18, 83, 120, 12, kOrange7);
    add_label(b, money_label(), 191, 75, "IFBIGOODS");
    add_page(b, money_page(), 256, 78, 64, 14, kWhite9);
    add_label(b, state_label(), 191, 88, "IFBISTATE");
    add_label(b, state(), 254, 88, nullptr);
    for (const char* const file : {"IFBISTATEINTACT", "IFBISTATEOPENED", "IFBISTATETRASHED", "IFBISTATEREPAIRING"}) add_picture(state().get(), file);
    auto* const icon = make_button<HouseIcon>(tables::kHouseIcon);
    icon->health.value = 0;
    icon->unknown_14c = icon->unknown_14d = false;
    set_up(info_parts::put(b, house_icon(), icon), 146, 65, false, {});
    add_page(b, unused_page(), 81, 98, 50, 14, kWhite9);
    add_picture_at(b, line(), 22, 60, "linehor");
    p->most = 8;
    p->can_be_unit = false;
    p->shows_inside = true;
}
void refresh_house(SelectionPart* p) {
    constexpr int32_t kShack = 15;
    Thing* const house = base_of(p)->thing.get();
    const int32_t kind = house->building_kind();
    refresh_selection(p);
    force(line().get(), house_label().get());
    show_picture(house_label().get(), kind);
    money_label()->force_animation();
    clear(money_page().get());
    print(money_page().get(), "$ %i", house->is_building() ? static_cast<const logic::BuildingInfo&>(*house->info).money : 0);
    force(money_page().get(), state_label().get());
    if (uint32_t(house->action) <= 3) show_picture(state().get(), house->action + 1);
    state()->force_animation();
    bool may_enter = house->info->owner == player();
    if (!house->info->owner) each_man(house->contents.get(), [&](const Thing* t) { may_enter |= t && t->info->owner == player(); });
    house_icon()->force_animation();
    set_house(house_icon().get(), house);
    set_enabled(house_icon().get(), may_enter);
    select_all()->force_animation();
    if (kind != kShack) return;
    prevent(house_label().get(), name_page().get(), money_label().get(), money_page().get(), state_label().get(), state().get(), unused_page().get(), house_icon().get());
}
void create_pub(SelectionPart* p) {
    p->most = 8;
    p->can_be_unit = false;
    p->shows_inside = true;
}
void refresh_pub(SelectionPart* p) {
    refresh_house(p);
    name_page()->force_animation();
    clear(name_page().get());
    print_centered(name_page().get(), "\"%s\"", thing::name(base_of(p)->thing.get()));
}
void refresh_vehicle(SelectionPart* p) {
    constexpr int32_t kVehicle = 16;
    refresh_selection(p);
    force(line().get(), house_label().get());
    show_picture(house_label().get(), kVehicle);
    prevent(money_label().get(), money_page().get(), state_label().get(), state().get());
    house_icon()->force_animation();
    set_house(house_icon().get(), base_of(p)->thing.get());
    control::disable(house_icon().get());
    select_all()->force_animation();
}

// ---- houses where all men can be served at once -----------------------------------------------------------------------------
namespace {
constexpr int32_t kGradeLeft[] = {211, 222, 233, 245};
void add_grade_button(InfoPage* b, Ptr<GradeButton>& place, int32_t grade) {
    auto* const o = make_button<GradeButton>(tables::kGradeButton);
    o->grade = grade;
    set_up(info_parts::put(b, place, o), kGradeLeft[grade], 60, false, {Name("ifw%d", grade), Name("ifw%ds", grade), Name("ifw%dd", grade), nullptr, "bttsmall"});
}
void add_cost(InfoPage* b, Ptr<XIIIPage>& place) { add_page(b, place, 81, 88, 60, 10, kWhite9); }
void show_cost(XIIIPage* p, int32_t cost) {
    clear(p);
    print(p, "$%d", cost);
    p->force_animation();
}
void create_party(PartyDetails* p, addr table, const Look& look) {
    InfoPage* const b = &p->base;
    set_up(info_parts::put(b, p->button, make_button(table)), 26, 83, false, look);
    add_cost(b, p->cost);
    create_pub(p);
}
} // namespace
void create_weapon_shop(WeaponShopDetails* p) {
    InfoPage* const b = &p->base;
    print(add_page(b, p->label, 182, 63, 42, 7, kOrange7), "UPGR LVL");
    if (house_icon()) call(p->label.get(), XIIINode::kMoveAfter, house_icon().get());
    for (int32_t i = 0; i < 4; ++i) add_grade_button(b, p->grades[i], i);
    set_up(info_parts::put(b, p->upgrade, make_button(tables::kUpgradeAll)), 26, 83, false, {"ifwupgrall", "ifwupgralls", "ifwupgralld", nullptr, "bttlarge"});
    add_cost(b, p->cost);
    create_pub(p);
    for (const auto& o : p->grades) control::disable(o.get());
    control::disable(p->upgrade.get());
}
void refresh_weapon_shop(WeaponShopDetails* p) {
    refresh_house(p);
    p->label->force_animation();
    for (const auto& o : p->grades) o->force_animation();
    p->upgrade->force_animation();
    if (!thing::has_guests(p->base.thing.get())) {
        for (const auto& o : p->grades) control::disable(o.get());
        control::disable(p->upgrade.get());
        p->cost->prevent_animation();
        return;
    }
    if (const uint32_t level = uint32_t(tech_level()); level <= 3)
        for (int32_t i = int32_t(level); i >= 0; --i) control::enable(p->grades[i].get());
    int32_t cost = 0;
    bool is_useful = false;
    each_man(panels::selected(), [&](const Thing* t) {
        const int32_t grade = grade_of(t);
        is_useful |= grade < tech_level();
        if (is_in_shown_house(t) && grade < 3) cost += logic::weapon_cost(t->info->picture, grade, grade + 1);
    });
    set_enabled(p->upgrade.get(), is_useful && cost <= money());
    show_cost(p->cost.get(), cost);
}
void create_dope_house(PartyDetails* p) { create_party(p, tables::kDopeAll, {"ifddopeall", "ifddopealls", "ifddopealld", nullptr, nullptr}); }
void refresh_dope_house(PartyDetails* p) {
    refresh_house(p);
    p->button->force_animation();
    if (!thing::has_guests(p->base.thing.get())) {
        control::disable(p->button.get());
        p->cost->prevent_animation();
        return;
    }
    p->cost->force_animation();
    clear(p->cost.get());
    int32_t men = 0;
    each_man(panels::selected(), [&](const Thing* t) { men += is_in_shown_house(t) && !t->is_leader(); });
    const int32_t cost = logic::dope_cost(men);
    show_cost(p->cost.get(), cost);
    set_enabled(p->button.get(), cost <= money() && cost > 0);
    bool has_leader = false;
    each_man(p->base.thing->contents.get(), [&](const Thing* t) { has_leader |= t && t->is_leader() && t->info->owner == player(); });
    set_enabled(house_icon().get(), has_leader);
}
void create_sex_house(PartyDetails* p) { create_party(p, tables::kSexAll, {"ifsSexall", "ifsSexalls", "ifsSexalld", nullptr, nullptr}); }
void refresh_sex_house(PartyDetails* p) {
    constexpr int32_t kVisitCost = 25;
    refresh_house(p);
    p->button->force_animation();
    if (!thing::has_guests(p->base.thing.get())) return;
    int32_t cost = 0;
    each_man(panels::selected(), [&](const Thing* t) { if (is_in_shown_house(t) && !has_no_weapon(t)) cost += kVisitCost; });
    p->cost->force_animation();
    show_cost(p->cost.get(), cost);
    set_enabled(p->button.get(), cost <= money() && cost > 0);
}
void create_shack(ShackDetails* p) {
    InfoPage* const b = &p->base;
    for (int32_t i = 0; i < 4; ++i) {
        add_grade_button(b, p->grades[i], i);
        set_key(static_cast<const Sequence*>(static_cast<XIIINode*>(p->grades[i]->first.get()))->first_frame()->graphic());
    }
    XIIIFontNode* const font = panels::add_font(Name("IGFF8ZW"), 9, 3, 1);
    font::load_plain(font, '!', '_');
    p->unknown_66 = 0;
    constexpr const char* kFiles[4] = {"ifwlvl%d", "ifw12%d", "ifw10%d", "ifwdope"};
    for (int32_t i = 0; i < 4; ++i) {
        for (int32_t j = 0; j < 3; ++j) {
            XIIIPage* const s = info_parts::put(b, p->pictures[i][j], make_page());
            s->create_from_picture(79 + i * 42, 69, Name(kFiles[i], j + 1), nullptr, true);
            set_key(s->paper.get());
        }
        create_page(info_parts::put(b, p->numbers[i], make_page()), 90 + i * 42, 101, 20, 10, font, true);
    }
    add_label(b, p->label, 251, 75, "IFBIWEAPONSTORAGE");
    add_sprite(b, p->health, 273, 101);
    set_up(info_parts::put(b, p->grab, make_button(tables::kGrab)), 14, 79, false, {"ifwsgraba", "ifwsgrabb", "ifwsgrabc", nullptr, nullptr});
    create_pub(p);
}
void refresh_shack(ShackDetails* p) {
    refresh_house(p);
    call(p->grab.get(), XIIISprite::kSetInvisible, false);
    p->grab->force_animation();
    if (thing::has_guests(p->base.thing.get())) for (const auto& o : p->grades) control::enable(o.get());
    for (const auto& o : p->grades) o->force_animation();
    p->label->force_animation();
    call(p->health.get(), XIIISprite::kSetInvisible, false);
    p->health->force_animation();
    call(&p->base, InfoPage::kStep);
}
void step_shack(ShackDetails* p) {
    const Thing* const house = p->base.thing.get();
    if (house && !p->health->invisible) {
        show_meter(p->health.get(), house->info->health, panel()->horizontal, panel()->horizontal_count);
        if (p->health->sequence) p->health->force_animation();
    }
    const auto& store = static_cast<const logic::ShackInfo&>(*house->info);
    bool can_grab = false;
    if (store.dope + store.ammo + store.molotovs + store.guns + store.weapon_count) each_man(panels::selected(), [&](const Thing* t) {
        if (can_grab || !is_in_shown_house(t) || grade_of(t) >= store.weapon_grade) return;
        can_grab = (kind_of(t) == UnitKind::Leader ? store.guns : kind_of(t) == UnitKind::Hooligan ? store.molotovs : store.weapon_count) != 0;
    });
    set_enabled(p->grab.get(), can_grab);
    const int32_t numbers[4] = {store.weapon_count, store.molotovs, store.guns, store.dope};
    for (int32_t i = 0; i < 4; ++i) {
        for (int32_t j = 0; j < 3; ++j) set_visible(p->pictures[i][j].get(), j + 1 == store.weapon_grade);
        clear(p->numbers[i].get());
        print_centered(p->numbers[i].get(), "%d", numbers[i]);
        p->numbers[i]->force_animation();
    }
}
namespace {
Thing* shown_house(int32_t kind) {                // null when another page is shown
    Thing* const t = shown_thing(panel());
    return t && t->building_kind() == kind ? t : nullptr;
}
} // namespace
void on_execute_dope_all(XIIIButton*) { if (const Thing* const t = shown_house(4)) give_house_order(logic::OrderKind::BuyDope, t); }
void on_execute_upgrade_all(XIIIButton*) { if (const Thing* const t = shown_house(5)) give_house_order(logic::OrderKind::Upgrade, t); }
void on_execute_sex_all(XIIIButton*) { if (const Thing* const t = shown_house(6)) give_house_order(logic::OrderKind::BuyPleasure, t); }
void on_execute_grab(XIIIButton*) {               // weapons for all, and the dope for the first leader
    const Thing* const shack = shown_house(15);
    if (!shack) return;
    if (const int32_t doses = static_cast<const logic::ShackInfo&>(*shack->info).dope; doses > 0)
        for (const XIIINode* n = panels::selected()->first.get(); n; n = n->next.get()) {
            const Thing* const t = panels::thing_of(n);
            if (!t || kind_of(t) != UnitKind::Leader || t->container.get() != shack) continue;
            give(logic::pack_leader_dope_order(player(), shack->info->number, t->info->number, doses));
            break;
        }
    give_house_order(logic::OrderKind::Upgrade, shack);
}
namespace {
template <class Wanted> void select_in_house(const Thing* house, How how, Wanted wanted) {
    if (how == kOnly) select_nobody();
    each_man(house->contents.get(), [&](Thing* t) { if (wanted(t)) select(t, how == kRemove ? kRemove : kAdd); });
}
} // namespace
bool on_click_select_all(XIIIButton* b, Input* i) {
    Thing* const t = b->enabled ? shown_thing(panel()) : nullptr;
    if (!t || !t->contents) return true;
    const How how = how_of(i->flags);
    if (tell_select_all(panels::tutorial(), how, t)) select_in_house(t, how, [](const Thing*) { return true; });
    return true;
}
bool on_click_grade(GradeButton* b, Input* i) {
    Thing* const house = b->enabled ? shown_thing(panel()) : nullptr;
    if (!house || !house->contents) return true;
    const How how = how_of(i->flags);
    if (tell_select_grade(panels::tutorial(), b->grade, how, house)) select_in_house(house, how, [b](const Thing* t) { return t && grade_of(t) == b->grade; });
    return true;
}

// ---- one man ----------------------------------------------------------------------------------------------------------------
UnitPose* construct_pose(UnitPose* s) {
    sprite::construct(s);
    use_table(s, tables::kPose);
    s->pictures.value = allocate(UnitPose::kPoses * sizeof(addr));
    return s;
}
void destruct_pose(UnitPose* s) {
    guest::free(s->pictures.value);
    base::destruct_object(kProgram, s);
}
void on_populate_pose(UnitPose* s) {
    for (int32_t i = 0; i < UnitPose::kPoses; ++i) { // the leaders are 10a to 10h, the girls 11a to 11c
        Sequence* const q = sprite::add_sequence(s, kStepsPerPulse, -1);
        s->pictures.get()[i].value = guest::to_guest(q);
        const Name file = i < 10 ? Name("ifup%02d", i) : i < 18 ? Name("ifup10%c", 'a' + i - 10) : i < 21 ? Name("ifup11%c", 'a' + i - 18) : Name("ifup%02d", i - 9);
        sequence::add_file(q, file, 1);
    }
}
void set_pose(UnitPose* s, Thing* t) {
    int32_t i = t->info->picture;
    if (i < 0 || i >= UnitPose::kPoses) return s->stop_animation();
    if (i == int32_t(UnitKind::Leader)) i = 10 + t->leader_place;
    else if (i == int32_t(UnitKind::Chick)) i = 18 + t->unit().weapon; // the girls differ in their quality
    else if (i > int32_t(UnitKind::Chick)) i += 9;
    s->select_sequence(s->pictures.get()[i].get());
    s->start_animation();
}
void on_populate_stat(StatBar* s) {
    XIIISprite* const label = make_sprite(tables::kInfoLabel);
    s->label.value = guest::to_guest(label);
    s->cell()->append(label);
    create_label(label, 32, -2, s->file.get());
    body::attach(s->body.get(), label);
}
void do_select_frame_stat(StatBar* s) {
    if (!s->thing) return;
    constexpr float logic::UnitInfo::*kStats[] = {nullptr, &logic::UnitInfo::consciousness, &logic::UnitInfo::fear, &logic::UnitInfo::anger, &logic::UnitInfo::dope, &logic::UnitInfo::beer,
        &logic::UnitInfo::loyalty, &logic::UnitInfo::stamina};
    const Thing* const t = s->thing.get();
    const auto* const p = static_cast<InfoPanel*>(s->cell());
    show_meter(s, !s->stat ? t->info->health : t->is_unit() ? t->unit().*kStats[s->stat] : 0, p->horizontal, p->horizontal_count);
    if (s->sequence) s->start_animation();
}
void set_stat(StatBar* s, Thing* t) {
    s->thing.value = guest::to_guest(t);
    call(s, XIIISprite::kOnSelectFrame);
}
void create_unit(UnitDetails* p) {
    auto* const pose = make<UnitPose>([](UnitPose* s) { return construct_pose(s); });
    info_parts::put(p, p->pose, pose);
    pose->populate();
    pose->set_location(11, 17);
    add_label(p, p->class_label, 72, 19, nullptr);
    for (const char* const file : {"IFUICLASSSUPPORTER", "IFUICLASSENEMY", "IFUICLASSPOLICE", "IFUICLASSHARDCORE", "IFUICLASSLEADER", "IFUICLASSELEADER", "IFUICLASSSPECIAL"}) add_picture(p->class_label.get(), file);
    add_page(p, p->name, 73, 39, 150, 14, kWhite9);
    add_label(p, p->name_label, 73, 36, nullptr);
    for (const char* const file : {"IFUINAMERAT", "IFUINAMERAVER", "IFUINAMESUPPORTER", "IFUINAMESUIT", "IFUINAMEPOLICE", "IFUINAMERIOTSQUAD", "IFUINAMEBIKER", "IFUINAMESKINHEAD", "IFUINAMEBULCH",
             "IFUINAMELEADER", "IFUINAMECHICK", "IFUINAMEHOOLIGAN"})
        add_picture(p->name_label.get(), file);
    add_label(p, p->weapon_label, 72, 58, "IFUIWEAPONLVL");
    add_label(p, p->weapon_name, 72, 75, nullptr);
    for (int32_t i = 1; i < 4; ++i) add_picture(p->weapon_name.get(), nullptr);
    for (int32_t kind = 1; kind < InfoPanel::kUnits; ++kind) {
        add_picture(p->weapon_name.get(), "IFBIUGRADE000");
        for (int32_t grade = 1; grade < 4; ++grade) add_picture(p->weapon_name.get(), Name("IFBIUGRADE%02d%1d", kind, grade));
    }
    add_label(p, p->attack_label, 73, 95, "IFUIATTACK");
    add_page(p, p->attack, 140, 98, 84, 14, kWhite9);
    add_sprite(p, p->face, 184, 17);
    add_sprite(p, p->weapon, 188, 50);
    constexpr addr kStatFiles[UnitDetails::kStats] = {0x52c058, 0x52c04c, 0x52c040, 0x52c034, 0x52c028, 0x52c01c, 0x52c010, 0x52c004}; // IFUISTAT00 to 07
    for (int32_t i = 0; i < UnitDetails::kStats; ++i) add_stat(p, p->stats[i], i, kStatFiles[i], 232, 22 + i * 11);
    add_picture_at(p, p->dope, 139, 15, "ifddope1a");
    add_page(p, p->doses, 167, 22, 17, 10, kWhite9);
    add_page(p, p->ammo, 191, 78, 24, 15, kWhite9, true);
}
namespace {
int32_t class_of(const Thing* t) {                // picture of its label; 0: keeps the old one
    enum { kNone, kSupporter, kEnemy, kPolice, kHardCore, kLeader, kEnemyLeader, kSpecial };
    const bool own = t->info->owner == player();
    switch (kind_of(t)) {
    case UnitKind::Rat: case UnitKind::Raver: case UnitKind::Biker: case UnitKind::Skin: case UnitKind::Bulch: case UnitKind::Hooligan: return own ? kHardCore : kEnemy;
    case UnitKind::Supporter: return own ? kSupporter : kEnemy;
    case UnitKind::Suit: case UnitKind::Chick: return kSpecial;
    case UnitKind::Police: case UnitKind::RiotSquad: return kPolice;
    case UnitKind::Leader: return own ? kLeader : kEnemyLeader;
    default: return kNone;
    }
}
} // namespace
void refresh_unit(UnitDetails* p) {
    Thing* t = shown_thing(panel());
    if (!t && panels::selected()->first) t = panels::thing_of(panels::selected()->first.get());
    set_pose(p->pose.get(), t);
    p->pose->force_animation();
    for (const auto& s : p->stats) {
        s->force_animation();
        set_stat(s.get(), t);
    }
    p->class_label->force_animation();
    if (const int32_t c = class_of(t)) show_picture(p->class_label.get(), c);
    if (t->is_leader()) {
        p->name->force_animation();
        clear(p->name.get());
        print(p->name.get(), "\"%s\"", thing::name(t));
        p->name_label->prevent_animation();
    } else {
        p->name->prevent_animation();
        show_picture(p->name_label.get(), t->info->picture);
        p->name_label->force_animation();
    }
    if (thing::is_hard_core(t)) force(p->weapon_label.get(), p->weapon_name.get(), p->weapon.get());
    force(p->attack_label.get(), p->attack.get());
    p->face->select_sequence(face_of(panel(), t, false));
    p->face->force_animation();
    if ((kind_of(t) == UnitKind::Leader || kind_of(t) == UnitKind::Hooligan) && grade_of(t) > 0) p->ammo->force_animation();
    if (kind_of(t) == UnitKind::Leader && doses_of_leader(t)) force(p->dope.get(), p->doses.get());
    call(p, InfoPage::kStep);
    refresh(panel());
}
void step_unit(UnitDetails* p) {
    InfoPanel* const own = panel();
    const Thing* const t = shown_thing(own);
    const auto write = [](XIIIPage* page, const char* format, int32_t value) {
        if (page->animating) clear(page);
        print(page, format, value);
    };
    write(p->ammo.get(), "x%d", t->ammo());
    write(p->doses.get(), "%d", doses_of_leader(t));
    const int32_t kind = t->info->picture, grade = grade_of(t);
    if (p->attack->animating) {
        clear(p->attack.get());
        print(p->attack.get(), "%d/%d", percent(logic::weapon_health_damage(kind, grade)), percent(logic::weapon_consciousness_damage(kind, grade)));
    }
    const bool is_known = kind >= 0 && kind < InfoPanel::kUnits && grade >= 0 && grade < InfoPanel::kGrades;
    p->weapon->select_sequence(is_known ? own->weapons.get()[kind * InfoPanel::kGrades + grade].get() : nullptr);
    show_picture(p->weapon_name.get(), weapon_name(own, kind, grade) ? kind * InfoPanel::kGrades + grade : 0);
}

// ---- values of the customer -----------------------------------------------------------------------------------------------------
void create_unit_data(UnitPart* p) {
    InfoPage* const b = base_of(p);
    add_page(b, customer_page(), 218, 14, 102, 12, kOrange9);
    add_label(b, health_label(), 221, 61, "IFUIHEALTH");
    add_label(b, damage_label(), 221, 71, "IFUIDAMAGE");
    add_label(b, armour_label(), 221, 81, "IFUIDEFENSE");
    add_page(b, damage_page(), 280, 72, 40, 10, kWhite7);
    add_page(b, armour_page(), 280, 82, 40, 10, kWhite7);
    auto* const s = make_sprite<HealthBar>(tables::kHealthBar);
    s->thing.value = 0;
    s->shown = 0;
    info_parts::put(b, customer_health(), s);
    s->populate();
    s->set_location(274, 62);
}
void refresh_unit_data(UnitPart* p) {
    Thing* const t = p->thing.get();
    if (!t) return prevent(right_title().get(), health_label().get(), damage_label().get(), armour_label().get(), damage_page().get(), armour_page().get(), customer_health().get());
    InfoPage* const b = base_of(p);
    if (t->is_leader()) {
        show_right_title(b, nullptr);
        print_centered(customer_page().get(), "\"%s\"", thing::name(t));
        customer_page()->force_animation();
    } else {
        show_right_title(b, title_of_kind(t->info->picture));
        customer_page()->prevent_animation();
    }
    force(health_label().get(), damage_label().get(), armour_label().get());
    const int32_t kind = t->info->picture, grade = grade_of(t);
    clear(damage_page().get());
    print(damage_page().get(), "%d/%d", percent(logic::weapon_health_damage(kind, grade)), percent(logic::weapon_consciousness_damage(kind, grade)));
    damage_page()->force_animation();
    clear(armour_page().get());
    print(armour_page().get(), "%d", percent(logic::unit_armour(kind)));
    armour_page()->force_animation();
    set_health(customer_health().get(), t);
    customer_health()->force_animation();
}
void do_select_frame_health(HealthBar* s) {
    if (!s->thing) return;
    const float health = s->thing->info->health;
    if (!(health < s->shown || health > s->shown)) return;
    s->shown = health;
    show_meter(s, health, panel()->horizontal, panel()->horizontal_count);
}
void set_health(HealthBar* s, Thing* t) {
    s->thing.value = guest::to_guest(t);
    call(s, XIIISprite::kOnSelectFrame);
}

// ---- the panel --------------------------------------------------------------------------------------------------------------------
Thing* shown_thing(const InfoPanel* p) { return p->page ? p->page->thing.get() : nullptr; }
InfoPanel* construct(InfoPanel* p, Panel* opens) {
    panels::construct(p, opens);
    p->closed_width = 330;
    p->open_width = 330;
    use_table(p, tables::kInfoPanel);
    p->closed_at = {110, -15};
    p->open_at = {110, -116};
    p->open_height = 116;
    p->closed_height = 15;
    p->chosen.value = 0;
    p->title.value = 0;
    p->unused99 = 0;
    p->horizontal_count = p->vertical_count = 0;
    p->faces.value = p->leader_faces.value = p->girl_faces.value = p->horizontal.value = p->vertical.value = p->weapons.value = 0;
    p->unused111 = 0;
    p->page.value = 0;
    p->has_changed = false;
    return p;
}
namespace {
void set_title_bounds(InfoPanel* p) { call(p->title.get(), XIIICell::kSetBounds, p->left + 10, p->top + 4, p->width - 20, 9); }
void load(InfoPanel::Pictures& all, int32_t i, const char* file) {
    Sequence* const q = make<Sequence>([](Sequence* s) { return sequence::construct(s); });
    all.get()[i].value = guest::to_guest(q);
    call(q, Sequence::kSetFramesPerPulse, kStepsPerPulse);
    call(q, Sequence::kSetRepeats, -1);
    sequence::add_file(q, file, 1);
}
void begin(InfoPanel::Pictures& all, int32_t count) { all.value = allocate(uint32_t(count) * sizeof(addr)); }
void destroy(InfoPanel::Pictures& all, int32_t count) {
    if (!all) return;
    for (int32_t i = 0; i < count; ++i) base::destroy_object(all.get()[i].get());
    guest::free(all.value);
    all.value = 0;
}
template <class T> void begin_part(T& part, addr bases) { part.bases = kProgram.at(bases); }
void clear_part(ScrollPart& p, addr bases) {
    begin_part(p, bases);
    p.place = 0;
    p.thing.value = p.men.value = 0;
}
void clear_part(UnitPart& p, addr bases) {
    begin_part(p, bases);
    p.thing.value = 0;
}
template <class T> T* begin_page(Ptr<T>& place, addr bases, addr table) {
    T* const p = guest::ptr<T>(allocate(sizeof(T)));
    begin_part(*p, bases);
    p->base.table = kProgram.at(table);
    p->base.thing.value = 0;
    if constexpr (requires { p->moved; }) p->moved = 0;
    place.value = guest::to_guest(p);
    return p;
}
template <class T> void add_page_of(Ptr<T>& place, addr bases, addr table) { create(&begin_page(place, bases, table)->base); }
void hide_children(InfoPanel* p) {
    for (XIIINode* n = p->first.get(); n; n = n->next.get()) if (!object_cast<PanelBack>(n)) static_cast<XIIIAnimator*>(n)->prevent_animation();
}
} // namespace
void on_populate(InfoPanel* p) {
    panels::on_populate(p);
    constexpr addr kLeft = 0x52a740, kMiddle = 0x52cb74, kRight = 0x52a738; // IFBL, IFBM, IFBR
    panels::add_back(p, kLeft, 0);
    panels::add_back(p, kMiddle, 55);
    panels::add_back(p, kMiddle, 165);
    panels::add_back(p, kRight, 275);
    begin(p->faces, 2 * InfoPanel::kUnits);
    for (int32_t i = 0; i < InfoPanel::kUnits; ++i) load(p->faces, i, Name("HI%02d", i));
    for (int32_t i = 0; i < InfoPanel::kUnits; ++i) load(p->faces, InfoPanel::kUnits + i, Name("HI%02dS", i));
    begin(p->leader_faces, 2 * InfoPanel::kLeaders);
    for (int32_t i = 0; i < InfoPanel::kLeaders; ++i) load(p->leader_faces, i, Name("leader%d", i));
    for (int32_t i = 0; i < InfoPanel::kLeaders; ++i) load(p->leader_faces, InfoPanel::kLeaders + i, Name("leader%ds", i));
    begin(p->girl_faces, 2 * InfoPanel::kGirls);
    for (int32_t i = 0; i < InfoPanel::kGirls; ++i) load(p->girl_faces, i, Name("hi11%c", 'a' + i));
    for (int32_t i = 0; i < InfoPanel::kGirls; ++i) load(p->girl_faces, InfoPanel::kGirls + i, Name("hi11%cs", 'a' + i));
    begin(p->weapons, InfoPanel::kUnits * InfoPanel::kGrades);
    for (int32_t i = 0; i < InfoPanel::kUnits * InfoPanel::kGrades; ++i) {
        const int32_t kind = i / InfoPanel::kGrades, grade = i % InfoPanel::kGrades;
        load(p->weapons, i, grade ? Name("IFW%02d%d", kind, grade) : Name("Fist"));
    }
    p->horizontal_count = InfoPanel::kMeter;
    begin(p->horizontal, InfoPanel::kMeter);
    for (int32_t i = 0; i < InfoPanel::kMeter; ++i) load(p->horizontal, i, Name("MTRHOR%02d", i));
    p->vertical_count = InfoPanel::kMeter;
    begin(p->vertical, InfoPanel::kMeter);
    for (int32_t i = 0; i < InfoPanel::kMeter; ++i) load(p->vertical, i, Name("MTRVER%02d", i));

    p->filler.value = allocate(sizeof(InfoPage));
    p->filler->table = kProgram.at(tables::kInfoFiller);
    owner().value = guest::to_guest(p);
    create(p->filler.get());
    add_page_of(p->selection, 0x4cda48, tables::kSelectionPage);
    clear_part(*begin_page(p->scroll, 0x4cda30, tables::kScrollPage), 0x4cda30);
    create(&p->scroll->base);
    p->unit.value = allocate(sizeof(UnitDetails));
    p->unit->thing.value = 0;
    p->unit->table = kProgram.at(tables::kUnitDetails);
    create(p->unit.get());
    add_page_of(p->house, 0x4cda08, tables::kHouseDetails);
    add_page_of(p->pub, 0x4cd9f0, tables::kPubDetails);
    add_page_of(p->weapon_shop, 0x4cd9d8, tables::kWeaponShopDetails);
    add_page_of(p->dope_house, 0x4cd9c0, tables::kDopeDetails);
    add_page_of(p->sex_house, 0x4cd9a8, tables::kSexDetails);
    add_page_of(p->vehicle, 0x4cd990, tables::kVehicleDetails);
    add_page_of(p->shack, 0x4cd978, tables::kShackDetails);
    add_page_of(p->house_inside, 0x4cd960, tables::kHouseInside);
    begin_page(p->pub_inside, 0x4cd948, tables::kPubInside)->chosen = -1;
    create(&p->pub_inside->base);
    WeaponInside* const w = begin_page(p->weapon_inside, 0x4cd920, tables::kWeaponInside);
    clear_part(w->scroll, 0x4cd918);
    clear_part(w->unit, 0x4cd910);
    w->shown_grade = -1;
    w->customer.value = w->men.value = 0;
    create(&w->base);
    DopeInside* const d = begin_page(p->dope_inside, 0x4cd8f8, tables::kDopeInside);
    clear_part(d->scroll, 0x4cd8f0);
    clear_part(d->unit, 0x4cd8e8);
    d->customer.value = d->leaders.value = d->chosen.value = 0;
    d->shown_doses = 0;
    create(&d->base);
    SexInside* const s = begin_page(p->sex_inside, 0x4cd8d0, tables::kSexInside);
    clear_part(s->scroll, 0x4cd8c8);
    s->men.value = 0;
    create(&s->base);
    add_page_of(p->hotel_inside, 0x4cd8b0, tables::kHotelInside);
    clear_part(*begin_page(p->unit_data, 0x4cd898, tables::kUnitPage), 0x4cd898);
    create(&p->unit_data->base);

    p->title.value = guest::to_guest(make<XIIICell>([](XIIICell* c) { return construct_cell(kProgram, c); }));
    guest::ptr<XIIIList>(p->list.value)->append(p->title.get());
    set_title_bounds(p);
    p->title->populate();
    call(p->title.get(), XIIINode::kMoveAfter, p);
    hide_children(p);
    p->has_changed = true;
}
void on_free(InfoPanel* p) {
    destroy(p->faces, 2 * InfoPanel::kUnits);
    destroy(p->leader_faces, 2 * InfoPanel::kLeaders);
    destroy(p->girl_faces, 2 * InfoPanel::kGirls);
    destroy(p->weapons, InfoPanel::kUnits * InfoPanel::kGrades);
    destroy(p->horizontal, p->horizontal_count);
    destroy(p->vertical, p->vertical_count);
}
void close(InfoPanel* p) {
    panels::close(p);
    set_title_bounds(p);
}
void open(InfoPanel* p) {
    panels::open(p);
    set_title_bounds(p);
}
void show(InfoPanel* p, Thing* house, bool inside) {
    p->chosen.value = guest::to_guest(house);
    choose_page(p, house, inside);
}
void choose_page(InfoPanel* p, Thing* t, bool inside) {
    const auto choose = [p](InfoPage* page) { p->page.value = guest::to_guest(page); };
    if (!t) {
        const XIIIList* const men = panels::selected();
        if (men->count != 1) return choose(base_of(p->selection.get()));
        choose(p->unit.get());
        p->unit->thing.value = men->first->data;
        return;
    }
    switch (t->building_kind()) {
    case 0: choose(t->is_vehicle() ? base_of(p->vehicle.get()) : p->unit.get()); break;
    case 3: choose(inside ? base_of(p->pub_inside.get()) : base_of(p->pub.get())); break;
    case 4: choose(inside ? base_of(p->dope_inside.get()) : base_of(p->dope_house.get())); break;
    case 5: choose(inside ? base_of(p->weapon_inside.get()) : base_of(p->weapon_shop.get())); break;
    case 6: choose(inside ? base_of(p->sex_inside.get()) : base_of(p->sex_house.get())); break;
    case 7: choose(inside ? base_of(p->hotel_inside.get()) : base_of(p->house.get())); break;
    case 15: choose(inside ? base_of(p->house.get()) : base_of(p->shack.get())); break;
    default: choose(base_of(p->house.get()));
    }
    p->page->thing.value = guest::to_guest(t);
}
void refresh(InfoPanel* p) {
    if (!p->chosen) {                             // the house where all selected men are, if there is one
        Thing* house = nullptr;
        for (const XIIINode* n = panels::selected()->first.get(); n; n = n->next.get()) {
            Thing* const container = panels::thing_of(n)->container.get();
            if (!container || (house && container != house)) {
                house = nullptr;
                break;
            }
            house = container;
        }
        choose_page(p, house, false);
    }
    p->has_changed = true;
}
void do_select_frame(InfoPanel* p) {
    constexpr int32_t kIntact = 0;
    if (base::part_of_class(p->page.get(), HousePart::kType)) {
        Thing* const house = shown_thing(p);
        if (house && house->building_kind() && house->action != kIntact) choose_page(p, house, false); // nothing is sold there any more
    }
    if (p->page) call(p->page.get(), InfoPage::kStep);
    if (!p->has_changed) return;
    hide_children(p);
    if (p->page) call(p->page.get(), InfoPage::kRefresh);
    p->has_changed = false;
}
Sequence* face_of(InfoPanel* p, Thing* t, bool is_selected) {
    if (t->is_leader()) {
        const int32_t i = t->leader_place;
        return i >= 0 && i < InfoPanel::kLeaders ? p->leader_faces.get()[i + is_selected * InfoPanel::kLeaders].get() : nullptr;
    }
    if (kind_of(t) != UnitKind::Chick) return face_of_kind(p, t->info->picture, is_selected);
    const int32_t quality = t->unit().weapon;
    return p->girl_faces.get()[(quality >= 0 && quality < InfoPanel::kGirls ? quality : 0) + is_selected * InfoPanel::kGirls].get();
}
Sequence* face_of_kind(InfoPanel* p, int32_t kind, bool is_selected) {
    return kind >= 0 && kind < InfoPanel::kUnits ? p->faces.get()[kind + is_selected * InfoPanel::kUnits].get() : nullptr;
}
const char* weapon_name(InfoPanel*, int32_t kind, int32_t grade) {
    static constexpr addr kNames[InfoPanel::kUnits][3] = {
        {}, {0x52cc58, 0x52cc4c, 0x52cc3c}, {0x52cc34, 0x52cc2c, 0x52cc1c}, {}, {}, {}, {}, // Rat, Raver
        {0x52cc10, 0x52cc00, 0x52cbf0}, {}, {0x52cbe8, 0x52cbd8, 0x52cbcc},                 // Biker, Bulch
        {0x52cbbc, 0x52cbb0, 0x52cba8}, {}, {0x52cb9c, 0x52cb90, 0x52cb84},                 // Leader, Hooligan
    };
    constexpr addr kFist = 0x52cb7c;
    if (!grade) return program_text(kFist);
    const addr name = kNames[kind][grade - 1];
    return name ? program_text(name) : nullptr;
}
} // namespace hgn::play::info_panel
