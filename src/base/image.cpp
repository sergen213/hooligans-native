#include "base/image.h"
#include "base/debug.h"
#include "base/platform.h"
#include <algorithm>
#include <array>
#include <bit>

namespace hgn::base {
namespace {
constexpr char kSignature[] = "Y13";
uint16_t half(const uint8_t* p) { uint16_t v; std::memcpy(&v, p, 2); return v; }
void put_half(uint8_t* p, uint32_t v) { const auto h = uint16_t(v); std::memcpy(p, &h, 2); }
uint32_t pack555(uint8_t red, uint8_t green, uint8_t blue) { return uint32_t(red & 0xf8) << 7 | uint32_t(green & 0xf8) << 2 | uint32_t(blue >> 3); }
uint32_t pack565(uint8_t red, uint8_t green, uint8_t blue) { return uint32_t(red & 0xf8) << 8 | uint32_t(green & 0xfc) << 3 | uint32_t(blue >> 3); }
} // namespace
void PixelReader::rgb555(const uint8_t* p, uint8_t* c) { const uint32_t v = half(p); c[2] = v >> 7 & 0xf8; c[1] = v >> 2 & 0xf8; c[0] = uint8_t(v << 3); }
void PixelReader::bgr555(const uint8_t* p, uint8_t* c) { const uint32_t v = half(p); c[2] = uint8_t(v << 3); c[1] = v >> 2 & 0xf8; c[0] = v >> 7 & 0xf8; }
void PixelReader::rgb565(const uint8_t* p, uint8_t* c) { const uint32_t v = half(p); c[2] = v >> 8 & 0xf8; c[1] = v >> 3 & 0xfc; c[0] = uint8_t(v << 3); }
void PixelReader::bgr565(const uint8_t* p, uint8_t* c) { const uint32_t v = half(p); c[2] = uint8_t(v << 3); c[1] = v >> 3 & 0xfc; c[0] = v >> 8 & 0xfc; } // blue gets one bit of green
void PixelReader::rgb888(const uint8_t* p, uint8_t* c) { std::memmove(c, p, 3); }
void PixelReader::bgr888(const uint8_t* p, uint8_t* c) { const uint8_t v[] = {p[2], p[1], p[0]}; std::memcpy(c, v, 3); }
void PixelReader::rgb8888(const uint8_t* p, uint8_t* c) { std::memmove(c, p, 4); }
void PixelWriter::rgb555(const uint8_t* c, uint8_t* p) { put_half(p, pack555(c[2], c[1], c[0])); }
void PixelWriter::bgr555(const uint8_t* c, uint8_t* p) { put_half(p, pack555(c[0], c[1], c[2])); }
void PixelWriter::rgb565(const uint8_t* c, uint8_t* p) { put_half(p, pack565(c[2], c[1], c[0])); }
void PixelWriter::bgr565(const uint8_t* c, uint8_t* p) { put_half(p, pack565(c[0], c[1], c[2])); }

namespace {
ConvertPixel reader_for(uint32_t bits, bool red_first) {
    switch (bits) {
    case 15: return red_first ? PixelReader::rgb555 : PixelReader::bgr555;
    case 16: return red_first ? PixelReader::rgb565 : PixelReader::bgr565;
    case 24: return red_first ? PixelReader::rgb888 : PixelReader::bgr888;
    case 32: return red_first ? PixelReader::rgb8888 : PixelReader::bgr888;
    default: return nullptr;
    }
}
ConvertPixel writer_for(uint32_t bits, bool red_first) {
    switch (bits) {
    case 15: return red_first ? PixelWriter::rgb555 : PixelWriter::bgr555;
    case 16: return red_first ? PixelWriter::rgb565 : PixelWriter::bgr565;
    default: return reader_for(bits, red_first);  // whole bytes are only put in the other order
    }
}
template <class From, class To, class Change> void convert_rows(const uint8_t* from, int32_t from_pitch, uint8_t* to, uint32_t to_pitch, uint32_t width, uint32_t height, Change change) {
    // The original counts the distance of rows in whole pixels.
    const int32_t from_row = from_pitch / int32_t(sizeof(From)) * int32_t(sizeof(From));
    const uint32_t to_row = to_pitch / sizeof(To) * sizeof(To);
    for (; height; --height, from += from_row, to += to_row)
        for (uint32_t x = 0; x < width; ++x) {
            From a;
            std::memcpy(&a, from + x * sizeof(From), sizeof a);
            const To b = To(change(a));
            std::memcpy(to + x * sizeof(To), &b, sizeof b);
        }
}
template <class... A> bool complain(Image* image, std::format_string<const A&..., const std::string&> format, const A&... values) {
    const std::string name = name_of(image); // the class remembers its name from here on, in every mode
    if (debug_mode()) write_debug_text(std::format(format, values..., name));
    return false;
}
const char* shown(const port::Ptr<char>& text) { return text ? text.get() : "(null)"; }
} // namespace

Image* construct_image(const Library& library, Image* image) {
    std::memset(static_cast<void*>(image), 0, sizeof(Image));
    image->table = library.at(library.image);
    return image;
}
bool Image::Own::assign(Image* image, Object* other) {
    const auto* const source = object_cast<Image>(other);
    if (source) {
        const Header& h = source->header;
        image->set_version(h.version);
        image->set_name(source->name.get());
        image->set_flags(h.flags);
        image->set_format(h.red, h.green, h.blue, h.alpha, h.bits);
        image->set_color_key(h.color_key);
        image->set_color(h.color);
        if (image->set_size(h.pitch, h.width, h.height, h.flags & kHasAlpha)
            && image->blt(source->pixels.get(), image->format(), image->pixels.get(), image->format(), image->header.width, image->header.height)) {
            if (source->alpha) std::memcpy(image->alpha.get(), source->alpha.get(), size_t(image->header.width) * image->header.height);
            return true;
        }
    }
    image->clear();
    return false;
}
void Image::Own::set_version(Image* image, uint32_t version) {
    std::memcpy(image->header.signature, kSignature, sizeof kSignature);
    image->header.version = version;
}
uint32_t Image::Own::set_size(Image* image, uint32_t pitch, uint32_t width, uint32_t height, bool with_alpha) {
    Header& h = image->header;
    h.flags &= ~kHasAlpha;
    h.size = h.pitch = h.height = h.width = 0;
    release(&image->alpha);
    release(&image->pixels);
    if (!pitch) pitch = port::virtual_call<uint32_t>(image, kPitchFor, width);
    if (!pitch || !width || !height) return 0;
    const auto no_memory = [&](const char* what) {
        return complain(image, "tImage::SetSize() Cannot create the {} buffer - Out of memory (Pitch={}, Width={}, Height={}, Image={})\n", what, pitch, width, height);
    };
    const uint32_t size = pitch * height;
    if (!replace_block(&image->pixels.value, size)) return no_memory("image");
    if (with_alpha) {
        if (!replace_block(&image->alpha.value, width * height)) { release(&image->pixels); return no_memory("alpha"); }
        h.flags |= kHasAlpha;
    }
    h.width = width;
    h.height = height;
    h.pitch = pitch;
    return h.size = size;
}
uint32_t Image::Own::set_kind(Image* image, uint32_t kind) {
    image->header.flags &= ~kKind;
    kind &= kKind;
    if (kind != 4 && kind != 8 && kind != 0xc && kind != 0x10 && kind != 0x30) return 0;
    image->header.flags |= kind;
    return kind;
}
void Image::Own::set_format(Image* image, uint32_t red, uint32_t green, uint32_t blue, uint32_t alpha, uint32_t bits) {
    Header& h = image->header;
    const int most = std::max({std::bit_width(red), std::bit_width(green), std::bit_width(blue), std::bit_width(alpha)});
    const bool good = !(red & green & blue) && (most == 32 || most == 24 || most == 16 || most == 15);
    h.red = good ? red : 0;
    h.green = good ? green : 0;
    h.blue = good ? blue : 0;
    h.alpha = good ? alpha : 0;
    h.bits = good ? bits : 0;
    image->pixel_bytes = good ? (bits + 7) >> 3 : 0;
}
void Image::Own::set_color(Image* image, const uint8_t* rgb) { std::memcpy(image->header.color, rgb, 3); }

bool Image::Own::blt(Image* image, const uint8_t* from, uint32_t from_bits, uint32_t from_origin, int32_t from_pitch, uint32_t from_red, uint32_t from_green, uint32_t from_blue, uint32_t from_alpha,
    uint8_t* to, uint32_t to_bits, uint32_t to_origin, uint32_t to_pitch, uint32_t to_red, uint32_t to_green, uint32_t to_blue, uint32_t to_alpha, uint32_t width, uint32_t height) {
    if (!from) return complain(image, "tImage::Blt() Null-pointer to the source specified (Image={})\n");
    if (!to) return complain(image, "tImage::Blt() Null-pointer to the destination specified (Image={})\n");
    if (from_origin == 0 && to_origin == kTopLeft) { // upside down
        from += int64_t(int32_t((height - 1) * uint32_t(from_pitch)));
        from_pitch = -from_pitch;
    } else if (from_origin != kTopLeft || to_origin != kTopLeft)
        complain(image, "tImage::Blt() Origin not supported (Source={}, Dest={}, Image={})\n", from_origin, to_origin); // and goes on

    if (from_red == to_red && from_blue == to_blue && from_bits == to_bits) {
        const uint32_t bytes = ((from_bits + 7) >> 3) * width;
        for (; height; --height, from += from_pitch, to += to_pitch) std::memcpy(to, from, bytes);
        return true;
    }
    const bool from_red_first = from_red > from_blue, to_red_first = to_red > to_blue;
    if (from_red_first && to_red_first) {
        if (from_bits == 16 && to_bits == 15) {
            convert_rows<uint16_t, uint16_t>(from, from_pitch, to, to_pitch, width, height, [](uint32_t v) { return (v >> 1 & 0x7fe0) | (v & 0x1f); });
            return true;
        }
        if (from_bits == 32 && to_bits == 16) {
            convert_rows<uint32_t, uint16_t>(from, from_pitch, to, to_pitch, width, height, [](uint32_t v) { return (v >> 8 & 0xf800) | (v >> 5 & 0x7e0) | (v >> 3 & 0x1f); });
            return true;
        }
        if (from_bits == 16 && to_bits == 32) {
            convert_rows<uint16_t, uint32_t>(from, from_pitch, to, to_pitch, width, height, [](uint32_t v) { return (v & 0xf800) << 8 | (v & 0x7e0) << 5 | (v & 0x1f) << 3; });
            return true;
        }
    }
    const ConvertPixel read = reader_for(from_bits, from_red_first), write = writer_for(to_bits, to_red_first);
    if (!read) return complain(image, "tImage::Blt() Source format not supported (BitsPerPixel={}, Red={:x}, Green={:x}, Blue={:x}, Alpha={:x}, Image={})\n", int32_t(from_bits), from_red, from_green, from_blue, from_alpha);
    if (!write) return complain(image, "tImage::Blt() Destination format not supported (BitsPerPixel={}, Red={:x}, Green={:x}, Blue={:x}, Alpha={:x}, Image={})\n", int32_t(to_bits), to_red, to_green, to_blue, to_alpha);
    const uint32_t from_step = (from_bits + 7) >> 3, to_step = (to_bits + 7) >> 3;
    uint8_t color[4] = {};
    for (; height; --height, from += from_pitch, to += to_pitch)
        for (uint32_t x = 0; x < width; ++x) {
            read(from + x * from_step, color);
            write(color, to + x * to_step);
        }
    return true;
}
bool Image::Own::create(Image* image, uint32_t pitch, uint32_t width, uint32_t height, uint32_t red, uint32_t green, uint32_t blue, uint32_t alpha, uint32_t bits, uint32_t origin,
    uint32_t kind, bool with_alpha, uint32_t version) {
    image->set_version(version);
    port::virtual_call<void>(image, kSetOrigin, origin);
    image->set_kind(kind);
    image->set_format(red, green, blue, alpha, bits);
    if (const uint32_t b = image->header.bits; b != 32 && b != 24 && b != 16 && b != 15)
        complain(image, "tImage::Create() Color depth not supported (Bits/Pixel={}, Image={})\n", b);
    else if (width && height && image->set_size(pitch, width, height, with_alpha)) { image->on_changed(); return true; }
    image->clear();
    return false;
}
void Image::Own::clear(Image* image) {
    image->set_version(0);
    image->set_name(nullptr);
    image->set_flags(0);
    image->set_format(0, 0, 0, 0, 0);
    image->set_color_key(0);
    port::Temporary<std::array<uint8_t, 4>> black;
    image->set_color(black->data());
    image->set_size(0, 0, 0, false);
    image->on_changed();
}

namespace {
void swap_header(Image::Header& h) {
    for (uint32_t* v = &h.version; v <= &h.alpha; ++v) *v = std::byteswap(*v);
}
template <class File> bool file_error(Image* image, const char* what, File file) {
    return complain(image, "tImage::{} (File={:x}, Name={}, Image={})\n", what, file, shown(image->name));
}
} // namespace
bool Image::Own::load_from(Image* image, addr file) {
    image->clear();
    if (!file) return false;
    port::Temporary<uint32_t> done;
    const auto read = [&](void* to, uint32_t bytes) { return platform::read_file(file, to, bytes, &*done) && *done == bytes; };
    Header& h = image->header;
    if (!read(&h, sizeof h)) return file_error(image, "LoadFrom() Cannot read the image header", file);
    if (std::strncmp(h.signature, kSignature, 4) != 0)
        return complain(image, "tImage::LoadFrom() The image is not a XIII image - It does not contain the {} signature (File={:x}, Name={}, Image={})\n", kSignature, file, shown(image->name));
    swap_header(h);
    if (!image->create(h.pitch, h.width, h.height, image->format(), h.flags & kKind, h.flags & kHasAlpha, h.version)) return false;
    if (h.size && !read(image->pixels.get(), h.size)) return file_error(image, "LoadFrom() Cannot read the image data", file);
    if (const uint32_t bytes = h.width * h.height; (h.flags & kHasAlpha) && bytes && !read(image->alpha.get(), bytes)) return file_error(image, "LoadFrom() Cannot read the alpha channel", file);
    image->on_changed();
    return true;
}
bool Image::Own::save_to(Image* image, addr file) {
    if (!file) return false;
    image->on_changed();
    port::Temporary<uint32_t> done;
    const auto write = [&](const void* from, uint32_t bytes) { return platform::write_file(file, from, bytes, &*done) && *done == bytes; };
    port::Temporary<Header> header;
    *header = image->header;
    swap_header(*header);
    if (!write(&*header, sizeof(Header))) return file_error(image, "SaveTo() Cannot write the image header", file);
    if (image->pixels && !write(image->pixels.get(), image->header.size)) return file_error(image, "SaveTo() Cannot write the image data", file);
    if (image->alpha && !write(image->alpha.get(), image->header.width * image->header.height)) return file_error(image, "SaveTo() Cannot write the alpha channel", file);
    return true;
}

namespace {
class LockedGraphic {                             // the pixels of a graphic can be used while this exists
public:
    explicit LockedGraphic(addr graphic) : m_pixels(platform::lock_graphic(graphic)) {
        if (!m_pixels) return;
        port::Temporary<std::array<uint32_t, 7>> v;
        uint32_t* const p = v->data();
        platform::get_pixel_format(m_pixels, p, p + 1, p + 2, p + 3, p + 4, p + 5, p + 6);
        format = {.bits = p[4], .first_row = p[5], .pitch = int32_t(p[6]), .red = p[0], .green = p[1], .blue = p[2], .alpha = p[3]};
    }
    ~LockedGraphic() { if (m_pixels) platform::unlock_graphic(m_pixels); }
    LockedGraphic(const LockedGraphic&) = delete;
    LockedGraphic& operator=(const LockedGraphic&) = delete;
    explicit operator bool() const { return m_pixels != 0; }
    uint8_t* pixels() const { return platform::get_pixel_address(m_pixels, 0, 0); }
    PixelFormat format;

private:
    addr m_pixels;
};
struct Size { uint32_t width, height; };
Size size_of(addr graphic) {
    port::Temporary<int32_t> width, height;
    platform::get_graphic_size(graphic, &*width, &*height);
    return {uint32_t(*width), uint32_t(*height)};
}
} // namespace
bool Image::Own::copy_from(Image* image, addr graphic, addr alpha) {
    image->clear();
    const Size size = size_of(graphic);
    bool good = false;
    if (const LockedGraphic source(graphic); source) {
        if (source.format.first_row != kTopLeft)
            complain(image, "tImage::CopyFrom() Origin other than 2 (top left) is not supported (Origin={}, Graphic={:08X}, Image={})\n", source.format.first_row, graphic);
        else if (image->create(0, size.width, size.height, source.format, 0, alpha != 0, Image::kVersion)) {
            good = image->blt(source.pixels(), source.format, image->pixels.get(), image->format(), image->header.width, image->header.height);
            if (alpha && !platform::extract_alpha(alpha, image->alpha.get())) good = false;
        }
    }
    if (!good) image->clear();
    return good;
}
bool Image::Own::copy_to(Image* image, addr* graphic, addr* alpha) {
    if (!graphic || !alpha) return false;
    if (*graphic) platform::destroy_graphic(*graphic);
    *graphic = 0;
    if (*alpha) platform::destroy_alpha(*alpha);
    *alpha = 0;
    const Header& h = image->header;
    if (!h.width || !h.height) return false;
    port::Temporary<platform::Color> black;
    *graphic = platform::create_graphic(int32_t(h.width), int32_t(h.height), &*black);
    if (!*graphic) return false;
    bool good = false;
    if (const LockedGraphic target(*graphic); target) good = image->blt(image->pixels.get(), image->format(), target.pixels(), target.format, h.width, h.height);
    if (good && image->alpha) {
        *alpha = platform::create_alpha(h.width, h.height, image->alpha.get(), h.width, 0, 2);
        good = *alpha != 0;
    }
    if (!good) { platform::destroy_graphic(*graphic); *graphic = 0; }
    return good;
}
bool Image::Own::convert_image(Image* image, Image* source) {
    bool good = false;
    if (source != image) {
        const Header& h = source->header;
        if (image->set_size(0, h.width, h.height, h.flags & kHasAlpha)) {
            if (image->alpha) std::memcpy(image->alpha.get(), source->alpha.get(), size_t(image->header.width) * image->header.height);
            image->set_kind(h.flags & kKind);
            image->set_color_key(h.color_key);
            image->set_color(h.color);
            good = image->blt(source->pixels.get(), source->format(), image->pixels.get(), image->format(), image->header.width, image->header.height);
        }
    }
    if (!good) image->clear();                    // also when it should convert itself
    return good;
}
bool Image::Own::convert_graphic(Image* image, addr graphic, addr alpha) {
    const Size size = size_of(graphic);
    bool good = false;
    if (image->set_size(0, size.width, size.height, alpha != 0)) {
        if (alpha && image->alpha) platform::extract_alpha(alpha, image->alpha.get());
        if (const LockedGraphic source(graphic); source) good = image->blt(source.pixels(), source.format, image->pixels.get(), image->format(), image->header.width, image->header.height);
    }
    if (!good) image->clear();
    return good;
}
} // namespace hgn::base
