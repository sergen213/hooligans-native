#include "play/action_names.h"
#include "platform/pointer.h"
#include "platform/screen.h"
#include "play/panels.h"
#include "play/shade.h"
#include "ui/fonts.h"
#include <algorithm>
#include <cmath>
#include <optional>

namespace hgn::play::action_names {
// ---- words ---------------------------------------------------------------------------------------------------------
const char* word(Command command, Target target) {
    switch (command) {
    case kSelect: return "Select";
    case kGoTo: return "Move";
    case kAttack: return target == Target::Person ? "Attack" : "Thrash";
    case kThrowBrick: return "Throw bricks";
    case kLoot: case kLootInside: return "Loot";  // the same order
    case kShoot: return "Shoot";
    case kChant: return "Chant";
    case kGetDope: return "Give dope";
    case kFlirt: return "Flirt";
    case kBomb: return "Place bomb";
    case kMolotov: return "Throw explosive";
    case kHijack: return "Enter vehicle";         // the order is that of kEnter
    case kPush: case kPushBack: return "Push";
    case kBurgle: return "Break-in";
    case kRave: return "Rave";
    case kGoBerserk: return "Go berserk";     // the manual does not know it
    case kEnter: return target == Target::Vehicle ? "Enter vehicle" : "Enter";
    case kLeave: return "Exit vehicle";
    case kAddToGroup: return "Group";
    case kRunOver: return "Run-over";
    case kThrowTurret: return "Brickturret";
    }
    return "";
}

// ---- places --------------------------------------------------------------------------------------------------------
namespace {
constexpr int32_t kIconSize = 28, kGap = 3;

Box box_of_icon(Point p) { return {p.x - kIconSize / 2, p.y - kIconSize / 2, kIconSize, kIconSize}; }
int32_t right_of(const Box& b) { return b.left + b.width; }
int32_t bottom_of(const Box& b) { return b.top + b.height; }
bool overlap(const Box& a, const Box& b) { return a.left < right_of(b) && b.left < right_of(a) && a.top < bottom_of(b) && b.top < bottom_of(a); }
bool is_inside(const Box& b, const Box& view) { return b.left >= view.left && b.top >= view.top && right_of(b) <= right_of(view) && bottom_of(b) <= bottom_of(view); }
double distance(const Box& a, const Box& b) {
    return std::hypot(std::max({a.left - right_of(b), b.left - right_of(a), 0}), std::max({a.top - bottom_of(b), b.top - bottom_of(a), 0}));
}

bool can_be_pointed_at(Point icon, const Box& view) { // icons are round, and beside the disc the button gives no order
    constexpr int32_t kStrip = 4;                 // at the border the mouse scrolls the map, which closes the menu
    const int32_t x = std::clamp(icon.x, view.left, right_of(view) - 1), y = std::clamp(icon.y, view.top, bottom_of(view) - 1);
    return std::hypot(x - icon.x, y - icon.y) < kIconSize / 2 - 1 - kStrip;
}

struct Places {
    std::vector<Box> icons, taken;                // taken: by the icons and the names that have their place
    Box view{};

    bool is_free(const Box& b) const { return is_inside(b, view) && std::ranges::none_of(taken, [&](const Box& t) { return overlap(b, t); }); }
    // Beside the icons and names that are there, as near as possible to its own icon, and not nearer to another one.
    Box nearest(size_t own, int32_t width, int32_t height) const {
        const Box& icon = icons[own];
        std::vector<int32_t> lefts{icon.left + (icon.width - width) / 2, icon.left, right_of(icon) - width, view.left, right_of(view) - width};
        std::vector<int32_t> tops{icon.top + (icon.height - height) / 2, view.top, bottom_of(view) - height};
        for (const Box& t : taken) {
            lefts.insert(lefts.end(), {right_of(t) + kGap, t.left - kGap - width});
            tops.insert(tops.end(), {bottom_of(t) + kGap, t.top - kGap - height});
        }
        constexpr double kMistakable = 1000;
        Box best{};
        double least = 0;
        for (const int32_t top : tops) for (const int32_t left : lefts) {
            const Box b{left, top, width, height};
            if (!is_free(b)) continue;
            const double own_distance = distance(b, icon);
            const bool is_mistakable = std::ranges::any_of(icons, [&](const Box& i) { return i != icon && distance(b, i) <= own_distance; });
            const double off_middle = std::abs(b.left + b.width / 2 - icon.left - icon.width / 2) + std::abs(b.top + b.height / 2 - icon.top - icon.height / 2);
            const double cost = own_distance + off_middle / 100 + (is_mistakable ? kMistakable : 0);
            if (best.width && cost >= least) continue;
            best = b;
            least = cost;
        }
        return best;
    }
    std::optional<Box> outside_all(Point middle, int32_t width, int32_t height) const { // below, else above
        Box below{middle.x - width / 2, middle.y, width, height}, above = below;
        for (const Box& i : icons) {
            below.top = std::max(below.top, bottom_of(i) + kGap);
            above.top = std::min(above.top, i.top - kGap - height);
        }
        const auto pass = [&](Box& b, int32_t way) { // the name of the lowest or the highest icon
            for (const Box& t : taken) if (overlap(b, t)) b.top = way > 0 ? bottom_of(t) + kGap : t.top - kGap - height;
        };
        for (const auto& [box, way] : {std::pair{&below, 1}, {&above, -1}}) {
            box->left = std::clamp(box->left, view.left, std::max(view.left, right_of(view) - width));
            pass(*box, way);
            if (is_free(*box)) return *box;
        }
        return {};
    }
};
std::optional<Box> usual_place(Point middle, Point icon, int32_t width, int32_t height) {
    const Box i = box_of_icon(icon);
    if (icon.x != middle.x) return Box{icon.x < middle.x ? i.left - kGap - width : right_of(i) + kGap, icon.y - height / 2, width, height};
    if (icon.y != middle.y) return Box{icon.x - width / 2, icon.y < middle.y ? i.top - kGap - height : bottom_of(i) + kGap, width, height};
    return {};
}
} // namespace
std::vector<Box> place_names(Point middle, std::span<const Point> icons, std::span<const Wanted> names, int32_t height, const Box& view) {
    Places places{{}, {}, view};
    for (const Point p : icons) places.icons.push_back(box_of_icon(p));
    places.taken = places.icons;
    std::vector<Box> result(names.size());
    std::vector<size_t> homeless, central;
    const auto take = [&](size_t i, const Box& b) {
        result[i] = b;
        if (b.width) places.taken.push_back(b);
    };
    for (size_t i = 0; i < names.size(); ++i) {
        if (names[i].icon >= 0 && !can_be_pointed_at(icons[size_t(names[i].icon)], view)) continue;
        const auto usual = names[i].icon < 0 ? std::nullopt : usual_place(middle, icons[size_t(names[i].icon)], names[i].width, height);
        if (!usual) central.push_back(i);
        else if (places.is_free(*usual)) take(i, *usual);
        else homeless.push_back(i);
    }
    for (const size_t i : central) {
        const auto place = places.outside_all(middle, names[i].width, height);
        const auto own = std::ranges::min_element(icons, {}, [&](Point p) { return std::hypot(p.x - middle.x, p.y - middle.y); });
        take(i, place ? *place : icons.empty() ? Box{} : places.nearest(size_t(own - icons.begin()), names[i].width, height));
    }
    for (const size_t i : homeless) // after that of the middle, which would else be pushed away from its icon
        take(i, places.nearest(size_t(names[i].icon), names[i].width, height));
    return result;
}

// ---- in a mission --------------------------------------------------------------------------------------------------
namespace {
constexpr int32_t kPadding = 3, kMargin = 2;      // kMargin: to the border of the view, because the window rounds
constexpr uint16_t kDark = 0x0862;                // nearly black. The window shows an enlarged menu without the pixels that did not change
constexpr uint8_t kPale = 100;                    // of 255: how much darker the names are that are not pointed at

struct Name {
    const char* text;
    int32_t command;                              // -1: the arrows
    Box box{};
};
struct Opening {                                  // the menu as it was opened last
    bool is_known = false;
    int32_t number = 0;                           // of the thing, 0: the ground
    addr thing = 0;                               // only compared: it may be gone
    std::vector<Name> names;
    Point middle{};                               // names are placed for this place of the menu and this view
    Box view{};
};
Opening g_opening;

XIIIFontNode* font() { return guest::ptr<XIIIFontNode>(panels::messages()->unused); } // that of the lines in the message window. It has only capital letters
int32_t height_of_letters() { return font()->letters[uint8_t('E')]->height; }
Target kind_of(const Thing* t) {
    return !t ? Target::Ground : t->is_unit() ? Target::Person : t->is_vehicle() ? Target::Vehicle : t->building_kind() ? Target::Building : Target::Object;
}
bool is_target_there() {
    if (!g_opening.thing) return true;
    const Thing* const t = the_mission()->things->find(g_opening.number);
    if (!t || guest::to_guest(t) != g_opening.thing || t->is_out_of_play()) return false;
    return !t->is_vehicle() || t->info->health > 0;
}
void opened(PopupMenu* menu) {
    const Thing* const t = menu->thing.get();
    g_opening = {.is_known = true, .number = t ? int32_t(t->info->number) : 0, .thing = guest::to_guest(t), .names = std::move(g_opening.names)};
    g_opening.names.clear();
    std::vector<Point> places;
    for (const auto& icon : menu->icons) {
        if (!icon || icon->prevented) continue;
        const Point place{icon->left, icon->top};
        // Two icons can share the middle, those for a car that somebody is to enter and somebody to leave. The button gives the order of the first one.
        if (std::ranges::any_of(places, [&](Point p) { return p.x == place.x && p.y == place.y; })) continue;
        places.push_back(place);
        g_opening.names.push_back({word(Command(int32_t(icon->command)), kind_of(t)), icon->command});
    }
    if (std::ranges::any_of(menu->arrows, [](const auto& a) { return a && !a->prevented; })) g_opening.names.push_back({word(kPush, kind_of(t)), -1});
}
const PopupMenu* named_menu() {                   // null: no names now
    const PopupMenu* const menu = popup::menu();
    return g_opening.is_known && menu && !menu->hidden && panels::messages() && font() && is_target_there() ? menu : nullptr;
}
void place(const PopupMenu* menu) {
    const Point middle{menu->left, menu->top};
    Box part = view ? view(middle) : Box{0, 0, ::hgn::platform::screen_width(), ::hgn::platform::screen_height()};
    part = {part.left + kMargin, part.top + kMargin, part.width - 2 * kMargin, part.height - 2 * kMargin};
    if (g_opening.view == part && g_opening.middle.x == middle.x && g_opening.middle.y == middle.y) return;
    g_opening.view = part;
    g_opening.middle = middle;
    std::vector<Point> icons;
    std::vector<Wanted> wanted;
    for (const Name& n : g_opening.names) {
        const int32_t width = font::text_width(font(), n.text, true) - font()->gap + 2 * kPadding;
        if (n.command < 0) for (const auto& a : menu->arrows) if (a) icons.push_back({a->left, a->top});
        wanted.push_back({n.command < 0 ? -1 : int32_t(icons.size()), width});
        if (n.command >= 0) icons.push_back({menu->icons[n.command]->left, menu->icons[n.command]->top});
    }
    const std::vector<Box> boxes = place_names(middle, icons, wanted, height_of_letters() + 2 * kPadding, part);
    for (size_t i = 0; i < boxes.size(); ++i) g_opening.names[i].box = boxes[i];
}
bool is_pointed_at(const PopupMenu* menu, const Name& n) {
    const int32_t x = ::hgn::platform::g_mouse_x, y = ::hgn::platform::g_mouse_y;
    if (n.command >= 0) return popup::takes_button(menu->icons[n.command].get(), x, y);
    return std::ranges::any_of(menu->arrows, [&](const auto& a) { return a && popup::takes_button(a.get(), x, y); });
}
void draw(const Name& n, bool is_bright) {
    ::hgn::platform::Graphic* const screen = ::hgn::platform::get_background();
    const Box& b = n.box;
    for (int32_t y = b.top; y < bottom_of(b); ++y) std::fill_n(screen->row(y) + b.left, b.width, kDark);
    int32_t left = b.left + kPadding;
    for (const char* c = n.text; *c; ++c) {
        const XIIIGraphicNode* const letter = font()->letters[uint8_t(*c)].get();
        if (*c == ' ') left += font()->space_width + font()->gap;
        if (*c == ' ' || !letter || !letter->data) continue;
        const auto* const picture = guest::ptr<const ::hgn::platform::Graphic>(letter->data);
        const auto clear = uint16_t(platform::convert_rgb(&letter->blit.keys.source.first));
        for (int32_t y = 0; y < std::min(picture->height, b.height - kPadding); ++y)
            for (int32_t x = 0; x < std::min(picture->width, right_of(b) - left); ++x)
                if (const uint16_t pixel = picture->row(y)[x]; pixel != clear) screen->row(b.top + kPadding + y)[left + x] = is_bright ? pixel : darkened(pixel, kPale);
        left += letter->width + font()->gap;
    }
}
const XIIISprite* last_shown(const PopupMenu* menu) { // they are drawn in this order
    const XIIISprite* last = nullptr;
    for (const auto& i : menu->icons) if (i && popup::is_shown(i.get())) last = i.get();
    for (const auto& a : menu->arrows) if (a && popup::is_shown(a.get())) last = a.get();
    return last;
}
} // namespace

void install() { popup::opened = &opened; }
void after_sprite(const XIIISprite* s) {          // after the last icon, and before the pointer
    const PopupMenu* const any = popup::menu();
    if (!any || any->hidden || s->list.value != any->list.value || s != last_shown(any)) return;
    const PopupMenu* const menu = named_menu();
    if (!menu) return;
    place(menu);
    for (const Name& n : g_opening.names) if (n.box.width) draw(n, is_pointed_at(menu, n));
}
Box area() {
    const PopupMenu* const menu = named_menu();
    if (!menu) return {};
    place(menu);
    Box all;
    for (const Name& n : g_opening.names) {
        if (!n.box.width) continue;
        if (!all.width) all = n.box;
        const int32_t right = std::max(right_of(all), right_of(n.box)), bottom = std::max(bottom_of(all), bottom_of(n.box));
        all.left = std::min(all.left, n.box.left);
        all.top = std::min(all.top, n.box.top);
        all.width = right - all.left;
        all.height = bottom - all.top;
    }
    return all;
}
void forget() { g_opening.is_known = false; }
} // namespace hgn::play::action_names
