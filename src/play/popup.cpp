#include "play/popup.h"
#include "play/game.h"
#include "play/panels.h"
#include "play/running.h"
#include "ui/body.h"
#include "ui/fonts.h"

namespace hgn::play {
namespace {
constexpr int32_t kStepsPerPulse = 24;
void add_picture(Sequence* s, addr file, int32_t left, int32_t top) { call(sequence::add_file_at(s, program_text(file), left, top, 1, false)->graphic(), XIIIGraphicNode::kSetDefaultSourceKey); }
Sequence* add_sequence_of(XIIISprite* s, const char* file, int32_t left, int32_t top) {
    Sequence* const q = sprite::add_sequence(s, kStepsPerPulse, -1);
    call(sequence::add_file_at(q, file, left, top, 1, false)->graphic(), XIIIGraphicNode::kSetDefaultSourceKey);
    return q;
}
void set_invisible(XIIISprite* s, bool on) { call(s, XIIISprite::kSetInvisible, on); }
template <class T, size_t N, class F> void each(const Ptr<T> (&all)[N], F f) { for (const auto& p : all) if (p) f(p.get()); }
} // namespace

namespace popup {
namespace {
// Which icon is at which of the eight places around the middle; -1: none.
constexpr int8_t kNo = -1;
using Places = int8_t[PopupMenu::kIcons];
constexpr Places kForUnit = {kNo, kNo, kNo, 4, 5, kNo, kNo, 1, kNo, 1, 3, kNo, 2, kNo, kNo, kNo, kNo, kNo, kNo, kNo, kNo, 0, 6, kNo};
constexpr Places kForSelected = {kNo, kNo, kNo, kNo, kNo, kNo, kNo, kNo, 2, 1, kNo, kNo, kNo, kNo, kNo, kNo, kNo, 5, 4, kNo, kNo, 0, kNo, kNo};
constexpr Places kForBuilding = {kNo, kNo, kNo, 4, 5, 3, 3, kNo, kNo, kNo, kNo, kNo, 1, kNo, kNo, kNo, 2, kNo, kNo, 6, kNo, kNo, 4, kNo};
constexpr Places kForVehicle = {kNo, kNo, kNo, 4, 5, kNo, kNo, 1, kNo, kNo, kNo, kNo, 2, 3, kNo, kNo, kNo, kNo, kNo, 6, 0, kNo, kNo, kNo};
constexpr Places kForObject = {kNo, kNo, kNo, 4, 5, kNo, kNo, 1, kNo, kNo, kNo, kNo, 2, kNo, kNo, 0, kNo, kNo, kNo, kNo, kNo, kNo, kNo, 5};
constexpr Places kForGround = {kNo, kNo, kNo, kNo, kNo, kNo, kNo, kNo, kNo, kNo, kNo, 4, 2, kNo, kNo, kNo, kNo, kNo, kNo, kNo, kNo, kNo, kNo, kNo};
constexpr Point kPlaceOffsets[PopupMenu::kPlaces] = {{0, 0}, {0, -32}, {32, -16}, {32, 16}, {-32, 16}, {-32, -16}, {0, 32}, {0, 0}};
constexpr Point kArrowOffsets[PopupMenu::kArrows] = {{0, -32}, {22, -22}, {32, 0}, {22, 22}, {0, 32}, {-22, 22}, {-32, 0}, {-22, -22}};
const Places& places_for(const Thing* t) {
    if (!t) return kForGround;
    if (t->is_unit()) return t->info->owner == files()->player && t->selection ? kForSelected : kForUnit;
    if (t->is_vehicle()) return kForVehicle;
    return t->building_kind() ? kForBuilding : kForObject;
}
bool can_selected_do(Command command) {
    bool can = false;
    for (const XIIINode* n = panels::selected()->first.get(); n; n = n->next.get()) can |= thing::can_do(panels::thing_of(n), command);
    return can;
}
bool is_in_bounds(const XIIISprite* s, int32_t x, int32_t y) { return x > s->actual_left && x < s->actual_width + s->actual_left && y > s->actual_top && y < s->actual_height + s->actual_top; }
bool is_hit(XIIISprite* s, const Input* i) { return is_shown(s) && is_in_bounds(s, i->x, i->y) && sprite::find_mouse(s, i->x, i->y); }
} // namespace
bool is_shown(const XIIISprite* s) { return !s->prevented && !s->invisible; }
bool takes_button(XIIISprite* s, int32_t x, int32_t y) { return is_shown(s) && is_in_bounds(s, x, y) && !sprite::is_transparent(s, x, y); } // without a trace in the sprite
PopupMenu* construct(PopupMenu* p) {
    sprite::construct(p);
    use_table(p, tables::kPopupMenu);
    p->hidden = true;
    p->opening.value = p->thing.value = 0;
    return p;
}
void on_populate(PopupMenu* p) {
    struct Files { addr usual, lit; };
    constexpr Files kFiles[PopupMenu::kIcons] = {{}, {}, {0x52a4cc, 0x52a444}, {0x52a4c8, 0x52a43c}, {0x52a4c0, 0x52a430}, {0x52a4ec, 0x52a4dc}, {0x52a4ec, 0x52a4dc}, {0x52a4bc, 0x52a428},
        {0x52a4b4, 0x52a41c}, {0x52a4ac, 0x52a410}, {0x52a4a4, 0x52a404}, {0x52a49c, 0x52a3f8}, {0x52a494, 0x52a3ec}, {0x52a48c, 0x52a3e0}, {0x52a4e8, 0x52a4d4}, {0x52a4e8, 0x52a4d4},
        {0x52a484, 0x52a3d4}, {0x52a47c, 0x52a3c8}, {0x52a474, 0x52a3bc}, {0x52a46c, 0x52a3b0}, {0x52a464, 0x52a3a4}, {0x52a460, 0x52a39c}, {0x52a458, 0x52a390}, {0x52a450, 0x52a384}};
    XIIICell* const cell = p->cell();
    for (int32_t i = 0; i < PopupMenu::kIcons; ++i) {
        p->icons[i].value = 0;
        if (!kFiles[i].usual) continue;
        auto* const icon = guest::ptr<PopupIcon>(allocate(sizeof(PopupIcon)));
        if (icon) {
            sprite::construct(icon);
            use_table(icon, tables::kPopupIcon);
            icon->command = i;
            icon->file.value = kProgram.at(kFiles[i].usual);
            icon->lit_file.value = kProgram.at(kFiles[i].lit);
        }
        p->icons[i].value = guest::to_guest(icon);
        panels::append(cell, icon);
    }
    p->hidden = false;
    sequence::add_empty(sprite::add_sequence(p, kStepsPerPulse, -1), cell->width, cell->height, 1);
    call(p, XIIISprite::kSetInput, true);
    for (int32_t i = 0; i < PopupMenu::kArrows; ++i) {
        auto* const arrow = guest::ptr<PushArrow>(allocate(sizeof(PushArrow)));
        if (arrow) {
            sprite::construct(arrow);
            use_table(arrow, tables::kPushArrow);
            arrow->direction = i;
            arrow->lit.value = arrow->usual.value = 0;
        }
        p->arrows[i].value = guest::to_guest(arrow);
        panels::append(cell, arrow);
        arrow->set_location(kArrowOffsets[i].x, kArrowOffsets[i].y);
    }
}
void on_populate_icon(PopupIcon* s) {
    s->usual.value = guest::to_guest(add_sequence_of(s, s->file.get(), -14, -14));
    s->lit.value = guest::to_guest(add_sequence_of(s, s->lit_file.get(), -14, -14));
    set_invisible(s, true);
    call(s, XIIISprite::kSetInput, true);
}
void on_populate_arrow(PushArrow* s) {
    char *const file = guest::ptr<char>(kProgram.at(0x52a51c)), *const lit = guest::ptr<char>(kProgram.at(0x52a52c)); // "ifpusharrow?", in the memory of the program
    file[11] = lit[11] = char(s->direction + '0');
    s->usual.value = guest::to_guest(add_sequence_of(s, file, -14, -14));
    s->lit.value = guest::to_guest(add_sequence_of(s, lit, -14, -14));
    set_invisible(s, true);
    call(s, XIIISprite::kSetInput, true);
}
void open(PopupMenu* p, int32_t x, int32_t y, Thing* t) {
    if (p->opening) return;
    p->thing.value = guest::to_guest(t);
    p->x = x;
    p->y = y;
    const auto prevent = [](XIIISprite* s) { s->prevent_animation(); };
    bool is_useful = false;
    if (!t || !thing::can_be_target(t, kPush)) {
        const Places& places = places_for(t);
        const int32_t usual = t ? int32_t(thing::usual_command(t)) : 0;
        hide(p);
        each(p->arrows, prevent);
        PopupIcon* taken[PopupMenu::kPlaces] = {};
        for (int32_t i = 0; i < PopupMenu::kIcons; ++i) {
            PopupIcon* const icon = p->icons[i].get();
            if (!icon) continue;
            const auto command = Command(int32_t(icon->command));
            const int32_t place = places[command];
            if (place < 0 || (t && !thing::can_be_target(t, command)) || !can_selected_do(command)) {
                icon->prevent_animation();
                continue;
            }
            if (taken[place]) taken[place]->prevent_animation();
            is_useful = true;
            icon->force_animation();
            const Point offset = usual == i ? Point{0, 0} : kPlaceOffsets[place];
            icon->set_location(offset.x + p->left, offset.y + p->top);
            taken[place] = icon;
        }
    } else {
        if (can_selected_do(kPush)) {
            for (int32_t i = 0; i < PopupMenu::kArrows; ++i) {
                PushArrow* const arrow = p->arrows[i].get();
                if (!arrow) continue;
                arrow->force_animation();
                arrow->set_location(kArrowOffsets[i].x + p->left, kArrowOffsets[i].y + p->top);
            }
            each(p->icons, prevent);
        } else {
            each(p->arrows, prevent);
        }
        is_useful = true;
    }
    p->stays_hidden = !is_useful;
    if (!is_useful) return;
    auto* const command = guest::ptr<ShowPopup>(allocate(sizeof(ShowPopup)));
    if (command) {
        construct_command_node(kProgram, command);
        use_table(command, tables::kShowPopup);
        command->menu.value = guest::to_guest(p);
    }
    p->opening.value = guest::to_guest(command);
    constexpr uint32_t kDelay = 3;
    XIIICell* const cell = p->cell();
    cell->commands->add_user(cell->frame_counter + kDelay, command);
    if (opened) opened(p);
}
void show(PopupMenu* p) {
    if (p->stays_hidden) return;
    p->hidden = false;
    const auto show_one = [](XIIISprite* s) { if (!s->prevented) set_invisible(s, false); };
    each(p->icons, show_one);
    each(p->arrows, show_one);
}
void show_later(ShowPopup* c) { show(c->menu.get()); }
void hide(PopupMenu* p) {
    if (p->hidden) {
        p->stays_hidden = true;
        return;
    }
    p->hidden = true;
    const auto hide_one = [](XIIISprite* s) { set_invisible(s, true); };
    each(p->icons, hide_one);
    each(p->arrows, hide_one);
}
void cancel(PopupMenu* p) {
    p->cell()->commands->remove(p->opening.get());
    destroy(p->opening);
    hide(p);
}
bool on_mouse_up(PopupMenu* p, Input* i) {
    if (i->key != 2) return false;                // the right button
    const bool later = i->flags >> 2 & 1, fast = i->flags >> 3 & 1;
    const auto order = [&](int32_t command, int32_t direction) { running::give_order(running::mission(), command, p->thing.get(), p->x, p->y, later, fast, direction); };
    bool done = false;
    for (int32_t c = 0; c < PopupMenu::kIcons && !done; ++c) if (p->icons[c] && is_hit(p->icons[c].get(), i)) {
        order(c, 0);
        done = true;
    }
    for (int32_t a = 0; a < PopupMenu::kArrows; ++a) if (p->arrows[a] && is_hit(p->arrows[a].get(), i)) {
        order(kPush, a);
        done = true;
        break;
    }
    cancel(p);
    return done;
}
} // namespace popup

namespace pointer {
void on_populate(MousePointer* s) {
    struct File { addr name; int32_t left, top; };
    const auto add = [s](std::initializer_list<File> files) {
        Sequence* const q = sprite::add_sequence(s, kStepsPerPulse, -1);
        s->append(q);
        for (const File& f : files) add_picture(q, f.name, f.left, f.top);
        return guest::to_guest(q);
    };
    const addr usual = add({{0x52ce80, 0, 0}});
    for (auto& p : s->pictures) p.value = usual;
    s->pictures[kSelect].value = add({{0x52ce78, 0, 0}, {0x52ce70, 0, -5}, {0x52ce68, -1, -10}, {0x52ce60, -18, -8}, {0x52ce58, -20, 0}, {0x52ce50, -10, 0}, {0x52ce48, 0, 0}});
    s->pictures[kAttack].value = s->pictures[kLoot].value =
        add({{0x52ce40, -11, -5}, {0x52ce38, -16, -8}, {0x52ce30, -20, -9}, {0x52ce28, -21, -10}, {0x52ce20, -22, -10}, {0x52ce18, -21, -10}, {0x52ce10, -18, -8}});
    XIIIFontNode* const font = font::add(the_engine()->fonts.get(), program_text(0x52ce08), 9, 3, 1, -1);
    s->font.value = guest::to_guest(font);
    font::load_plain(font, '$', 0);
    font::load_plain(font, '0', '9');
    panels::create_label(s->cell(), s->text, 17, -11, 128, 9, font);
    body::attach(s->body.get(), s->text.get());
    s->select_sequence(s->pictures[0].get());
    call(s, XIIISprite::kSetInput, true);
}
void select(MousePointer* s, int32_t command) { s->select_sequence(s->pictures[command].get()); }
void show_text(MousePointer* s, const char* text) {
    if (text) {
        call(s->text.get(), XIIIPage::kClearPaper);
        s->text->print(text);
    }
    set_invisible(s->text.get(), !text);
}
void do_select_frame(MousePointer* s) {
    const Point p = cursor_position();
    s->set_location(p.x, p.y);
    if (moved) moved(s);
}
} // namespace pointer

namespace target_mark {
void on_populate(TargetMark* s) {
    Sequence* const q = sprite::add_sequence(s, kStepsPerPulse, 1);
    s->marks.value = guest::to_guest(q);
    for (const addr file : {0x52ce9cu, 0x52ce94u, 0x52ce8cu}) add_picture(q, file, -20, -10);
}
void show(TargetMark* s, int32_t x, int32_t y) {
    const Point p = middle_of_cell(x, y);
    s->set_location(p.x, p.y);
    s->select_sequence(s->marks.get());
    s->start_animation();
}
} // namespace target_mark
} // namespace hgn::play
