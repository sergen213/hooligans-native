// The picture and the keys of the debug mode: the game tree of the opponents on the screen.
#include "base/engine.h"
#include "opponents/debug_picture.h"
#include "opponents/master_mind.h"
#include <cmath>
#include <cstdio>

namespace hgn::opponents {
namespace {
using base::platform::Color;
namespace platform = base::platform;
using Line = std::array<char, 256>;
constexpr int32_t kLineHeight = 12;
constexpr Color kWhite{0xff, 0xff, 0xff};
Color& color_of_player(int32_t i) { return guest::ref<Color>(original::at(original::kPlayerColors) + uint32_t(i) * uint32_t(sizeof(Color))); }
void write(XIIIGraphicNode* picture, int32_t x, int32_t y, const port::Temporary<Line>& text, const Color& color) {
    const port::Temporary<Color> c;
    *c = color;
    draw_text(picture, x, y, text->data(), &*c);
}
void describe(const Crew* c, const port::Temporary<Line>& text) {
    if (c) c->describe(text->data());
    else std::strcpy(text->data(), "Stuck");
}
// "[player] (moves that can follow) ply <what the crew does> own and best score"
void describe(const Situation* s, char* text) {
    const port::Temporary<Line> move;
    describe(s->moved.get(), move);
    const int32_t p = s->player();
    const float score = s->scores ? s->scores.get()[p] : kNever;
    std::snprintf(text, sizeof(Line) - 16, "[%d] (%i) %i <%s> %1.3f %1.3f", p, s->count, s->ply, move->data(), double(score), double(s->best_scores.get()[p]));
}
bool has_room(const XIIIGraphicNode* picture, int32_t x, int32_t y, int32_t radius) {
    const auto is_in = [&](int32_t px, int32_t py) { return px >= 0 && px < picture->width && py >= 0 && py < picture->height; };
    return is_in(x, y) && is_in(x - radius, y - radius) && is_in(x + radius, y + radius);
}
} // namespace

void set_player_colors() {
    static constexpr Color kColors[] = {{0xa0, 0xa0, 0xa0}, {0x50, 0x50, 0xff}, {0xff, 0x50, 0x50}, {0xf0, 0x50, 0xff}, {0x50, 0xff, 0x50}, {0xff, 0xff, 0x50}, {0xff, 0xff, 0x50}, {0xff, 0x50, 0xff}};
    for (int32_t i = 0; i < int32_t(std::size(kColors)); ++i) color_of_player(i) = kColors[i];
}
void draw_text(XIIIGraphicNode* picture, int32_t x, int32_t y, const char* text, const Color* color) {
    const base::XIIIEngine* const engine = base::the_engine();
    auto* const font = engine->font.get();
    const int32_t height = *guest::ptr<int32_t>(guest::to_guest(font) + original::kFontHeight);
    XIIIGraphicNode* const line = engine->level->graphics->borrow(original::call<int32_t(void*, const char*, bool)>(original::kTextWidth, font, text, true), height);
    port::virtual_call<void>(line, XIIIGraphicNode::kSetDefaultSourceKey);
    original::call<void(void*, const char*, XIIIGraphicNode*, int32_t, int32_t, bool, int32_t)>(original::kPrintText, font, text, line, 0, 0, true, -1);
    const port::Temporary<Color> black;
    line->replace_paper(0, 0, line->width, line->height, &*black, color, &line->fill_color);
    picture->copy(line, x, y);
    line->give_back();
}

// A circle around the middle of the way with a hand that shows where the crew goes, or a frame where it stays; and its path.
void Crew::draw(XIIIGraphicNode* picture, int32_t left, int32_t top, float scale) const {
    const MasterMind* const m = master_mind();
    const auto scaled = [&](int32_t v) { return int32_t(double(v) * scale); };
    const int32_t radius = int32_t(exact_strength() * scale) + 1;
    picture->create_lock();
    picture->pen_color = platform::convert_rgb(&color_of_player(team));
    const KnownSector* const from = sector == int16_t(kNoSector) ? nullptr : m->sector(sector);
    const KnownSector* const to = m->sector(destination);
    if (from && destination == sector) {
        const int32_t x = scaled(from->x - left), y = scaled(from->y - top);
        if (has_room(picture, x, y, radius)) {
            platform::select_pixel_at(picture->canvas, x - radius, y - radius);
            picture->draw_frame(radius * 2, radius * 2);
        }
    } else if (from && to) {                      // the original crashes without a destination
        const float angle = float(std::atan2(double(to->y - from->y), double(to->x - from->x)));
        const int32_t x = scaled((from->x + to->x) / 2 - left), y = scaled((from->y + to->y) / 2 - top);
        if (has_room(picture, x, y, radius)) {
            platform::select_pixel_at(picture->canvas, x, y);
            picture->draw_ellipse(radius, radius);
            platform::select_pixel_at(picture->canvas, x, y);
            platform::next_line(picture->canvas, int32_t(std::cos(double(angle)) * radius), int32_t(std::sin(double(angle)) * radius), picture->pen_color);
        }
    }
    if (path) {                                   // a fault of the original: nothing cuts the path off at the edges of the picture
        picture->pen_color = platform::get_color(0x40, 0xf0, 0xf0);
        platform::select_pixel_at(picture->canvas, scaled((from ? from->x : 0) - left), scaled((from ? from->y : 0) - top));
        for (int32_t i = 0; i < path->size(); ++i) {
            const KnownSector* const s = (*path)[i];
            if (!s) continue;
            const int32_t x = scaled(s->x - left) + id * 2, y = scaled(s->y - top); // so that equal ways do not hide each other
            const int32_t now_y = platform::get_pixel_y(picture->canvas), now_x = platform::get_pixel_x(picture->canvas);
            platform::next_line(picture->canvas, x - now_x, y - now_y, picture->pen_color);
        }
    }
    picture->release_lock();
}

// The original also makes a text for each sector, with trouble and strength, and never writes it.
void Situation::draw(XIIIGraphicNode* picture, int32_t left, int32_t top, float scale) {
    enum Detail : int32_t { kNothing, kBestLine, kMoves };
    constexpr int32_t kMargin = 20;
    const port::Temporary<Line> text;
    int32_t x = 0;
    for (int32_t i = 0; i < opponents::kPlayers; ++i) if (flags >> (31 - i) & 1) {
        std::sprintf(text->data(), "%d ", i);
        write(picture, x, 0, text, color_of_player(i));
        x += 10;
    }
    if (scores) {                                 // a fault of the original: numbers 1 to 4, and the last one is behind the end
        const float* const s = scores.get();
        std::sprintf(text->data(), "%1.3f %1.3f %1.3f %1.3f", double(s[1]), double(s[2]), double(s[3]), double(s[4]));
        write(picture, 0, 30, text, {0xff, 0xff, 0xa0});
    }
    std::sprintf(text->data(), "Key %x Ply %d Time %d Player %d Duration %d", uint32_t(key), ply, ply / opponents::kPlayers, player(), time);
    write(picture, 0, 42, text, {0xa0, 0xff, 0xff});
    std::strcpy(text->data(), "Crews");
    write(picture, 0, 54, text, kWhite);
    int32_t y = 64;
    if (crews) for (int32_t i = 0; i < crews->size(); ++i, y += kLineHeight) {
        const Crew* const c = (*crews)[i];
        c->describe(text->data());
        c->draw(picture, left, top, scale);
        write(picture, 10, y, text, color_of_player(c->team));
    }
    int32_t& detail = variable<int32_t>(original::kShownDetail);
    if (detail == kBestLine) {
        y = picture->height - kMargin;
        for (const Situation* s = best.get(); s; s = s->best.get(), y -= kLineHeight) {
            describe(s, text->data());
            write(picture, 10, y, text, kWhite);
        }
    } else if (detail == kMoves) {
        y = picture->height - count * kLineHeight - kMargin;
        for (int32_t i = 0; i < count; ++i, y += kLineHeight) {
            const int32_t length = std::sprintf(text->data(), "%d: ", i);
            describe(static_cast<const Situation*>(at(i)), text->data() + length);
            write(picture, 10, y, text, {0xe0, 0xe0, 0xe0});
        }
    } else detail = kNothing;
}

void MasterMind::draw(XIIIGraphicNode* picture, int32_t left, int32_t top, float scale) {
    const auto counts = [](addr made, addr ended) { return std::array{variable<int32_t>(made), variable<int32_t>(ended)}; };
    const auto s = counts(original::kSituationsMade, original::kSituationsEnded), c = counts(original::kCrewsMade, original::kCrewsEnded);
    const auto bytes = counts(original::kBytesTaken, original::kBytesReturned); // nothing counts them
    const port::Temporary<Line> text;
    std::sprintf(text->data(), "Situations: %d-%d=%d Crews: %d-%d=%d Memory %d-%d=%d", s[0], s[1], s[0] - s[1], c[0], c[1], c[0] - c[1], bytes[0], bytes[1], bytes[0] - bytes[1]);
    write(picture, 0, 0, text, kWhite);
    if (!shown) shown = root;
    if (shown) shown->draw(picture, left, top, scale);
}

// With Ctrl: a number and + shows that move, - the situation before, \ the best line, [ and ] other details.
void MasterMind::on_key(const base::XIIIEngine::Input* input) {
    constexpr uint32_t kControl = 4;
    enum Key : uint32_t { kBackspace = 8, kPlus = 0xbb, kMinus = 0xbd, kBackquote = 0xc0, kOpenBracket = 0xdb, kBackslash = 0xdc, kCloseBracket = 0xdd };
    if (!(input->flags & kControl)) return;
    int32_t &typed = variable<int32_t>(original::kTypedNumber), &detail = variable<int32_t>(original::kShownDetail);
    const auto typed_move = [&] { return shown && typed >= 0 && typed < shown->count ? static_cast<Situation*>(shown->at(typed)) : nullptr; }; // the original crashes before the first picture
    if (input->key >= '0' && input->key <= '9') {
        typed = typed * 10 + int32_t(input->key - '0');
        return;
    }
    switch (input->key) {
    case kPlus:
        --typed;
        if (Situation* const s = typed_move()) set(shown, s);
        typed = 0;
        break;
    case kMinus:
        if (shown) shown = Ptr<Situation>{guest::to_guest(shown->parent())};
        typed = 0;
        break;
    case kBackspace: typed = 0; break;
    case kBackquote: if (Situation* const s = typed_move()) s->compute_scores(objectives.get()); break;
    case kOpenBracket: --detail; break;
    case kCloseBracket: ++detail; break;
    case kBackslash: {
        if (!shown) {
            shown = root;
            break;
        }
        Situation* s = shown->first_of_player(shown->player());
        while (s && s->parent() != shown.get()) s = s->parent(); // nothing when no move follows: then the root is shown again
        set(shown, s);
        break;
    }
    }
}

void Bot::draw(XIIIGraphicNode* picture, int32_t left, int32_t top, int32_t scale) {
    const port::Temporary<Color> clear;
    *clear = {0xff, 0, 0xff};
    picture->fill_with(&*clear);
    port::virtual_call<void>(picture, XIIIGraphicNode::kSetDefaultSourceKey);
    if (mind) mind->draw(picture, left, top, float(scale));
}
} // namespace hgn::opponents
