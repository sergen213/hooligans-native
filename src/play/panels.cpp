#include "play/panels.h"
#include "logic/map.h"
#include "logic/orders.h"
#include "play/game.h"
#include "play/running.h"
#include "ui/buttons.h"
#include "ui/edit_box.h"
#include "ui/fonts.h"
#include <cstdio>
#include <cstring>

namespace hgn::play::panels {
namespace {
constexpr int32_t kStepsPerPulse = 24;
constexpr Color kPurple{255, 0, 255};
template <class T, class Construct> T* make(Construct construct) {
    auto* const object = guest::ptr<T>(allocate(sizeof(T)));
    return object ? construct(object) : nullptr;
}
template <class T> T* make_sprite(addr table) {
    return make<T>([table](T* s) {
        sprite::construct(s);
        if (table) use_table(s, table);
        return s;
    });
}
template <class T = XIIIPage> T* make_page() { return make<T>([](T* p) { construct_page(kProgram, p); return p; }); }
void set_key(XIIIGraphicNode* g) { call(g, XIIIGraphicNode::kSetDefaultSourceKey); }
Sequence* add_picture(XIIISprite* s, const char* file) {
    Sequence* const q = sprite::add_sequence(s, kStepsPerPulse, -1);
    set_key(sequence::add_file(q, file, 1)->graphic());
    return q;
}
void clear(XIIIPage* p) { call(p, XIIIPage::kClearPaper); }
template <class... A> void print(XIIIPage* p, const char* format, A... arguments) {
    struct Text { char text[260]; };
    const port::Temporary<Text> text;
    std::snprintf(text->text, sizeof(Text), format, arguments...);
    p->print(text->text);
}
void set_x(XIIIPage* p, int32_t x) { call(p, XIIIPage::kSetX, x); }
void set_y(XIIIPage* p, int32_t y) { call(p, XIIIPage::kSetY, y); }
template <class T> T& menu_member(uint32_t at) { return guest::ref<T>(guest::to_guest(menu()) + at); }
int32_t level_number() { return menu_member<int32_t>(0x10c); }
const char* player_name() { return menu_member<Ptr<const char>>(0x159).get(); }
uint32_t color_of(int32_t player) { return menu_member<uint32_t>(0x16d + uint32_t(player) * 4); }
} // namespace

// ---- what all panels share -----------------------------------------------------------------------------------------
void append(XIIICell* cell, XIIIList* child) {
    cell->append(child);
    child->populate();
}
XIIIPage* create_label(XIIICell* cell, Ptr<XIIIPage>& place, int32_t left, int32_t top, int32_t width, int32_t height, XIIIFontNode* font) {
    XIIIPage* const p = make_page();
    place.value = guest::to_guest(p);
    cell->append(p);
    const port::Temporary<Color> purple;
    *purple = kPurple;
    p->create(left, top, width, height, &*purple, font, true);
    set_key(p->paper.get());
    return p;
}
XIIIFontNode* add_font(const char* name, int32_t height, int32_t space, int32_t gap) { return font::add(engine()->fonts.get(), name, height, space, gap, -1); }
Panel* construct(Panel* p, Panel* opens) {
    construct_cell(kProgram, p);
    use_table(p, tables::kPanel);
    p->is_open = true;
    p->font.value = 0;
    p->opens.value = guest::to_guest(opens);
    p->closes.value = 0;
    if (opens) set_closes(opens, p);
    return p;
}
void set_closes(Panel* p, Panel* other) { p->closes.value = guest::to_guest(other); }
void on_populate(Panel* p) {
    p->is_open ? open(p) : close(p);
    XIIIFontNode* const font = add_font(program_text(0x52cc68), 10, 4, 2);
    p->font.value = guest::to_guest(font);
    font::load_plain(font, '!', 0x60);
}
namespace {
struct Rectangle { int32_t left, top, width, height; };
Rectangle on_screen(PanelBounds at, int32_t width, int32_t height) { // a size below 0 leaves that much free
    const int32_t w = the_engine()->screen_width, h = the_engine()->screen_height;
    if (at.left < 0) at.left += w + 1;
    if (at.top < 0) at.top += h + 1;
    if (width < 0) width += w - at.left + 1;
    if (height < 0) height += h - at.top + 1;
    return {at.left, at.top, width, height};
}
void set_bounds(XIIICell* c, const Rectangle& r) { call(c, XIIICell::kSetBounds, r.left, r.top, r.width, r.height); }
} // namespace
void close(Panel* p) {
    p->is_open = false;
    const Rectangle r = on_screen(p->closed_at, p->closed_width, p->closed_height);
    if (!r.width || !r.height) p->pause_animation();
    else set_bounds(p, r);
    if (p->closes) p->closes->close();
}
void open(Panel* p) {
    p->is_open = true;
    const Rectangle r = on_screen(p->open_at, p->open_width, p->open_height);
    if (!p->animating) p->resume_animation();
    set_bounds(p, r);
    if (p->opens) p->opens->open();
    for (XIIINode* n = p->first.get(); n; n = n->next.get()) {
        auto* const s = static_cast<XIIISprite*>(n);
        s->select_sequence(s->sequence.get());
    }
}
void on_populate_back(PanelBack* s) {
    if (s->file) sequence::add_file(sprite::add_sequence(s, kStepsPerPulse, -1), s->file.get(), 1);
    call(s, XIIISprite::kSetInput, true);
}
bool on_click_back(PanelBack* s, Input* i) {      // not where the picture is black
    const Frame* const f = s->frame.get();
    XIIIGraphicNode* const g = f->graphic();
    if (!g) return true;
    g->create_lock();
    platform::select_pixel_at(g->canvas, i->x - s->actual_left - s->cell()->left, i->y - s->actual_top - s->cell()->top);
    if (platform::get_pixel_color(g->canvas) != platform::get_color(0, 0, 0) && s->panel) s->panel->is_open ? s->panel->close() : s->panel->open();
    g->release_lock();
    return true;
}
bool on_enter_back(PanelBack*, Input*) {
    running::enter_panel(running::mission());
    return false;
}
bool on_leave_back(PanelBack*, Input*) {
    running::leave_panel(running::mission());
    return false;
}
namespace {
void add_back(Panel* p, addr file, int32_t left) {
    auto* const s = make_sprite<PanelBack>(tables::kPanelBack);
    if (s) {
        s->file.value = kProgram.at(file);
        s->panel.value = guest::to_guest(p);
    }
    append(p, s);
    s->set_location(left, 0);
    static_cast<const Sequence*>(static_cast<XIIINode*>(s->first.get()))->first_frame()->graphic()->end_alpha();
}
} // namespace

// ---- mini map --------------------------------------------------------------------------------------------------------
namespace {
XIIIGraphicList* graphics() { return the_mission()->graphics.get(); }
XIIIGraphicNode* create_filled(const MiniMap* m, Color c) {
    const port::Temporary<Color> color;
    *color = c;
    return graphics()->add_filled(m->map_width, m->map_height, &*color, false, 0);
}
template <class Color_> void draw_dots(MiniMap* m, int32_t x, int32_t y, uint32_t direction, const logic::GroundMap* ground, Color_ color) {
    if (!m->lock) m->lock = m->dots->create_lock();
    const auto dot = [m](int32_t cell_x, int32_t cell_y, auto before) {
        const int32_t px = truncate(double(cell_x) * m->scale), py = truncate(double(cell_y) * m->scale);
        if (px < 0 || py < 0 || px >= m->map_width || py >= m->map_height) return false;
        XIIIGraphicNode* const g = m->dots.get();
        platform::select_pixel_at(g->canvas, px, py);
        before();
        platform::set_pixel_color(g->canvas, g->pen_color);
        return true;
    };
    if (ground) {
        m->dots->pen_color = color();
        int32_t dx = 0, dy = 0;
        for (int32_t i = 0; ground->point(int32_t(direction), i, dx, dy); ++i) dot(dx + x, dy + y, [] {});
    } else if (!dot(x, y, [&] { m->dots->pen_color = color(); })) {
        return;
    }
    m->has_changed = true;
}
} // namespace
MiniMap* construct_minimap(MiniMap* m, int32_t width, int32_t height) {
    sprite::construct(m);
    use_table(m, tables::kMiniMap);
    m->map_height = height;
    m->shown.value = m->dots.value = m->map.value = 0;
    m->map_width = width;
    m->columns = m->rows = 0;
    m->lock = 0;
    m->scale = 1;
    m->map.value = guest::to_guest(graphics()->add_empty(width, height));
    m->dots.value = guest::to_guest(create_filled(m, kPurple));
    set_key(m->dots.get());
    m->shown.value = guest::to_guest(create_filled(m, {0, 0, 0}));
    m->shown->copy(m->map.get(), 0, 0);
    m->shown->copy(m->dots.get(), 0, 0);
    return m;
}
void on_populate_minimap(MiniMap* m) {
    Sequence* const q = sprite::add_sequence(m, kStepsPerPulse, -1);
    sequence::add_graphic(q, m->shown.get(), 0, 0, 1);
    m->select_sequence(q);
    call(m, XIIISprite::kSetInput, true);
}
void set_map(MiniMap* m, XIIIGraphicNode* map, int32_t columns, int32_t rows) {
    m->columns = columns;
    m->rows = rows;
    if (m->map) destroy_object(m->map.get());
    m->map.value = guest::to_guest(map);
    if (map) {
        m->map_width = map->width;
        m->map_height = map->height;
    }
    if (m->dots) destroy_object(m->dots.get());
    m->dots.value = guest::to_guest(create_filled(m, kPurple));
    set_key(m->dots.get());
    m->shown.value = guest::to_guest(create_filled(m, {0, 0, 0}));
    m->has_changed = true;
    m->scale = m->rows < m->columns ? float(m->map_width) / float(m->columns) : float(m->map_height) / float(m->rows);
}
void do_select_frame_minimap(MiniMap* m) {
    if (!m->has_changed || m->invisible) return;
    if (m->lock) {
        m->dots->release_lock();
        m->lock = 0;
    }
    if (m->map->data) {
        m->shown->copy(m->map.get(), 0, 0);
    } else {
        const port::Temporary<Color> black;
        *black = {0, 0, 0};
        m->shown->fill_with(&*black);
    }
    m->shown->copy(m->dots.get(), 0, 0);
    m->has_changed = false;
}
void remove_from_minimap(MiniMap* m, int32_t x, int32_t y, uint32_t direction, logic::GroundMap* ground) {
    draw_dots(m, x, y, direction, ground, [m] { return platform::convert_rgb(&m->dots->blit.keys.source.first); });
}
void add_to_minimap(MiniMap* m, int32_t x, int32_t y, uint32_t direction, logic::GroundMap* ground, uint32_t color) {
    if (color) draw_dots(m, x, y, direction, ground, [color] { return color_of(int32_t(color)); });
}
void on_free_minimap(MiniMap* m) { if (m->dots && m->lock) m->dots->release_lock(); }
bool on_click_minimap(MiniMap* m, Input* i) {
    const XIIICell* const c = m->cell();
    const Frame* const f = m->frame.get();
    const int32_t x = truncate(double((i->x - m->left - c->left - f->left) * kCellWidth) / m->scale), y = truncate(double((i->y - m->top - c->top - f->top) * kCellHeight) / m->scale);
    constexpr uint32_t kRight = 2, kFlags = 0x100 | kRight;
    if (i->key & kRight) call<bool>(the_mission(), MissionLevel::kClickGround, x / kCellWidth, y / kCellHeight, kFlags);
    else call(the_mission(), MissionLevel::kLookAt, x, y);
    return true;
}
MiniMapPanel* construct_minimap_panel(MiniMapPanel* p, Panel* opens) {
    construct(p, opens);
    use_table(p, tables::kMiniMapPanel);
    p->closed_width = p->open_width = 110;
    p->closed_at = {0, -15};
    p->open_at = {0, -116};
    p->open_height = 116;
    p->closed_height = 15;
    return p;
}
void on_populate_minimap_panel(MiniMapPanel* p) {
    add_back(p, 0x52a740, 0);
    add_back(p, 0x52a738, 55);
    on_populate(p);
    MiniMap* const m = panels::minimap();
    p->minimap.value = guest::to_guest(m);
    p->append(m);
    constexpr int32_t kSide = 96;
    m->set_location((kSide - m->map_width) / 2 + 7, (kSide - m->map_height) / 2 + 15);
    p->view_frame.value = guest::to_guest(make_sprite<ViewFrame>(tables::kViewFrame));
    append(p, p->view_frame.get());
    XIIIPage* const money = make_page();
    p->money.value = guest::to_guest(money);
    p->append(money);
    const port::Temporary<Color> purple;
    *purple = kPurple;
    money->create(10, 4, 90, 7, &*purple, p->font.get(), true);
    show_money(p, the_mission()->money);
    set_key(money->paper.get());
    for (auto& mark : p->marks) {
        mark.value = guest::to_guest(make_sprite<XIIISprite>(0));
        append(p, mark.get());
        Sequence* const q = sprite::add_sequence(mark.get(), kStepsPerPulse, -1);
        struct Name { char text[16]; };
        const port::Temporary<Name> name;
        for (int32_t i = 0; i < 4; ++i) {
            std::snprintf(name->text, sizeof(Name), "mmtr%d", i);
            set_key(sequence::add_file(q, name->text, 1)->graphic());
        }
        mark->prevent_animation();
    }
}
namespace {
void show_minimap(MiniMapPanel* p, bool on) {     // the messages stand on the panel
    call(p->minimap.get(), XIIISprite::kSetInvisible, !on);
    MessageWindow* const w = messages();
    set_bounds(w, {0, p->top - w->height, w->width, w->height});
}
} // namespace
void open_minimap(MiniMapPanel* p) {
    open(p);
    show_minimap(p, true);
}
void close_minimap(MiniMapPanel* p) {
    close(p);
    show_minimap(p, false);
}
void show_view(MiniMapPanel* p, const View* v) {
    const MiniMap* const m = p->minimap.get();
    const ViewPort* const part = v->port.get();
    const long double scale = m->scale;           // the processor keeps all digits up to the end
    const auto pixels = [scale](int32_t value, float cells) { return truncate(value * scale * cells); };
    constexpr float kAcross = 1.0f / kCellWidth, kDown = 1.0f / kCellHeight;
    const int32_t height = pixels(part->size.y, kDown), width = pixels(part->size.x, kAcross);
    set_view_frame(p->view_frame.get(), m->left - pixels(part->place.x, -kAcross), m->top - pixels(part->place.y, -kDown), width, height);
}
void show_money(MiniMapPanel* p, int32_t money) {
    clear(p->money.get());
    print(p->money.get(), "$%d", money);
}
void show_marks(MiniMapPanel* p, int32_t x1, int32_t y1, int32_t x2, int32_t y2) {
    const auto show = [](XIIISprite* mark, int32_t x, int32_t y) {
        if (x == -1 || y == -1) return;
        mark->set_location(x - 2, y + 4);
        mark->force_animation();
    };
    show(p->marks[0].get(), x1, y1);
    show(p->marks[1].get(), x2, y2);
}
void hide_marks(MiniMapPanel* p) { for (const auto& mark : p->marks) mark->prevent_animation(); }
void on_populate_view_frame(ViewFrame* s) {
    Sequence* const q = sprite::add_sequence(s, kStepsPerPulse, -1);
    const port::Temporary<Color> purple;
    *purple = kPurple;
    XIIIGraphicNode* const g = sequence::add_filled(q, 96, 96, &*purple, 1)->graphic();
    s->graphic.value = guest::to_guest(g);
    set_key(g);
    s->width = s->height = 0;
}
void set_view_frame(ViewFrame* s, int32_t left, int32_t top, int32_t width, int32_t height) {
    if (width != s->width || height != s->height) {
        XIIIGraphicNode* const g = s->graphic.get();
        const port::Temporary<Color> purple;
        *purple = kPurple;
        g->fill_with(&*purple);
        g->create_lock();
        g->pen_color = platform::get_color(255, 255, 255);
        g->draw_frame(width, height);
        g->release_lock();
        s->width = width;
        s->height = height;
    }
    s->set_location(left, top);
}

// ---- own leaders -----------------------------------------------------------------------------------------------------
Shortcut* construct_shortcut(Shortcut* s, Thing* t) {
    sprite::construct(s);
    use_table(s, tables::kShortcut);
    s->thing.value = guest::to_guest(t);
    s->state = Shortcut::kUsual;
    return s;
}
void on_populate_shortcut(Shortcut* s) {
    char *const usual = guest::ptr<char>(kProgram.at(0x52a778)), *const selected = guest::ptr<char>(kProgram.at(0x52a76c)); // "leadsc1", in the memory of the program
    usual[6] = selected[6] = char(s->thing->leader_place + '0');
    s->pictures[Shortcut::kUsual].value = guest::to_guest(add_picture(s, usual));
    s->pictures[Shortcut::kIsSelected].value = guest::to_guest(add_picture(s, selected));
    s->pictures[Shortcut::kDead].value = guest::to_guest(add_picture(s, program_text(0x52a764)));
    s->select_sequence(s->pictures[Shortcut::kUsual].get());
    call(s, XIIISprite::kSetInput, true);
}
bool on_click_shortcut(Shortcut* s, Input* i) {
    if (i->key & 2) {                             // the right button
        mission::look_at_thing(the_mission(), s->thing.get());
        return true;
    }
    if (s->state == Shortcut::kDead) return true;
    constexpr uint32_t kWholeGroup = 0x80, kLeft = 1;
    return call<bool>(the_mission(), MissionLevel::kClickThing, s->thing.get(), (i->flags & 12) << 1 | (i->flags & 32) | kWholeGroup | kLeft);
}
void do_select_frame_shortcut(Shortcut* s) {
    const Thing* const t = s->thing.get();
    s->state = !(t->info->health > 0.0f) ? Shortcut::kDead : t->selection ? Shortcut::kIsSelected : Shortcut::kUsual;
    s->select_sequence(s->pictures[s->state].get());
}
void on_populate_shortcut_end(XIIISprite* s) {
    sequence::add_file(sprite::add_sequence(s, kStepsPerPulse, -1), program_text(0x52a780), 1);
    call(s, XIIISprite::kSetInput, true);
}
bool on_click_shortcut_end(XIIISprite*, Input*) {
    ShortcutPanel* const p = shortcuts();
    p->is_open ? p->close() : p->open();
    return true;
}
void on_populate_shortcuts(ShortcutPanel* p) {
    on_populate(p);
    p->shortcuts.value = guest::to_guest(make<XIIIObjects>([](XIIIObjects* o) { return construct_objects(kProgram, o, true); }));
    p->end.value = guest::to_guest(make_sprite<XIIISprite>(tables::kShortcutEnd));
    append(p, p->end.get());
    p->end->set_location(3, 0);
    p->start.value = guest::to_guest(make_sprite<XIIISprite>(0));
    append(p, p->start.get());
    sequence::add_file(sprite::add_sequence(p->start.get(), kStepsPerPulse, -1), program_text(0x52a7a4), 1);
    p->start->set_location(0, 0);
    for (int32_t i = 0; the_mission()->things && i < the_mission()->things->count; ++i)
        if (Thing* const t = the_mission()->things->find(i); t && t->is_leader() && t->info->owner == files()->player) add_shortcut(p, t);
}
void add_shortcut(ShortcutPanel* p, Thing* t) {
    XIIIObjects* const all = p->shortcuts.get();
    const int32_t place = all->array.count * ShortcutPanel::kWidth + 3;
    Shortcut* const s = make<Shortcut>([t](Shortcut* o) { return construct_shortcut(o, t); });
    append(p, s);
    s->start_animation();
    s->set_location(place, 0);
    p->open_width = p->open_width + ShortcutPanel::kWidth;
    if (all->array.reserve(all->array.count + 1, 4)) all->items()[all->array.count - 1].value = guest::to_guest(s);
    p->end->set_location(place + ShortcutPanel::kWidth, 0);
    if (p->is_open) p->open();
}
void open_shortcuts(ShortcutPanel* p) {
    const int32_t count = p->shortcuts->array.count;
    open(p);
    p->end->set_location(count * ShortcutPanel::kWidth + 3, 0);
}
void close_shortcuts(ShortcutPanel* p) {
    close(p);
    call(p->end.get(), XIIINode::kMoveAfter, p->last.get());
    p->end->set_location(0, 0);
}

// ---- texts of the players and of the mission ------------------------------------------------------------------------------
ChatBox* construct_chat(ChatBox* b) {
    construct_cell(kProgram, b);
    use_table(b, tables::kChatBox);
    b->own_font.value = b->font.value = b->line.value = b->edit.value = b->speech.value = 0;
    b->unused = 0;
    return b;
}
void on_populate_chat(ChatBox* b) {
    b->speech.value = 0;
    b->own_font.value = guest::to_guest(add_font(program_text(0x52a80c), 8, 3, 1));
    font::load_plain(b->own_font.get(), '!', 0x60);
    b->font.value = guest::to_guest(add_font(program_text(0x52a804), 8, 3, 1));
    font::load_plain(b->font.get(), '!', 0x60);
    b->line.value = guest::to_guest(make_page());
    b->append(b->line.get());
    const port::Temporary<Color> grey, white, black;
    *grey = {123, 121, 123};
    b->line->create(0, 87, 129, 1, &*grey, nullptr, true);
    constexpr uint32_t kSetTransparency = 124;    // of the engine; returns what it was
    const auto before = call<uint32_t>(engine(), kSetTransparency, 0);
    ChatEdit* const e = make<ChatEdit>([b](ChatEdit* o) {
        edit_box::construct(o);
        use_table(o, tables::kChatEdit);
        o->box.value = guest::to_guest(b);
        return o;
    });
    b->edit.value = guest::to_guest(e);
    b->append(e);
    *white = {255, 255, 255};
    *black = {0, 0, 0};
    edit_box::set_up(e, 0, 90, 130, 8, 0, &*white, &*black, b->own_font.get(), true);
    call(e, EditBox::kSetSpaces, true);
    call(engine(), kSetTransparency, before);
}
void on_populate_chat_edit(ChatEdit* e) {
    e->cursor_line = e->top + 3;
    call(e, XIIISprite::kSetInput, false);
    call(e, EditBox::kSetMaximumLength, 128);
}
bool on_chat_key(ChatEdit* e, Input* i) {
    constexpr uint32_t kEnter = 13, kEscape = 27;
    if (i->key == kEnter) send_chat(e->box.get(), e->text);
    else if (i->key != kEscape) return e->default_input_result;
    clear(e);
    e->leave(nullptr);
    call(e, XIIISprite::kSetInput, false);
    return true;
}
char insert_in_chat(ChatEdit* e, char c) {
    if (e->ignores_letter) {
        e->ignores_letter = false;
        return 0;
    }
    call(e, EditBox::kSetCursorY, int32_t(e->cursor_line));
    return edit_box::insert(e, c);
}
void send_chat(ChatBox*, const char* text) {
    char* const line = guest::ptr<char>(kProgram.at(0x545690));
    std::snprintf(line, 260, "S %1d [%s] %s", int32_t(game::the()->own_number), player_name(), text);
    auto* const own = guest::ptr<logic::OrderPackage>(allocate(sizeof(logic::OrderPackage)));
    std::memset(static_cast<void*>(own), 0, sizeof *own);
    own->create(logic::OrderKind::Data, line, int32_t(std::strlen(line)) + 1);
    game::give_order(logic::copy_package(own));
    own->clear();
    guest::free(guest::to_guest(own));
}
void begin_chat(ChatBox* b) {
    b->edit->force_animation();
    b->edit->focus();
    call(b->edit.get(), XIIISprite::kSetInput, true);
    b->edit->ignores_letter = true;
}
void add_chat(ChatBox* b, const char* message, bool is_own, bool clears) {
    constexpr int32_t kLines = 3, kRoom = 260, kLineHeight = 8, kWidth = 127;
    char *const text = guest::ptr<char>(kProgram.at(0x545278)), *const lines = guest::ptr<char>(kProgram.at(0x545380)), *const before = guest::ptr<char>(kProgram.at(0x545798));
    std::strcpy(text, message);
    for (int32_t i = 0; i < kLines; ++i) lines[i * kRoom] = 0;
    b->line->force_animation();
    int32_t count = 0, words = 0;                 // complete lines; words in the present one
    char* line = lines;
    char* const end = lines + kLines * kRoom;
    constexpr port::Original<char*(char*, const char*)> next_word{"hooligans", 0x49e250, port::Convention::Cdecl};
    const char* const separators = program_text(0x52a828);
    for (const char* word = next_word(text, separators); word; word = next_word(nullptr, separators), ++words) {
        std::strcpy(before, line);
        std::strcat(line, word);
        std::strcat(line, " ");
        if (font::text_width(b->own_font.get(), line, true) <= kWidth) continue;
        const bool is_long_word = !words;
        words = 0;
        if (!is_long_word) std::strcpy(line, before);
        line += kRoom;
        ++count;
        if (line == end) break;
        if (is_long_word) continue;
        std::strcat(line, word);
        std::strcat(line, " ");
    }
    if (count < kLines) ++count;
    for (XIIINode *n = b->first.get(), *next; n; n = next) {
        next = n->next.get();
        XIIIPage* const p = object_cast<XIIIPage>(n);
        if (!p || object_cast<ChatEdit>(n) || n == b->line.get()) continue;
        p->set_location(p->left, p->top - count * kLineHeight - 3);
        if (p->top < -24 || clears) engine()->retire(n);
    }
    XIIIPage* const p = make_page();
    b->append(p);
    const port::Temporary<Color> purple;
    *purple = kPurple;
    p->create(0, (clears ? 8 : 0) + 85 - count * kLineHeight, 128, count * kLineHeight, &*purple, (is_own ? b->own_font : b->font).get(), true);
    set_key(p->paper.get());
    call(p, XIIIPage::kSetWrap, false);
    for (int32_t i = 0; i < count; ++i) {
        p->print(lines + i * kRoom);
        call(p, XIIIPage::kNewLine);
    }
    p->force_animation();
}
void show_speech_page(ChatBox* b, const char* picture, const char*, const char* voice, uint32_t has_two_places) {
    b->line->prevent_animation();
    b->edit->prevent_animation();
    SpeechPage* const p = make<SpeechPage>([=](SpeechPage* o) {
        construct_page(kProgram, o);
        use_table(o, tables::kSpeechPage);
        o->has_two_places = has_two_places & 255;
        sprite::set_uses_input(o, true);
        return o;
    });
    b->speech.value = guest::to_guest(p);
    b->append(p);
    p->create_from_picture(0, 2, picture, nullptr, true);
    p->force_animation();
    auto* const sound = static_cast<XIIIMediaNode*>(the_mission()->sounds->add_loaded(voice));
    sound->set_volume(-100 - truncate(running::volume(running::mission()) * -100.0));
    if (sound && sound->data) sound->play(nullptr);
}
bool on_click_speech(SpeechPage* p, Input* i) {
    look_at_speech(extension(), p->has_two_places && i->x > p->cell()->left + p->text_width / 2 + p->left);
    return true;
}

// ---- points, time and speeches --------------------------------------------------------------------------------------------
ExtensionPanel* construct_extension(ExtensionPanel* p, Panel* opens, XIIIFontNode* digits) {
    construct(p, opens);
    p->digits.value = guest::to_guest(digits);
    p->closed_width = p->open_width = 330;
    use_table(p, tables::kExtensionPanel);
    p->closed_at = {440, -15};
    p->open_at = {440, -116};
    p->open_height = 116;
    p->closed_height = 15;
    p->timer.value = 0;
    p->steps_left = 0;
    p->chat.value = p->points.value = p->value.value = 0;
    p->was_open = true;
    p->shall_be_open = false;
    return p;
}
void on_populate_extension(ExtensionPanel* p) {
    on_populate(p);
    add_back(p, 0x52a740, 0);
    add_back(p, 0x52b6e0, 55);
    add_back(p, 0x52b6d8, 136);
    ChatBox* const chat = make<ChatBox>([](ChatBox* b) { return construct_chat(b); });
    p->chat.value = guest::to_guest(chat);
    p->list->append(chat);
    set_bounds(chat, {p->left + 7, p->top + 15, 132, 96});
    chat->populate();
    create_label(p, p->points, 140, 16, 50, 18, p->digits.get());
    create_label(p, p->value, 140, 51, 50, 18, p->digits.get());
    Timer* const timer = make<Timer>([](Timer* t) { return construct_timer(t); });
    p->timer.value = guest::to_guest(timer);
    p->append(timer);
    const port::Temporary<Color> purple;
    *purple = kPurple;
    timer->create(140, 90, 50, 18, &*purple, p->digits.get(), true);
    set_key(timer->paper.get());
    p->first = p->next = 0;
    for (int32_t& n : p->queue) n = -1;
}
void open_extension(ExtensionPanel* p) {
    open(p);
    p->chat->force_animation();
    p->was_open = true;
}
void close_extension(ExtensionPanel* p) {
    close(p);
    p->chat->prevent_animation();
    p->was_open = false;
}
void show_message(ExtensionPanel* p, const char* text, int32_t player) {
    p->open();
    add_chat(p->chat.get(), text, player == game::the()->own_number, false);
}
void open_chat(ExtensionPanel* p) { begin_chat(p->chat.get()); }
namespace {
void show_number(XIIIPage* p, int32_t n) {        // with four characters
    clear(p);
    set_x(p, p->x + 2);
    set_y(p, p->y + 4);
    constexpr int32_t kThousand = 1000, kMillion = 1000000;
    if (n < 10 * kThousand) print(p, "%04d", n);
    else if (n < kMillion) print(p, "%03dK", n / kThousand);
    else print(p, "%03dM", n / kMillion);
}
} // namespace
void show_points(ExtensionPanel* p, int32_t points) { show_number(p->points.get(), points); }
void show_value(ExtensionPanel* p, int32_t value) { show_number(p->value.get(), value); }
void set_goals(ExtensionPanel* p, int32_t steps) { set_timer(p->timer.get(), steps); }
void begin_mission(ExtensionPanel* p) { hide_timer(p->timer.get()); }
namespace {
struct Places { int32_t x1, y1, x2, y2; };        // of a speech, on the mini map; -1: none
const Places& places_of(int32_t level, int32_t speech) { return guest::ref<Places>(kProgram.at(0x52a838) + uint32_t(level * 21 + speech) * sizeof(Places)); }
void start_speech(ExtensionPanel* p, int32_t speech) {
    if (!p->is_open) p->opened_itself = true;
    p->open();
    const int32_t level = level_number();
    const Places& places = places_of(level, speech);
    char* const file = guest::ptr<char>(kProgram.at(0x5458a8));
    std::snprintf(file, 32, "trlvl%d-%d", level + 1, speech);
    // Missions share some speeches.
    constexpr int8_t kShared[] = {-1, -1, 12, 1, 7, 16, 9, 10, 8, 6, 5};
    if (level >= 2 && level <= 10 && speech == kShared[level]) std::strcpy(file, "trlvl2-12");
    if (level == 4 && speech == 12) std::strcpy(file, "trlvl4-15");
    if (level == 6 && speech == 15) std::strcpy(file, "trlvl3-14");
    show_speech_page(p->chat.get(), file, program_text(0x5451a8), file, places.x2 != -1);
    constexpr int32_t kSteps = 120;
    p->steps_left = kSteps;
    p->speech = speech;
    show_marks(minimap_panel(), places.x1, places.y1, places.x2, places.y2);
    p->queue[p->first] = -1;
    p->first = p->first + 1;
    if (p->first >= ExtensionPanel::kQueue) p->first = 0;
}
} // namespace
void step(ExtensionPanel* p) {
    if (p->timer) step_timer(p->timer.get());
    if (!game::the()->alone) return;
    if (p->steps_left) {
        --p->steps_left;
    } else {
        hide_marks(minimap_panel());
        if (const int32_t speech = p->queue[p->first]; speech >= 0) return start_speech(p, speech);
        p->opened_itself = false;
        --p->steps_left;
        p->shall_be_open ? p->open() : p->close();
    }
    if (p->steps_left >= -1) return;
    p->steps_left = -1;
    p->shall_be_open = p->was_open;
}
void show_speech(ExtensionPanel* p, int32_t number) {
    if (guest::ref<addr>(guest::to_guest(tutorial()) + 0xbc)) return; // the lesson still speaks
    p->queue[p->next] = number;
    p->next = p->next + 1;
    if (p->next >= ExtensionPanel::kQueue) p->next = 0;
    if (p->steps_left < 0) p->steps_left = 0;
}
void look_at_speech(ExtensionPanel* p, int32_t place) {
    if (p->speech == -1) return;
    const Places& all = places_of(level_number(), p->speech);
    const Point at = place ? Point{all.x2, all.y2} : Point{all.x1, all.y1};
    if (at.x == -1 || at.y == -1) return;
    const double scale = panels::minimap()->scale;
    const int32_t y = truncate(at.y * kCellHeight / scale), x = truncate(at.x * kCellWidth / scale);
    call(the_mission(), MissionLevel::kLookAt, x, y);
}
Timer* construct_timer(Timer* t) {
    construct_page(kProgram, t);
    use_table(t, tables::kTimer);
    t->cover.value = 0;
    return t;
}
void on_populate_timer(Timer* t) {
    call(t->sequence.get(), Sequence::kSetFramesPerPulse, kStepsPerPulse);
    XIIIPage* const cover = make_page();
    t->cover.value = guest::to_guest(cover);
    t->list->append(cover);
    cover->create_from_picture(t->left + 1, t->top + 1, program_text(0x52b748), nullptr, true);
}
namespace {
constexpr int32_t kStepsPerSecond = 12;
void show_time(Timer* t) {
    clear(t);
    set_y(t, 2);
    print(t, "%02d:%02d", t->seconds / 60, t->seconds % 60);
}
} // namespace
void set_timer(Timer* t, int32_t steps) {
    constexpr int32_t kMost = 71280;              // 99 minutes
    if (steps > kMost) steps = 0;
    t->cover->prevent_animation();
    t->steps = steps;
    t->seconds = steps / kStepsPerSecond;
    show_time(t);
}
void hide_timer(Timer* t) { t->cover->force_animation(); }
void step_timer(Timer* t) {
    --t->steps;
    const int32_t seconds = t->steps / kStepsPerSecond;
    if (seconds == t->seconds) return;
    t->seconds = seconds;
    if (seconds > 0) {
        t->cover->prevent_animation();
        show_time(t);
        t->shows_zero = false;
        return;
    }
    t->cover->force_animation();                  // and blinks behind the cover
    if (t->shows_zero) return clear(t);
    set_y(t, 2);
    t->print(program_text(0x52b75c));
    t->shows_zero = true;
}

// ---- windows ---------------------------------------------------------------------------------------------------------------
void do_select_frame_messages(MessageWindow* w) { // a message whose animation is over leaves; the later ones move up
    for (XIIINode *n = w->first.get(), *next; n; n = next) {
        next = n->next.get();
        auto* const p = static_cast<XIIIPage*>(n);
        if (!p->frame) remove_message(w, p);
    }
}
void remove_message(MessageWindow* w, XIIIPage* p) {
    const int32_t height = p->text_height;
    for (XIIINode* n = p->next.get(); n; n = n->next.get()) {
        auto* const s = static_cast<XIIISprite*>(n);
        s->set_location(s->left, s->top - height);
    }
    set_bounds(w, {w->left, w->top + height, w->width, w->height - height});
    destroy_object(p);
}
WaitWindow* construct_wait_window(WaitWindow* w) {
    construct_cell(kProgram, w);
    use_table(w, tables::kWaitWindow);
    w->is_paused = w->asks = w->is_waiting = false;
    return w;
}
void on_populate_wait_window(WaitWindow* w) {
    const int32_t width = engine()->screen_width, height = engine()->screen_height;
    set_bounds(w, {0, 0, width, height});
    XIIIPage* const back = make<XIIIPage>([](XIIIPage* p) {
        construct_page(kProgram, p);
        use_table(p, tables::kWaitBackground);
        sprite::set_uses_input(p, true);
        return p;
    });
    w->background.value = guest::to_guest(back);
    w->append(back);
    const port::Temporary<Color> purple;
    *purple = kPurple;
    back->create(0, 0, width, height, &*purple, nullptr, true);
    XIIIGraphicNode* const g = back->paper.get();
    set_key(g);
    if (g->create_lock()) {                       // every second pixel is black
        g->pen_color = 0;
        for (int32_t y = 0; y < height; ++y)
            for (int32_t x = y % 2; x < width; x += 2) {
                platform::select_pixel_at(g->canvas, x, y);
                platform::set_pixel_color(g->canvas, g->pen_color);
            }
        g->release_lock();
    }
    back->prevent_animation();
    call(back, XIIISprite::kSetInput, false);
    const int32_t left = width / 2 - 150, top = height / 2 - 20;
    const auto add_picture_page = [&](Ptr<XIIIPage>& place, addr file) {
        XIIIPage* const p = make_page();
        place.value = guest::to_guest(p);
        w->append(p);
        p->create_from_picture(left, top, program_text(file), nullptr, true);
        p->prevent_animation();
    };
    add_picture_page(w->waiting, 0x52b834);
    add_picture_page(w->paused, 0x52b828);
    add_picture_page(w->question, 0x52b81c);
    const auto add_button = [&](Ptr<XIIIButton>& place, addr table, int32_t x, addr file) {
        XIIIButton* const b = make<XIIIButton>([table](XIIIButton* o) {
            button::construct(o);
            use_table(o, table);
            return o;
        });
        place.value = guest::to_guest(b);
        w->append(b);
        button::set_up(b, left + x, top + 25, false, program_text(file), nullptr, nullptr, nullptr, nullptr, nullptr);
        b->prevent_animation();
    };
    add_button(w->yes, tables::kYesButton, 24, 0x52b814);
    add_button(w->no, tables::kNoButton, 213, 0x52b808);
}
namespace {
void show_window(WaitWindow* w, bool on) {
    for (XIIIAnimator* const a : {static_cast<XIIIAnimator*>(w), static_cast<XIIIAnimator*>(w->background.get())}) on ? a->force_animation() : a->prevent_animation();
    call(w->background.get(), XIIISprite::kSetInput, on);
}
void hide_question(WaitWindow* w) {
    w->question->prevent_animation();
    w->yes->prevent_animation();
    w->no->prevent_animation();
    w->yes->disable();
    w->no->disable();
}
} // namespace
void begin_waiting(WaitWindow* w) {
    if (!w->asks && !w->is_waiting) {
        show_window(w, true);
        w->waiting->force_animation();
    }
    w->is_waiting = true;
}
void end_waiting(WaitWindow* w) {
    if (!w->asks && w->is_waiting) {
        show_window(w, false);
        w->waiting->prevent_animation();
    }
    w->is_waiting = false;
}
void pause(WaitWindow* w) {
    if (!w->asks) {
        show_window(w, true);
        w->paused->force_animation();
    }
    w->is_paused = true;
}
void resume(WaitWindow* w) {
    if (!w->asks) {
        show_window(w, false);
        w->paused->prevent_animation();
    }
    w->is_paused = false;
}
void ask(WaitWindow* w) {
    show_window(w, true);
    w->paused->prevent_animation();
    w->question->force_animation();
    w->yes->force_animation();
    w->no->force_animation();
    w->yes->enable();
    w->no->enable();
    w->asks = true;
}
void do_not_leave(WaitWindow* w) {
    hide_question(w);
    if (w->is_paused) w->paused->force_animation();
    if (w->is_waiting) w->waiting->force_animation();
    if (!w->is_paused && !w->is_waiting) show_window(w, false);
    w->asks = false;
}
void leave(WaitWindow* w) {
    show_window(w, false);
    w->waiting->prevent_animation();
    w->paused->prevent_animation();
    hide_question(w);
    w->asks = w->is_paused = w->is_waiting = false;
    port::Original<void(XIIILevel*, bool)>{"hooligans", 0x42c270, kThis}(menu(), true); // leave_match
}
bool on_wait_window_key(XIIIPage*, Input* i) {
    WaitWindow* const w = wait_window();
    constexpr uint32_t kEscape = 27;
    if (!w->asks && !w->is_paused && !w->is_waiting) return false;
    if (i->key == 'P') return false;
    if (!w->asks) {
        if (i->key == kEscape) ask(w);
    } else if (i->key == 'O') {
        leave(w);
    } else if (i->key == kEscape || i->key == 'C') {
        do_not_leave(w);
    }
    return true;
}
void on_yes(XIIIButton*) { leave(wait_window()); }
void on_no(XIIIButton*) { do_not_leave(wait_window()); }

// ---- the counters of the teams ------------------------------------------------------------------------------------------------
namespace {
const char* name_of(int32_t place) { return port::Original<const char*(XIIILevel*, int32_t)>{"hooligans", 0x42a940, kThis}(menu(), game::number_of_place(game::the(), place)); } // null: nobody
int32_t* best_values() { return guest::ptr<int32_t>(kProgram.at(0x5459d0)); }
} // namespace
TeamCounters* construct_counters(TeamCounters* t, XIIICell* cell) {
    t->cell.value = guest::to_guest(cell);
    return t;
}
void create_counters(TeamCounters* t) {
    t->is_shown = false;
    t->small.value = guest::to_guest(add_font(program_text(0x52b864), 9, 3, 1));
    font::load_plain(t->small.get(), '!', 0x5f);
    t->large.value = guest::to_guest(add_font(program_text(0x52b858), 9, 3, 1));
    font::load_plain(t->large.get(), '!', 0x5f);
    struct Name { char text[32]; };
    const port::Temporary<Name> name;
    for (int32_t i = 0; i < TeamCounters::kTeams; ++i) {
        const int32_t top = i * 29;
        XIIIPage* const p = make_page();
        t->pages[i].value = guest::to_guest(p);
        t->cell->append(p);
        const port::Temporary<Color> purple;
        *purple = kPurple;
        p->create(15, top + 42, 150, 20, &*purple, (i ? t->small : t->large).get(), true);
        p->paper->set_alpha_factor(200);
        p->prevent_animation();
        XIIISprite* const badge = make_sprite<XIIISprite>(0);
        t->badges[i].value = guest::to_guest(badge);
        append(t->cell.get(), badge);
        badge->set_location(2, top + 37);
        std::snprintf(name->text, sizeof(Name), "mps%d0000", i + 1);
        Sequence* const q = sprite::add_sequence(badge, kStepsPerPulse, -1);
        Frame* const first = sequence::add_file(q, name->text, 1);
        set_key(first->graphic());
        if (!i) {                                 // the cup of the best turns twice, then it rests
            constexpr int32_t kTurn = 12;
            call(first, Frame::kSetDuration, 24);
            for (int32_t k = 0; k < 2 * kTurn; ++k) {
                std::snprintf(name->text, sizeof(Name), "mps100%02d", k % kTurn);
                set_key(sequence::add_file(q, name->text, 1)->graphic());
            }
        }
        badge->prevent_animation();
    }
    t->teams = 0;
    for (int32_t i = 0; i < TeamCounters::kTeams; ++i) if (const char* const n = name_of(i); n && *n) t->teams = t->teams + 1;
    if (!t->teams) t->teams = 1;
    if (game::the()->alone && level_number() == 9) t->teams = 2;
}
void show_counters(TeamCounters* t) {
    if (t->is_shown) return;
    t->is_shown = true;
    for (int32_t i = 0; i < TeamCounters::kTeams; ++i) {
        for (XIIIAnimator* const a : {static_cast<XIIIAnimator*>(t->badges[i].get()), static_cast<XIIIAnimator*>(t->pages[i].get())}) i < t->teams ? a->force_animation() : a->prevent_animation();
        t->shown[i] = -1;
    }
}
void refresh_counters(TeamCounters* t) {
    constexpr port::Original<int32_t(int32_t, int32_t)> player_value{"hooligans", 0x433df2, port::Convention::Cdecl};
    constexpr int32_t kCounter = 13;
    int32_t* const values = best_values();
    bool is_equal = true;
    for (int32_t i = 0; i < t->teams; ++i) values[i] = player_value(game::number_of_place(game::the(), i), kCounter);
    for (int32_t i = 0; i < t->teams; ++i) if (values[i] != t->shown[i]) {
        is_equal = false;
        t->shown[i] = values[i];
    }
    if (is_equal) return;
    for (int32_t rank = 0; rank < t->teams; ++rank) {
        int32_t team = -1, most = -1;
        for (int32_t i = 0; i < t->teams; ++i) if (values[i] > most) most = values[team = i];
        XIIIPage* const p = t->pages[rank].get();
        clear(p);
        p->paper->create_lock();
        const int32_t number = game::number_of_place(game::the(), team);
        if (p->paper->pen_color != color_of(number)) {
            p->paper->pen_color = color_of(number);
            p->paper->flood(1, 1, 0);
            set_x(p, 16);
            set_y(p, rank != 0);
        }
        p->paper->release_lock();
        if (!game::the()->alone) {
            const char* const name = name_of(team);
            p->print(name ? name : player_name());
        } else if (const int32_t level = level_number(); level == 9) {
            if (number == 1) p->print(player_name());
            if (number == 2) p->print(program_text(0x52b880));
        } else if (!rank && (level == 3 || level == 5)) {
            p->print(program_text(level == 3 ? 0x52b870 : 0x52b878));
        }
        call(p, XIIIPage::kNewLine);
        set_x(p, 16);
        print(p, "%d", values[team]);
        values[team] = -1;
    }
}
} // namespace hgn::play::panels
