#include "base/graphic.h"
#include "base/debug.h"
#include "base/engine.h"
#include "base/stream.h"
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <format>

namespace hgn::base {
using platform::ColorKey;
namespace {
const char* shown(const port::Ptr<char>& text) { return text ? text.get() : "(null)"; }
Image* create_image(const Library& library) {
    const auto image = guest::ptr<Image>(allocate(sizeof(Image)));
    return image ? construct_image(library, image) : nullptr;
}
// Leaves the bits that a picture with 15 or 16 bits for each pixel can keep.
void reduce(platform::Color* color, uint32_t bits) {
    if (bits != 15 && bits != 16) return;
    color->red &= 0xf8;
    color->green &= bits == 16 ? 0xfc : 0xf8;
    color->blue &= 0xf8;
}
void reduce(ColorKey* key, uint32_t bits) {
    if (key->mode >= ColorKey::One) reduce(&key->first, bits);
    if (key->mode == ColorKey::Range) reduce(&key->last, bits);
}
void set_key(ColorKey* key, const platform::Color* color) { key->mode = ColorKey::One; key->first = *color; }
void set_keys(ColorKey* key, const platform::Color* first, const platform::Color* last) { key->mode = ColorKey::Range; key->first = *first; key->last = *last; }
// Cuts a piece of `size` at `start` to 0..limit.
bool clip(int32_t* start, int32_t* size, int32_t limit) {
    const int32_t end = std::min(*start + *size, limit);
    *start = std::max(*start, 0);
    *size = end - *start;
    return *size > 0;
}
} // namespace

// ---- XIIIGraphicNode -----------------------------------------------------------------------------------
void XIIIGraphicNode::unlock() {
    if (canvas) platform::unlock_graphic(canvas);
    canvas = 0;
}
void XIIIGraphicNode::unselect() {
    if (device_context) platform::unselect_graphic(device_context);
    device_context = 0;
}
addr XIIIGraphicNode::load_alpha_file() {
    alpha = platform::load_alpha(name.get());
    if (alpha) platform::get_alpha_size(alpha, &width, &height);
    return alpha;
}
bool XIIIGraphicNode::Own::do_assign(XIIIGraphicNode* node, XIIIObject* other) {
    if (!XIIINode::Own::do_assign(node, other)) return false; // the original calls itself again and again here
    const auto* const source = object_cast<XIIIGraphicNode>(other);
    if (!source) return false;
    node->blit = source->blit;
    node->width = source->width;
    node->height = source->height;
    node->fill_color = source->fill_color;
    node->pen_color = source->pen_color;
    node->canvas = node->alpha = 0;
    node->alpha_factor = source->alpha_factor;
    node->alpha_blending = source->alpha_blending;
    node->alpha_info = source->alpha_info;
    node->stretch = source->stretch;
    if (node->name && node->alpha_blending && node->alpha_info) node->load_alpha_file();
    if (!source->device_context) node->unselect();
    else if (!node->device_context) node->device_context = platform::select_graphic(node->data);
    return true;
}
void XIIIGraphicNode::Own::do_free(XIIIGraphicNode* node) {
    if (node->alpha) platform::destroy_alpha(node->alpha);
    node->alpha = 0;
    XIIINode::Own::do_free(node);
}
bool XIIIGraphicNode::Own::do_save_to(const Library& library, XIIIGraphicNode* node, XIIIStream* stream) {
    const auto* const owner = static_cast<const XIIIGraphicList*>(node->list.get()); // the original crashes without a list
    if (!owner || !(owner->flags & XIIIGraphicList::kStoreAsImage)) return XIIIObject::Own::do_save_to(library, node, stream);
    const platform::Blit kept = node->blit;
    reduce(&node->blit.keys.source, owner->image->header.bits);
    reduce(&node->blit.keys.target, owner->image->header.bits);
    const bool saved = XIIIObject::Own::do_save_to(library, node, stream);
    node->blit = kept;
    return saved;
}
bool XIIIGraphicNode::Own::load_pixels(const Library& library, XIIIGraphicNode* node, XIIIStream* stream) {
    node->set_data(0);
    port::Temporary<bool> from_file, own;
    if (!stream->read_bool(&*from_file) || !stream->read_bool(&*own)) return false;
    if (!(node->flags & kStorePixels)) {
        const XIIIEngine* const engine = the_engine();
        if (!*from_file || !engine || !engine->level || !engine->level->graphics) return false;
        return port::virtual_call<addr>(node, kLoad) != 0;
    }
    auto* const file = object_cast<XIIIFileStream>(stream);
    if (!file) return false;
    Image* const image = create_image(library);
    if (!image) return false;
    const bool loaded = image->load_from(file->fetch_handle()) && port::virtual_call<bool>(node, kTakeImage, image);
    destroy_object(image);
    return loaded;
}
bool XIIIGraphicNode::Own::save_pixels(const Library& library, XIIIGraphicNode* node, XIIIStream* stream) {
    if (!stream->write_byte(node->data && node->name && !(node->flags & kOwnPixels)) || !stream->write_byte(node->data && node->flags & kOwnPixels)) return false;
    if (!(node->flags & kStorePixels)) return true;
    auto* const file = object_cast<XIIIFileStream>(stream);
    if (!file) return false;
    Image* const image = create_image(library);
    if (!image) return false;
    bool saved = false;
    if (const auto* const owner = object_cast<XIIIGraphicList>(node->list.get())) {
        if (owner->flags & XIIIGraphicList::kStoreAsImage) {
            image->assign(owner->image.get());
            saved = image->convert_graphic(node->data, node->alpha);
        } else saved = port::virtual_call<bool>(node, kGiveImage, image);
    }
    saved = saved && image->save_to(file->fetch_handle());
    destroy_object(image);
    return saved;
}
void XIIIGraphicNode::Own::dump_fields(XIIIGraphicNode* node) { debug(", Width={}, Height={}", int32_t(node->width), int32_t(node->height)); }
void XIIIGraphicNode::Own::set_data(XIIIGraphicNode* node, addr graphic) {
    node->unlock();
    node->unselect();
    if (graphic) platform::get_graphic_size(graphic, &node->width, &node->height);
    XIIINode::Own::set_data(node, graphic);
}
void XIIIGraphicNode::Own::do_unload(XIIIGraphicNode* node) {
    node->unlock();
    node->unselect();
    const addr graphic = node->data;
    XIIINode::Own::set_data(node, 0);
    node->width = node->height = 0;
    if (graphic) platform::destroy_graphic(graphic);
    if (node->alpha) platform::destroy_alpha(node->alpha);
    node->alpha = 0;
}
addr XIIIGraphicNode::Own::load(XIIIGraphicNode* node) {
    node->do_unload();
    if (!node->name || node->flags & kOwnPixels) return node->data;
    node->set_data(platform::load_graphic(node->name.get()));
    if (node->alpha_blending && node->alpha_info && !node->load_alpha_file()) node->end_alpha();
    return node->data;
}
addr XIIIGraphicNode::Own::copy_data(XIIIGraphicNode* node) {
    if (!node->data) return 0;
    if (node->name && !(node->flags & kOwnPixels)) return platform::load_graphic(node->name.get());
    const addr graphic = platform::create_graphic(node->width, node->height, &node->fill_color);
    if (!graphic) return 0;
    port::Temporary<platform::Copy> all;
    *all = {0, 0, 0, 0, node->width, node->height};
    port::Temporary<platform::ColorKeys> no_keys;
    platform::partial_graphic_to_graphic(node->data, graphic, &*all, &*no_keys, false);
    return graphic;
}
bool XIIIGraphicNode::Own::take_image(XIIIGraphicNode* node, Image* image) {
    port::Temporary<addr> graphic, alpha;
    *graphic = node->data;
    *alpha = node->alpha;
    const bool taken = image->copy_to(&*graphic, &*alpha);
    node->set_data(*graphic);
    node->set_alpha(*alpha);
    return taken;
}
bool XIIIGraphicNode::Own::give_image(XIIIGraphicNode* node, Image* image) { return image->copy_from(node->data, node->alpha); }
void XIIIGraphicNode::Own::set_store_pixels(XIIIGraphicNode* node, bool store) { node->flags = store ? node->flags | kStorePixels : node->flags & ~kStorePixels; }
void XIIIGraphicNode::Own::set_size(XIIIGraphicNode* node, int32_t w, int32_t h) {
    if (node->data) return;
    node->width = w;
    node->height = h;
}
void XIIIGraphicNode::Own::set_default_source_key(XIIIGraphicNode* node) { port::virtual_call<void>(node, kSetSourceKey, &the_engine()->transparent_color); }
void XIIIGraphicNode::Own::set_source_key(XIIIGraphicNode* node, const Color* color) { set_key(&node->blit.keys.source, color); }
void XIIIGraphicNode::Own::set_source_keys(XIIIGraphicNode* node, const Color* first, const Color* last) { set_keys(&node->blit.keys.source, first, last); }
void XIIIGraphicNode::Own::set_target_key(XIIIGraphicNode* node, const Color* color) { set_key(&node->blit.keys.target, color); }
void XIIIGraphicNode::Own::set_target_keys(XIIIGraphicNode* node, const Color* first, const Color* last) { set_keys(&node->blit.keys.target, first, last); }
void XIIIGraphicNode::Own::set_alpha(XIIIGraphicNode* node, addr alpha) {
    node->alpha_info = node->alpha_blending = alpha != 0;
    node->alpha = alpha;
}

void XIIIGraphicNode::give_back() { if (list) static_cast<XIIIGraphicList*>(list.get())->take_back(this); }
void XIIIGraphicNode::fill() { if (data) platform::fill_graphic(data, &fill_color); }
void XIIIGraphicNode::fill_with(const Color* color) { set_fill_color(color); fill(); }
uint32_t XIIIGraphicNode::pixel_at(int32_t x, int32_t y) const { return data ? platform::get_graphic_pixel(data, x, y) : 0; }
void XIIIGraphicNode::load_alpha() {
    if (!alpha && name) load_alpha_file();
    alpha_info = alpha_blending = alpha != 0;
}

void XIIIGraphicNode::copy_failed(const XIIIGraphicNode* from) const {
    debug("XIIIGraphicNode::Copy() Cannot copy from a graphic (DestNode={:08X}, DestName={}, DestData={:08X}, SourceNode={:08X}", guest::to_guest(this), shown(name), addr(data), guest::to_guest(from));
    if (from) debug(", SourceName={}, SourceData={:08X}", shown(from->name), addr(from->data));
}
XIIIGraphicNode* XIIIGraphicNode::copy(XIIIGraphicNode* from, int32_t left, int32_t top) {
    if (!data || !from || !from->data) {
        copy_failed(from);
        debug(", Left={}, Top={})\n", left, top);
        return nullptr;
    }
    port::Temporary<platform::Blit> b;
    *b = from->blit;
    b->left += left;
    b->top += top;
    platform::graphic_to_graphic(from->data, data, &*b);
    return from;
}
XIIIGraphicNode* XIIIGraphicNode::copy_part(XIIIGraphicNode* from, int32_t from_left, int32_t from_top, int32_t to_left, int32_t to_top, int32_t w, int32_t h) {
    if (!data || !from || !from->data) {
        copy_failed(from);
        debug(", SourceLeft={}, SourceTop={}, DestLeft={}, DestTop={}, Width={}, Height={})\n", from_left, from_top, to_left, to_top, w, h);
        return nullptr;
    }
    // The original adds the place of the wrong picture on both sides.
    port::Temporary<platform::Copy> part;
    *part = {blit.left + from_left, blit.top + from_top, from->blit.left + to_left, from->blit.top + to_top, w, h};
    port::Temporary<platform::ColorKeys> keys;
    *keys = from->blit.keys;
    platform::partial_graphic_to_graphic(from->data, data, &*part, &*keys, true);
    return from;
}

void XIIIGraphicNode::blend(addr to, addr from, int32_t w, int32_t h) const {
    if (alpha_info) platform::blend_alpha(to, from, alpha, w, h);
    else if (blit.keys.source.mode == ColorKey::One) platform::blend_transparent(to, from, alpha_factor, platform::convert_rgb(&blit.keys.source.first), w, h);
    else platform::blend_plain(to, from, alpha_factor, w, h);
}
void XIIIGraphicNode::render_to(addr viewport, int32_t left, int32_t top) {
    if (!viewport) {
        debug("XIIIGraphicNode::RenderTo() Cannot render to a viewport (Viewport={:08X}, Name={}, Data={:08X}, Left={}, Top={})\n", viewport, shown(name), addr(data), left, top);
        return;
    }
    if (!data && !alpha) return;
    if (stretch) {
        port::Temporary<platform::ColorKeys> keys;
        *keys = blit.keys;
        if (data) platform::stretch_graphic_to_viewport(data, viewport, &*keys);
        return;
    }
    port::Temporary<platform::Blit> b;
    *b = blit;
    b->left += left;
    b->top += top;
    if (!alpha_blending) {
        if (data) platform::graphic_to_viewport(data, viewport, &*b);
        return;
    }
    struct Bounds { int32_t left, top, width, height; };
    port::Temporary<Bounds> view;
    if (!platform::get_viewport_bounds(viewport, &view->left, &view->top, &view->width, &view->height)) return;
    // What can be seen of the picture, first inside the viewport and then on the screen.
    int32_t x = b->left, y = b->top, w = width, h = height;
    if (!clip(&x, &w, view->width) || !clip(&y, &h, view->height)) return;
    const int32_t hidden_x = x - b->left, hidden_y = y - b->top;
    x += view->left;
    y += view->top;
    const auto lock_own = [&] { return data ? platform::lock_graphic(data) : 0; };
    const auto draw = [&](addr to, addr from, int32_t to_x, int32_t to_y) {
        platform::select_pixel_at(to, to_x, to_y);
        if (from) platform::select_pixel_at(from, hidden_x, hidden_y);
        blend(to, from, w, h);
        if (from) platform::unlock_graphic(from);
    };
    if (platform::safe_to_lock_graphic(platform::get_background())) {
        const addr screen = platform::lock_graphic(platform::get_background());
        if (!screen) return;
        if (const addr own = lock_own(); own || !data) draw(screen, own, x, y);
        platform::unlock_graphic(screen);
        return;
    }
    // Otherwise the part of the screen is changed in a spare picture.
    XIIIGraphicNode* const spare = list ? static_cast<XIIIGraphicList*>(list.get())->borrow(w, h) : nullptr;
    if (!spare) return;
    port::Temporary<platform::ColorKeys> no_keys;
    port::Temporary<platform::Copy> part;
    *part = {x, y, 0, 0, w, h};
    platform::partial_graphic_to_graphic(platform::get_background(), spare->data, &*part, &*no_keys, false);
    if (const addr pixels = platform::lock_graphic(spare->data)) {
        const addr own = lock_own();
        const bool drawn = own || !data;
        if (drawn) draw(pixels, own, 0, 0);
        platform::unlock_graphic(pixels);
        if (drawn) {
            *part = {0, 0, x, y, w, h};
            platform::partial_graphic_to_graphic(spare->data, platform::get_background(), &*part, &*no_keys, false);
        }
    }
    spare->give_back();
}

void XIIIGraphicNode::replace_ink_and_paper(int32_t left, int32_t top, int32_t w, int32_t h, const Color* ink, const Color* paper, const Color* new_ink, const Color* new_paper) {
    if (!data || !clip(&left, &w, width) || !clip(&top, &h, height)) return;
    const addr pixels = platform::lock_graphic(data);
    if (!pixels) return;
    platform::select_pixel_at(pixels, left, top);
    const uint32_t d = platform::convert_rgb(new_paper), c = platform::convert_rgb(new_ink), b = platform::convert_rgb(paper), a = platform::convert_rgb(ink);
    platform::replace_ink_and_paper(pixels, a, b, c, d, w, h);
    platform::unlock_graphic(pixels);
}
void XIIIGraphicNode::replace_paper(int32_t left, int32_t top, int32_t w, int32_t h, const Color* paper, const Color* new_ink, const Color* new_paper) {
    if (!data || !clip(&left, &w, width) || !clip(&top, &h, height)) return;
    const addr pixels = platform::lock_graphic(data);
    if (!pixels) return;
    platform::select_pixel_at(pixels, left, top);
    const uint32_t c = platform::convert_rgb(new_paper), b = platform::convert_rgb(new_ink), a = platform::convert_rgb(paper);
    platform::replace_paper(pixels, a, b, c, w, h);
    platform::unlock_graphic(pixels);
}

addr XIIIGraphicNode::create_lock() {
    unlock();
    if (!data) return 0;
    pen_color = 0;
    port::virtual_call<void>(this, kDoCreateLock);
    return canvas = platform::lock_graphic(data);
}
void XIIIGraphicNode::release_lock() { unlock(); }
void XIIIGraphicNode::draw_frame(int32_t w, int32_t h) {
    platform::next_line(canvas, w, 0, pen_color);
    platform::next_line(canvas, 0, h, pen_color);
    platform::next_line(canvas, -w, 0, pen_color);
    platform::next_line(canvas, 0, -h, pen_color);
}
void XIIIGraphicNode::draw_box(int32_t w, int32_t h) { platform::fill_next_rectangle(canvas, w, h, pen_color); }
void XIIIGraphicNode::draw_ellipse(int32_t radius_x, int32_t radius_y) {
    radius_x = std::abs(radius_x);
    radius_y = std::abs(radius_y);
    const int32_t center_x = platform::get_pixel_x(canvas), center_y = platform::get_pixel_y(canvas);
    const auto plot = [&](int32_t x, int32_t y) { platform::set_pixel_color_at(canvas, x, y, pen_color); };
    const auto plot_four = [&](int32_t x, int32_t y) {
        plot(center_x - x, center_y + y);
        plot(center_x + x, center_y + y);
        plot(center_x - x, center_y - y);
        plot(center_x + x, center_y - y);
    };
    // Bresenham's circle with radius_x, pressed to radius_y.
    int32_t error = radius_x - 1;
    for (int32_t a = radius_x, b = 0; b <= a; ++b) {
        if (error < 0) error += --a + b;
        const int32_t y = platform::matrix_int(b, radius_y, radius_x);
        plot_four(b, platform::matrix_int(a, radius_y, radius_x));
        plot_four(a, y);
        error -= 2 * b + 1;
    }
    platform::select_pixel_at(canvas, center_x, center_y);
}
// Both functions colour a line in both directions up to the border and go on from there across it.
void XIIIGraphicNode::flood_row(int32_t x, int32_t y, uint32_t border) {
    const auto is_end = [&](int32_t at_x, int32_t at_y) {
        const uint32_t color = platform::get_pixel_color_at(canvas, at_x, at_y);
        return color == border || color == pen_color;
    };
    const auto pass_on = [&](int32_t at_x) {
        if (y > 0 && !is_end(at_x, y - 1)) flood_column(at_x, y - 1, border);
        if (y < height - 1 && !is_end(at_x, y + 1)) flood_column(at_x, y + 1, border);
    };
    platform::set_pixel_color(canvas, pen_color);
    int32_t left = x - 1, right = x + 1;
    for (; left >= 0 && !is_end(left, y); --left) platform::set_pixel_color(canvas, pen_color);
    for (; right < width && !is_end(right, y); ++right) platform::set_pixel_color(canvas, pen_color);
    for (int32_t i = x; i > left; --i) pass_on(i);
    for (int32_t i = x + 1; i < right; ++i) pass_on(i);
}
void XIIIGraphicNode::flood_column(int32_t x, int32_t y, uint32_t border) {
    const auto is_end = [&](int32_t at_x, int32_t at_y) {
        const uint32_t color = platform::get_pixel_color_at(canvas, at_x, at_y);
        return color == border || color == pen_color;
    };
    const auto pass_on = [&](int32_t at_y) {
        if (x > 0 && !is_end(x - 1, at_y)) flood_row(x - 1, at_y, border);
        if (y < width - 1 && !is_end(x + 1, at_y)) flood_row(x + 1, at_y, border); // y: a mistake of the original
    };
    platform::set_pixel_color(canvas, pen_color);
    int32_t top = y - 1, bottom = y + 1;
    for (; top >= 0 && !is_end(x, top); --top) platform::set_pixel_color(canvas, pen_color);
    for (; bottom < height && !is_end(x, bottom); ++bottom) platform::set_pixel_color(canvas, pen_color);
    for (int32_t i = y; i > top; --i) pass_on(i);
    for (int32_t i = y + 1; i < bottom; ++i) pass_on(i);
}
void XIIIGraphicNode::flood(int32_t x, int32_t y, uint32_t border) {
    if (x < 0 || x >= width || y < 0 || y >= height) return;
    const uint32_t color = platform::get_pixel_color_at(canvas, x, y);
    if (color != border && color != pen_color) flood_row(x, y, border);
}

// ---- XIIIGraphicList -----------------------------------------------------------------------------------
XIIIGraphicNode* XIIIGraphicList::add_filled(int32_t w, int32_t h, const platform::Color* color, bool shared, uint32_t key) {
    XIIIGraphicNode* node = nullptr;
    std::string text;
    if (shared) {
        text = std::format("={:04x}{:04x}{:02x}{:02x}{:02x}{:08x}", uint32_t(w), uint32_t(h), color->red, color->green, color->blue, key);
        int32_t place;
        if (find_place(GuestText(text), &place)) if (auto* const known = static_cast<XIIIGraphicNode*>(index->items()[place].get())) return known;
        if (place < 0) return nullptr;
        node = static_cast<XIIIGraphicNode*>(add_at(place, create_node()));
    } else node = static_cast<XIIIGraphicNode*>(append(create_node()));
    if (!node) return nullptr;
    node->set_fill_color(color);
    node->set_data(platform::create_graphic(w, h, color));
    if (shared) node->set_name(GuestText(text));
    return node;
}
XIIIGraphicNode* XIIIGraphicList::add_empty(int32_t w, int32_t h) {
    port::Temporary<platform::Color> black;
    return add_filled(w, h, &*black, false, 0);
}
XIIIGraphicNode* XIIIGraphicList::add_file(const char* text) {
    if (!text) return nullptr;
    if (XIIINode* const known = find_name(text)) return static_cast<XIIIGraphicNode*>(known);
    if (flags & kFromFiles) {
        XIIIObject* const object = load_object_file(3, text, 16, this);
        if (auto* const node = object_cast<XIIIGraphicNode>(object)) return node;
        destroy_object(object);
    }
    auto* const node = static_cast<XIIIGraphicNode*>(create_named(text));
    if (append(node) && !node->data) node->load();
    return node;
}
XIIIGraphicNode* XIIIGraphicList::add_file_at(const char* text, int32_t left, int32_t top, bool with_alpha) {
    auto* const node = static_cast<XIIIGraphicNode*>(XIIISortedList::Own::add_named(this, text));
    if (!node) return nullptr;
    node->move_to(left, top);
    if (with_alpha) node->load_alpha();
    else if (!node->data) node->load();
    return node;
}
XIIIGraphicNode* XIIIGraphicList::borrow(int32_t w, int32_t h) { // the spare ones are at the start of the list
    for (auto* node = static_cast<XIIIGraphicNode*>(first.get()); node && node->flags & XIIIGraphicNode::kSpare; node = static_cast<XIIIGraphicNode*>(node->next.get())) {
        if (node->flags & XIIIGraphicNode::kSpareInUse || node->width < w || node->height < h) continue;
        node->flags |= XIIIGraphicNode::kSpareInUse;
        return node;
    }
    auto* const node = static_cast<XIIIGraphicNode*>(insert_before(first.get(), create_node()));
    if (!node) return nullptr;
    port::Temporary<platform::Color> black;
    node->set_data(platform::create_graphic(w, h, &*black));
    node->flags |= XIIIGraphicNode::kSpare | XIIIGraphicNode::kSpareInUse;
    return node;
}
void XIIIGraphicList::take_back(XIIIGraphicNode* node) {
    if (!node) return;
    if (!node->data) return destroy_object(node);
    node->unlink();
    node->set_name(nullptr);
    insert_before(first.get(), node);
    node->flags = (node->flags | XIIIGraphicNode::kSpare) & ~XIIIGraphicNode::kSpareInUse;
}
void XIIIGraphicList::Own::do_free(XIIIGraphicList* list) {
    destroy_object(list->image.get());
    list->image.value = 0;
    XIIISortedList::Own::do_free(list);
}
void XIIIGraphicList::Own::set_from_files(XIIIGraphicList* list, bool on) { list->flags = on ? list->flags | kFromFiles : list->flags & ~kFromFiles; }
void XIIIGraphicList::Own::set_image_format(XIIIGraphicList* list, const Image* from) { // the original copies the pointers as well, so both share name and pixels
    std::memcpy(reinterpret_cast<char*>(list->image.get()) + sizeof(Object), reinterpret_cast<const char*>(from) + sizeof(Object), sizeof(Image) - sizeof(Object));
}

XIIIGraphicNode* construct_graphic_node(const Library& library, XIIIGraphicNode* node) {
    construct_xiii_node(library, node);
    node->table = library.at(library.graphic_node);
    std::memset(static_cast<void*>(&node->blit), 0, sizeof(XIIIGraphicNode) - sizeof(XIIINode));
    return node;
}
XIIIGraphicNode* create_graphic_node(const Library& library) {
    const auto node = guest::ptr<XIIIGraphicNode>(allocate(sizeof(XIIIGraphicNode)));
    return node ? construct_graphic_node(library, node) : nullptr;
}
XIIIGraphicList* construct_graphic_list(const Library& library, XIIIGraphicList* list) {
    construct_sorted_list(library, list);
    list->table = library.at(library.graphic_list);
    XIIIList::Own::set_unique(list, true);
    Image* const image = create_image(library);
    list->image.value = guest::to_guest(image);
    if (image) image->create(0, 1, 1, {16, 2, 0, 0xf800, 0x7e0, 0x1f, 0}, 0, true, Image::kVersion);
    return list;
}
XIIIGraphicList* create_graphic_list(const Library& library) {
    const auto list = guest::ptr<XIIIGraphicList>(allocate(sizeof(XIIIGraphicList)));
    return list ? construct_graphic_list(library, list) : nullptr;
}
} // namespace hgn::base
