#include "screens/menu.h"
#include "screens/sounds.h"
#include "screens/tables.h"
#include "ui/sequence.h"
#include "ui/sprite.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

namespace hgn::screens {
void play(int32_t sound) {
    if (sound) platform::play_sound(sounds::get(sound), 1);
}
namespace {
XIIIPage* construct_plain_page(XIIIPage* p) { return construct_page(kProgram, p); }
} // namespace
XIIIPage* new_page() { return create<XIIIPage, construct_plain_page>(); }
Sequence* new_sequence(XIIIGraphicNode* picture) {
    auto* const s = create<Sequence, sequence::construct>();
    call(s, Sequence::kSetFramesPerPulse, 24u);
    if (picture) sequence::add_graphic(s, picture, 0, 0, 1);
    return s;
}
void recolor(XIIIGraphicNode* picture, const Color& from1, const Color& to1, const Color& from2, const Color& to2) {
    port::Temporary<std::array<Color, 4>> c;
    *c = {from1, to1, from2, to2};
    picture->replace_ink_and_paper(0, 0, picture->width, picture->height, &(*c)[0], &(*c)[1], &(*c)[2], &(*c)[3]);
}
void highlight(XIIIPage* page, const XIIIGraphicNode* size, bool on) {
    const Color color = the_menu()->color1;
    port::Temporary<std::array<Color, 4>> c;
    *c = {on ? kBlack : color, on ? color : kBlack, kBlack, kBlack};
    page->paper->replace_ink_and_paper(0, 0, size->width, size->height, &(*c)[0], &(*c)[1], &(*c)[2], &(*c)[3]);
}
char* copy_text(const char* text) {
    if (!text) return nullptr;
    const auto copy = guest::ptr<char>(allocate(uint32_t(std::strlen(text)) + 1));
    return copy ? std::strcpy(copy, text) : nullptr;
}
int32_t whole(double value) { return int32_t(int64_t(value)); }
XIIIPage* add_page(XIIIList* to) { return add(to, new_page()); }
void leave_out_transparent(XIIIPage* page) { call(page->paper.get(), XIIIGraphicNode::kSetDefaultSourceKey); }
void print(XIIIPage* page, const char* text) { page->print(text); }
void print_centered(XIIIPage* page, const char* text) { call(page, XIIIPage::kPrintCentered, text); }
void cut_out(XIIIGraphicNode* picture, addr mask) {
    constexpr port::Original<void(addr, addr, uint32_t, int32_t, int32_t)> blend_mask{"xiiigame", 0x10012920, port::Convention::Cdecl};
    const addr pixels = picture->create_lock();
    if (!pixels) return;
    platform::select_pixel_at(picture->canvas, 0, 0);
    port::Temporary<Point> size;
    platform::get_alpha_size(mask, &size->x, &size->y);
    const int32_t w = picture->width, h = picture->height, there = size->x * size->y;
    if (there >= w * h) blend_mask(pixels, mask, 0, w, h);
    else {
        // One mask is narrower than its button. The original takes the wrong length of a line, too, and reads behind the mask, where chance
        // decides what is shown; 0 leaves the pixels alone.
        const addr bytes = guest::alloc(size_t(w * h));
        platform::extract_alpha(mask, guest::ptr<uint8_t>(bytes));
        const addr whole = platform::create_alpha(uint32_t(w), uint32_t(h), guest::ptr<uint8_t>(bytes), uint32_t(w), 0, 2);
        blend_mask(pixels, whole, 0, w, h);
        platform::destroy_alpha(whole);
        guest::free(bytes);
    }
    picture->release_lock();
}

namespace background {
void destruct(HGMenuBackground* b) {
    use_table(b, tables::kBackground);
    if (b->unknown_c0) destroy_object(b->unknown_c0.get());
    port::Original<void(XIIISprite*)>{"hooligans", 0x461130, port::Convention::Thiscall}(b);
}
namespace {
constexpr int32_t kPanelWidth = 311, kPanelHeight = 480;
void tint_with(XIIIGraphicNode* picture, XIIIGraphicNode* tint) {
    constexpr port::Original<void(addr, addr, uint8_t)> blend_pixel{"xiiigame", 0x10010df0, port::Convention::Cdecl};
    const addr from = tint->create_lock();
    if (!from) return;
    if (const addr to = picture->create_lock()) {
        for (int32_t y = 0; y < picture->height; ++y)
            for (int32_t x = 0; x < picture->width; ++x) {
                platform::select_pixel_at(tint->canvas, x, y);
                platform::select_pixel_at(picture->canvas, x, y);
                blend_pixel(to, from, 192);
            }
        picture->release_lock();
    }
    tint->release_lock();
}
XIIIGraphicNode* new_black(int32_t w, int32_t h) {
    const port::Temporary<Color> black;
    return the_menu()->graphics->add_filled(w, h, &*black, false, 0);
}
} // namespace
namespace { uint32_t& last_number() { return guest::ref<uint32_t>(kProgram.at(tables::kBackgroundNumber)); } }
uint32_t number() { return last_number(); }
HGMenuBackground* construct(HGMenuBackground* b) {
    sprite::construct(b);
    use_table(b, tables::kBackground);
    b->picture.value = 0;
    b->unknown_c0.value = 0;
    return b;
}
void on_populate(HGMenuBackground* b) {
    b->set_location(b->cell()->width / 2, b->cell()->height / 2);
    sequence::add_file(sprite::add_sequence(b, 24, -1), GuestText("baseC"), 1);
    b->picture.value = 0;
    b->select_sequence(static_cast<Sequence*>(b->first.get()));
    call(b, XIIISprite::kSetInput, true);
}
void clear(HGMenuBackground* b) {
    destroy(b->picture);
    call(b->frame.get(), XIIINode::kSetData, 0);
}
// Fills the picture. The game has pictures for three sizes of the screen; for others the middle of one of them is enlarged, its shape kept.
static void cover(XIIIGraphicNode* picture, addr from, Point size) {
    const double scale = std::max(double(picture->width) / size.x, double(picture->height) / size.y);
    const Point part{std::min(size.x, int32_t(std::lround(picture->width / scale))), std::min(size.y, int32_t(std::lround(picture->height / scale)))};
    const port::Temporary<platform::Blit> place;
    if (part.x == picture->width && part.y == picture->height) {
        platform::graphic_to_graphic(from, picture->data, &*place);
        return;
    }
    XIIIGraphicNode* const middle = new_black(part.x, part.y);
    port::Temporary<platform::Copy> area;
    *area = {(size.x - part.x) / 2, (size.y - part.y) / 2, 0, 0, part.x, part.y};
    platform::partial_graphic_to_graphic(from, middle->data, &*area, &place->keys, false);
    platform::stretch_graphic(middle->data, picture->data, &place->keys.source);
    destroy_object(middle);
}
void paint(HGMenuBackground* b, addr behind, XIIIGraphicNode* tint) {
    ++last_number();
    clear(b);
    const XIIIEngine* const engine = the_engine();
    XIIIGraphicNode* const picture = new_black(engine->screen_width, engine->screen_height);
    b->picture.value = guest::to_guest(picture);
    if (behind) {
        port::Temporary<Point> size;
        platform::get_graphic_size(behind, &size->x, &size->y);
        cover(picture, behind, *size);
        tint_with(picture, tint);
    } else {
        tint->set_alpha_factor(255);
        picture->copy(tint, 0, 0);
    }
    const Point menu = menu_place();
    XIIIGraphicNode* const panel = new_black(kPanelWidth, kPanelHeight);
    panel->copy_part(picture, menu.x, menu.y, 0, 0, kPanelWidth, kPanelHeight);
    if (const addr mask = platform::load_alpha(GuestText(the_menu()->in_mission ? "mnpbutti" : "mnpbuttm"))) {
        cut_out(panel, mask);
        platform::destroy_alpha(mask);
    }
    picture->copy_part(panel, 0, 0, menu.x, menu.y, kPanelWidth, kPanelHeight);
    destroy_object(panel);
    call(b->frame.get(), XIIINode::kSetData, picture);
    b->start_animation();
    call(b->frame.get(), Frame::kSetLocation, -(picture->width / 2), -(picture->height / 2));
}
bool on_key_down(HGMenuBackground*, Input* input) {
    constexpr uint32_t kEscape = 27;
    if (input->key == kEscape && the_menu()->can_resume) menu::resume();
    return true;
}
} // namespace background
} // namespace hgn::screens
