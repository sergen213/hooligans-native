#include "opponents/cordon.h"
#include "core/log.h"
#include <cmath>

namespace hgn::opponents {
namespace {
const Sectors* the_sectors() { return sectors_of(master_mind()->map.get()); }
double length_of(int32_t dx, int32_t dy) { return std::sqrt(double(distance_squared(dx, dy))); }
double length_between(const Vertex* a, const Vertex* b) { return length_of(a->x - b->x, a->y - b->y); }
void construct_node(base::Node* n, addr table) {
    base::construct_node(base::kProgram, n);
    n->table = original::at(table);
}
template <class T> void delete_object(Ptr<T>& p) { // without Object::free
    if (p) p->delete_this();
    p = {};
}
template <class T> T* first_in(const base::List* l) { return static_cast<T*>(l->first.get()); }
base::List* create_list() { return base::construct_list(base::kProgram, allocate<base::List>()); }
CordonLine* copy_line(const CordonLine* from) {   // with the links of its list
    auto* const l = allocate<CordonLine>();
    std::memcpy(l, from, sizeof *l);
    l->table = original::at(CordonLine::kTable);
    return l;
}
template <class T, class... A> T* create_line(A... a) {
    T* const l = allocate<T>();
    l->construct(a...);
    return l;
}
} // namespace

void CordonLine::construct(const SectorBorder* b) {
    construct_node(this, kTable);
    const Vertex *const from = the_sectors()->vertex(b->a), *const to = the_sectors()->vertex(b->b);
    x1 = from->x;
    y1 = from->y;
    x2 = to->x;
    y2 = to->y;
}
void CordonLine::construct_between(int32_t from_x, int32_t from_y, int32_t to_x, int32_t to_y) {
    construct_node(this, kTable);
    x1 = from_x;
    y1 = from_y;
    x2 = to_x;
    y2 = to_y;
}
void CordonPathNode::construct(const SectorBorder* b) {
    CordonLine::construct(b);
    table = original::at(kTable);
    left = right = {};
}
void CordonPathNode::construct_from(const Vertex* from, const Vertex* to) {
    construct_between(from->x, from->y, to->x, to->y);
    table = original::at(kTable);
    left = right = {};
}

// ---- the cordon ------------------------------------------------------------------------------------------
void Cordon::construct() {                        // the original leaves `step` and `crossed` as they are
    base::construct_list(base::kProgram, this);
    table = original::at(kTable);
    from = current = to = {};
    length = 0;
    state = State::Ready;
    progress = 0;
}
CordonPlace* Cordon::add_place(KnownUnit* u, float share) {
    auto* const p = allocate<CordonPlace>();
    base::construct_data_node(base::kProgram, p);
    p->table = original::at(CordonPlace::kTable);
    append(p);
    port::virtual_call<void>(p, 8, u);
    p->share = share;
    return p;
}
void Cordon::lead(CordonLine* a, CordonLine* b) {
    set(from, a);
    set(to, b);
    progress = 0;
    if (a && b) {
        const int32_t first = distance_squared(a->x1 - b->x1, a->y1 - b->y1), second = distance_squared(a->x2 - b->x2, a->y2 - b->y2);
        step = !first && !second ? 1.0f : float(1.0 / std::sqrt(double(std::max(first, second))));
        const auto way = [](double one, double other) { return int32_t(one + other); };
        const int32_t straight = way(length_of(a->x1 - b->x1, a->y1 - b->y1), length_of(a->x2 - b->x2, a->y2 - b->y2));
        const int32_t across = way(length_of(a->x1 - b->x2, a->y1 - b->y2), length_of(a->x2 - b->x1, a->y2 - b->y1));
        crossed = straight > across;
    } else step = 0;
    delete_object(current);
}
void Cordon::next_line() {
    constexpr double kStep = 0.1f;
    const auto between = [&](int32_t a, int32_t b) { return int32_t(double(b - a) * progress + a); };
    if (!current) {
        set(current, copy_line(from ? from.get() : to.get()));
        return;
    }
    progress = float(progress + kStep);
    current->delete_this();
    if (progress >= 1 || !from) {
        set(current, copy_line(to.get()));
        return;
    }
    const int32_t x1 = between(from->x1, crossed ? to->x2 : to->x1), y1 = between(from->y1, crossed ? to->y2 : to->y1);
    const int32_t x2 = between(from->x2, crossed ? to->x1 : to->x2), y2 = between(from->y2, crossed ? to->y1 : to->y2);
    auto* const l = allocate<CordonLine>();
    l->construct_between(x1, y1, x2, y2);
    set(current, l);
}
bool Cordon::advance(Bot* bot, Task* task) {
    if (!to) return false;
    next_line();
    const int32_t dx = current->x2 - current->x1, dy = current->y2 - current->y1;
    float number = 0;
    for (auto* p = first_in<CordonPlace>(this); p; p = static_cast<CordonPlace*>(p->next.get())) {
        KnownUnit* const man = p->man();
        p->share = float(number / double(count));
        number += 1;
        const int32_t x = int32_t(double(dx) * p->share + current->x1), y = int32_t(double(dy) * p->share + current->y1);
        KnownUnit* const there = as_unit(master_mind()->thing_on(x, y));
        if (there && there->team() != man->team() && !there->is_gone() && is_out_of_fight(there)) {
            Command* const arrest = CommandOf<construct_arrest>::make(bot, task, there, master_mind()->prison.get());
            task->add(arrest);
            Command* const before = man->command.get();
            arrest->add(man, true);
            if (before && before->task.get() == task && !before->size()) task->remove(before);
        } else {
            Command* const c = CommandOf<construct_cordon>::make(bot, task, x, y);
            task->add(c);
            c->add(man, true);
        }
    }
    return true;
}
double Cordon::readiness() {
    float men = 0;
    int32_t missing = 0;
    CordonPlace* next;
    for (auto* p = first_in<CordonPlace>(this); p; p = next) {
        next = static_cast<CordonPlace*>(p->next.get());
        KnownUnit* const man = p->man();
        if (man->is_gone()) {
            remove(p);                            // the original does not give the place back
            continue;
        }
        if (is_out_of_fight(man)) continue;
        men += 1;
        auto* const c = as_command<PlaceCommand>(man->command.get(), command_type::kCordon);
        if (!c) {
            ++missing;
            continue;
        }
        const MasterMind* const m = master_mind();
        const int32_t place_y = c->y();
        if (!is_free(m->map.get(), c->x(), place_y)) continue;
        if (!m->map->thing(c->x(), place_y)) {
            ++missing;
            continue;
        }
        static constexpr int32_t kAroundX[] = {-1, -1, -1, 0, 1, 1, 1, 0}, kAroundY[] = {-1, 0, 1, 1, 1, 0, -1, -1};
        for (int32_t i = 0; i < 8; ++i) {
            const int32_t y = man->y();
            const KnownUnit* const enemy = m->unit(m->map->thing(man->x() + kAroundX[i], y + kAroundY[i]));
            if (enemy && enemy->team() != man->team() && !is_out_of_fight(enemy)) missing += 2;
        }
    }
    return men > 0 ? 1.0 - missing / double(men) : 1.0;
}
bool Cordon::has_arrived() const { return current && current->x1 == to->x1 && current->x2 == to->x2; } // the original looks at x only
bool Cordon::restart() {
    delete_object(current);
    state = State::Ready;
    return true;
}
void Cordon::take(float offset, float scale, const Cordon* other, float first, float between) {
    for (int32_t i = 0; i < count; ++i) place(i)->share = float(double(scale) * place(i)->share + offset);
    auto share = float(first - double(between) * -0.5);
    for (int32_t i = 0; i < other->count; ++i) {
        const CordonPlace* const p = other->place(i);
        add_place(p->man(), share)->reserved_18 = p->reserved_18;
        share = float(double(share) + between);
    }
}
void Cordon::take_left(const Cordon* other) {
    const double exact = double(other->count) / (count + other->count);
    const auto share = float(exact);
    take(share, float(1.0 - share), other, 0, float(exact / other->count));
}
void Cordon::take_right(const Cordon* other) {
    const auto share = float(double(count) / (count + other->count));
    take(0, share, other, share, float((1.0 - share) / other->count));
}

// ---- advance ---------------------------------------------------------------------------------------------
namespace {
// All people of the task, from one end to the other.
void add_people(Cordon* c, const Task* t) {
    for (int32_t i = 0; i < t->people(); ++i) c->add_place(t->person(i), float(double(i) / t->people()));
}
constexpr double kPatience = 25;                  // the longer it takes, the fewer men must be there
} // namespace
void AdvanceTask::construct() {
    construct_as(kTable);
    path = {};
    position = 0;
    lines = {};
    cordon = {};
    patience = 0;
}
void AdvanceTask::delete_cordon() {
    delete_object(lines);
    delete_object(cordon);
}
void AdvanceTask::on_free() { delete_cordon(); }  // a fault of the original: nothing of what every task has is given back
void AdvanceTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Position", position);
    add_property(names, values, "Path", path.get());
}
int32_t AdvanceTask::set_property(int32_t place, const char* text) {
    if (place != 1 && place != 2) return Own::set_property(this, place, text);
    if (place == 1) position = std::atoi(text);
    else {
        set_numbers(path, text);
        destroy(commands);
    }
    return place - 1;
}
bool AdvanceTask::stop() {
    if (!Own::stop(this)) return false;
    delete_cordon();
    return true;
}
bool AdvanceTask::start() {
    if (!Own::start(this) || !path || path->count <= position) return false;
    set(lines, create_list());
    for (int32_t i = 0; i < path->count; ++i) {
        auto* const l = allocate<CordonPathNode>();
        l->construct(the_sectors()->border((*path)[i]));
        lines->append(l);
    }
    set(cordon, create<Cordon>());
    cordon->lead(nullptr, static_cast<CordonLine*>(lines->at(position)));
    add_people(cordon.get(), this);
    patience = 0;
    return true;
}
bool AdvanceTask::step() {
    const LogOnUnwind failure("advancing the computer player's cordon");
    if (!path || !cordon || path->count <= position) return true; // the original crashes without path or cordon
    Cordon* const formation = cordon.get();
    if (formation->state == Cordon::State::Ready) {
        if (formation->advance(bot.get(), this)) formation->state = Cordon::State::Moving;
        return true;
    }
    if (formation->state != Cordon::State::Moving) return true;
    const double ready = formation->readiness();
    if (!(ready > 0)) return true;
    if (!(ready > kPatience / patience)) {
        ++patience;
        return true;
    }
    patience = 0;
    formation->state = Cordon::State::Ready;
    if (!formation->has_arrived()) return true;
    if (formation->from) ++position;
    if (auto* const next = static_cast<CordonLine*>(formation->to->next.get())) formation->lead(formation->to.get(), next);
    return true;
}

// ---- stand on a border -----------------------------------------------------------------------------------
void CordonBorderTask::construct_for(int32_t b, int32_t s) {
    construct_as(kTable);
    border = b;
    sector = s;
}
void CordonBorderTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Border", border);
    add_property(names, values, "Sector", sector);
}
int32_t CordonBorderTask::set_property(int32_t place, const char* text) {
    if (place != 1 && place != 2) return Own::set_property(this, place, text);
    (place == 1 ? border : sector) = std::atoi(text);
    return place - 1;
}
bool CordonBorderTask::start() {
    if (!Own::start(this)) return false;
    set(cordon, create<Cordon>());
    auto* const l = allocate<CordonPathNode>();
    l->construct(the_sectors()->border(border));
    cordon->lead(nullptr, l);
    add_people(cordon.get(), this);
    return true;
}
bool CordonBorderTask::step() {
    if (!cordon || cordon->state != Cordon::State::Ready) return true; // the original crashes without it
    cordon->advance(bot.get(), this);
    cordon->state = Cordon::State::Moving;
    return true;
}

// ---- rout ------------------------------------------------------------------------------------------------
void RoutTask::construct_for(int32_t b, int32_t s) {
    construct_as(kTable);
    lines = cordons = {};
    line = {};
    border = b;
    sector = s;
    patience = -1;
}
void RoutTask::list_properties(Texts* names, Texts* values) {
    Own::list_properties(this, names, values);
    add_property(names, values, "Sector", sector);
    add_property(names, values, "Border", border);
}
int32_t RoutTask::set_property(int32_t place, const char* text) {
    if (place != 1 && place != 2) return Own::set_property(this, place, text);
    (place == 1 ? sector : border) = std::atoi(text);
    return place - 1;
}
bool RoutTask::stop() {
    if (!Own::stop(this)) return false;
    delete_object(lines);
    delete_object(cordons);
    line = {};
    return true;
}
namespace {
struct Side { SectorBorder* border; int32_t end; }; // the border that goes on from one end of the line, and its other end
// Finds what follows on both sides of the line from vertex a to b. The borders of the line itself are left out.
bool find_sides(Sector* s, int32_t a, int32_t b, const SectorBorder* known, const SectorBorder* known_too, Side& left, Side& right) {
    left.border = right.border = nullptr;
    const int32_t count = s->borders ? s->borders->count : 0;
    for (int32_t i = 0; i < count; ++i) {
        SectorBorder* const n = s->border(i);
        if (n == known || n == known_too) continue;
        const bool closes = (n->a == a && n->b == b) || (n->b == a && n->a == b);
        if (closes) {
            left = {n, b};
            right = {n, a};
            continue;
        }
        if (n->a == a) left = {n, n->b};
        if (n->b == a) left = {n, n->a};
        if (n->a == b) right = {n, n->b};
        if (n->b == b) right = {n, n->a};
    }
    return left.border && right.border;
}
} // namespace
// Cuts the sector into lines, from the border to the other side. Each open border on the way gets a cordon of its own.
bool RoutTask::start() {
    if (!Own::start(this) || sector == -1 || border == 0xff) return false;
    const Sectors* const all = the_sectors();
    Sector* const s = master_mind()->sector(sector)->sector.get();
    set(lines, create_list());
    set(cordons, create_list());
    SectorBorder* const entry = all->border(border);
    lines->append(create_line<CordonPathNode>(static_cast<const SectorBorder*>(entry)));
    Cordon* const main = create<Cordon>();
    cordons->append(main);

    float sides = 0, width;
    int32_t a = entry->a, b = entry->b;
    Side left{entry, 0}, right{entry, 0};
    for (;;) {
        const Vertex* const from = all->vertex(a);
        const double exact = length_between(from, all->vertex(b));
        width = float(exact);
        if (exact > main->length) main->length = width;
        const SectorBorder *const known = left.border, *const known_too = right.border;
        if (!find_sides(s, a, b, known, known_too, left, right)) return false;
        if (left.border == right.border) {
            lines->append(create_line<CordonPathNode>(static_cast<const SectorBorder*>(left.border)));
            break;
        }
        if (left.end == right.end) break;
        const Vertex* const left_end = all->vertex(left.end);
        auto* const l = allocate<CordonPathNode>();
        l->construct_from(left_end, all->vertex(right.end));
        lines->append(l);
        const auto close = [&](SectorBorder* at, Ptr<Cordon> CordonPathNode::* side) {
            if (!at->is_open(SectorBorder::kWalk)) return;
            Cordon* const c = create<Cordon>();
            cordons->append(c);
            const double side_length = length_between(from, left_end); // a fault of the original: on the right as well
            c->length = float(side_length);
            sides = float(sides + side_length);
            c->lead(nullptr, create_line<CordonLine>(static_cast<const SectorBorder*>(at)));
            set(l->before()->*side, c);
        };
        close(left.border, &CordonPathNode::left);
        close(right.border, &CordonPathNode::right);
        a = left.end;
        b = right.end;
    }
    if (lines->count < 2) {
        delete_object(lines);
        delete_object(cordons);
        return false;
    }
    width += width;
    main->length = width;
    set(line, static_cast<CordonPathNode*>(lines->at(lines->count - 1)));
    main->lead(nullptr, line.get());
    share_out_people(double(sides) + width);
    return true;
}
void RoutTask::share_out_people(double length) {
    const int32_t all = people();
    const auto per_cell = float(all / length);
    int32_t used = 0;
    for (auto* c = first_cordon(); c && used < all; c = static_cast<Cordon*>(c->next.get())) {
        const int32_t men = std::min(int32_t(double(c->length) * per_cell) + 1, all - used);
        const double exact = 1.0 / men;
        const auto between = float(exact);
        auto share = float(exact * 0.5);
        for (int32_t i = 0; i < men; ++i) {
            c->add_place(person(used++), share);
            share = float(double(between) + share);
        }
    }
}
bool RoutTask::move_cordons() {
    bool are_there = true;
    float ready = 0;
    for (auto* c = first_cordon(); c; c = static_cast<Cordon*>(c->next.get())) {
        if (c->state == Cordon::State::Ready) {
            if (c->advance(bot.get(), this)) {
                c->state = Cordon::State::Moving;
                patience = 0;
            }
            are_there = false;
        } else if (c->state == Cordon::State::Moving) {
            const double r = c->readiness();
            if (r == 1) {
                c->state = Cordon::State::There;
                continue;
            }
            are_there = false;
            ready = float(ready + r);
            patience = patience < 0 ? 0 : patience + 1;
        }
    }
    return are_there || (patience >= 1 && ready > kPatience / patience);
}
// The first cordon takes in the ones that wait on both sides of its line, and goes on to the next.
void RoutTask::join() {
    Cordon* const main = first_cordon();
    const auto take_in = [&](Cordon* other, void (Cordon::*take)(const Cordon*)) {
        if (!other) return;
        (main->*take)(other);
        cordons->remove(other);
        other->delete_this();
    };
    take_in(line->left.get(), &Cordon::take_left);
    take_in(line->right.get(), &Cordon::take_right);
    set(line, line->before());
    main->lead(main->to.get(), line.get());
    for (auto* c = main; c; c = static_cast<Cordon*>(c->next.get())) c->restart();
}
bool RoutTask::step() {
    if (!cordons) return false;
    if (!move_cordons()) return true;
    if (line && first_cordon()->has_arrived()) join(); // the original crashes when the way is at its end
    for (auto* c = first_cordon(); c; c = static_cast<Cordon*>(c->next.get())) c->state = Cordon::State::Ready;
    return true;
}
} // namespace hgn::opponents
