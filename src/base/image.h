#pragma once
// tImage: a picture in memory in any of the pixel formats of the time, and the picture files of the game ("Y13").
#include "base/object.h"

namespace hgn::base {
struct PixelFormat {
    uint32_t bits = 0, first_row = 0;             // first row in memory: 0 the bottom one, 2 the top one
    int32_t pitch = 0;
    uint32_t red = 0, green = 0, blue = 0, alpha = 0; // masks
};

#pragma pack(push, 1)
struct Image : Object {
    static constexpr std::string_view kType = ".?AVtImage@@";
    static constexpr uint32_t kOrigin = 3, kKind = 0x3c, kHasAlpha = 0x40; // parts of the flags
    static constexpr uint32_t kTopLeft = 2, kVersion = 0x1000000;
    enum Slot : uint32_t {
        kSetVersion = kObjectSlots, kPitchFor, kSetSize, kSetFlags, kSetOrigin, kSetKind, kSetFormat, kBlt, kSetName, kSetColorKey, kSetColor, kOnChanged,
        kCreate, kClear, kLoadFrom, kSaveTo, kCopyFrom, kCopyTo, kConvertImage, kConvertGraphic, kImageSlots
    };

    struct Header {                               // of a file, there with the high byte first
        char signature[4];
        uint32_t version, width, height, bits, flags, pitch, size, color_key, red, green, blue, alpha;
        uint8_t color[4];
    } header;
    port::Ptr<char> name;
    port::Ptr<uint8_t> pixels, alpha;             // alpha: one byte for each pixel
    uint32_t pixel_bytes;

    PixelFormat format() const { return {header.bits, header.flags & kOrigin, int32_t(header.pitch), header.red, header.green, header.blue, header.alpha}; }

    void clear() { port::virtual_call<void>(this, kClear); }
    void set_version(uint32_t v) { port::virtual_call<void>(this, kSetVersion, v); }
    void set_name(const char* text) { port::virtual_call<void>(this, kSetName, text); }
    void set_flags(uint32_t v) { port::virtual_call<void>(this, kSetFlags, v); }
    void set_kind(uint32_t v) { port::virtual_call<void>(this, kSetKind, v); }
    void set_color_key(uint32_t v) { port::virtual_call<void>(this, kSetColorKey, v); }
    void set_color(const uint8_t* rgb) { port::virtual_call<void>(this, kSetColor, rgb); }
    void set_format(uint32_t red, uint32_t green, uint32_t blue, uint32_t alpha_mask, uint32_t bits) { port::virtual_call<void>(this, kSetFormat, red, green, blue, alpha_mask, bits); }
    uint32_t set_size(uint32_t pitch, uint32_t width, uint32_t height, bool with_alpha) { return port::virtual_call<uint32_t>(this, kSetSize, pitch, width, height, with_alpha); }
    void on_changed() { port::virtual_call<void>(this, kOnChanged); }
    bool create(uint32_t pitch, uint32_t width, uint32_t height, const PixelFormat& f, uint32_t kind, bool with_alpha, uint32_t version) {
        return port::virtual_call<bool>(this, kCreate, pitch, width, height, f.red, f.green, f.blue, f.alpha, f.bits, f.first_row, kind, with_alpha, version);
    }
    // Copies a rectangle from the upper left corner and changes the format.
    bool blt(const uint8_t* from, const PixelFormat& a, uint8_t* to, const PixelFormat& b, uint32_t width, uint32_t height) {
        return port::virtual_call<bool>(this, kBlt, from, a.bits, a.first_row, a.pitch, a.red, a.green, a.blue, a.alpha, to, b.bits, b.first_row, b.pitch, b.red, b.green, b.blue, b.alpha, width, height);
    }

    bool load_from(addr file) { return port::virtual_call<bool>(this, kLoadFrom, file); }
    bool save_to(addr file) { return port::virtual_call<bool>(this, kSaveTo, file); }
    bool copy_from(addr graphic, addr alpha_table) { return port::virtual_call<bool>(this, kCopyFrom, graphic, alpha_table); }
    bool copy_to(addr* graphic, addr* alpha_table) { return port::virtual_call<bool>(this, kCopyTo, graphic, alpha_table); }
    bool convert_graphic(addr graphic, addr alpha_table) { return port::virtual_call<bool>(this, kConvertGraphic, graphic, alpha_table); }

    struct Own {
        static bool assign(Image*, Object* other);
        static void free(Image* i) { i->clear(); }
        static void set_version(Image*, uint32_t);
        static uint32_t pitch_for(Image* i, uint32_t width) { return i->pixel_bytes * width; }
        static uint32_t set_size(Image*, uint32_t pitch, uint32_t width, uint32_t height, bool with_alpha); // pitch 0: just wide enough. Returns the bytes
        static void set_flags(Image* i, uint32_t v) { i->header.flags = v; }
        static uint32_t set_origin(Image* i, uint32_t v) { return i->header.flags |= v & kOrigin; } // fault of the original: old bits stay
        static uint32_t set_kind(Image*, uint32_t);
        static void set_format(Image*, uint32_t red, uint32_t green, uint32_t blue, uint32_t alpha, uint32_t bits);
        static bool blt(Image*, const uint8_t* from, uint32_t from_bits, uint32_t from_origin, int32_t from_pitch, uint32_t from_red, uint32_t from_green, uint32_t from_blue, uint32_t from_alpha,
            uint8_t* to, uint32_t to_bits, uint32_t to_origin, uint32_t to_pitch, uint32_t to_red, uint32_t to_green, uint32_t to_blue, uint32_t to_alpha, uint32_t width, uint32_t height);
        static addr set_name(Image* i, const char* text) { return set_text(&i->name, text); }
        static void set_color_key(Image* i, uint32_t v) { i->header.color_key = v; }
        static void set_color(Image*, const uint8_t* rgb);
        static bool create(Image*, uint32_t pitch, uint32_t width, uint32_t height, uint32_t red, uint32_t green, uint32_t blue, uint32_t alpha, uint32_t bits, uint32_t origin,
            uint32_t kind, bool with_alpha, uint32_t version);
        static void clear(Image*);
        static bool load_from(Image*, addr file);
        static bool save_to(Image*, addr file);
        static bool copy_from(Image*, addr graphic, addr alpha);      // graphics are DirectDraw surfaces of the platform layer
        static bool copy_to(Image*, addr* graphic, addr* alpha);      // makes new ones
        static bool convert_image(Image*, Image* source);             // the pixels of another picture in the own format
        static bool convert_graphic(Image*, addr graphic, addr alpha);
    };
};
static_assert(sizeof(Image) == 0x4c);
#pragma pack(pop)

Image* construct_image(const Library&, Image*);

// One pixel as blue, green, red, and back. "Reversed" formats have red in the lowest bits.
using ConvertPixel = void (*)(const uint8_t* from, uint8_t* to);
struct PixelReader { static void rgb555(const uint8_t*, uint8_t*), bgr555(const uint8_t*, uint8_t*), rgb565(const uint8_t*, uint8_t*), bgr565(const uint8_t*, uint8_t*), rgb888(const uint8_t*, uint8_t*), bgr888(const uint8_t*, uint8_t*), rgb8888(const uint8_t*, uint8_t*); };
struct PixelWriter { static void rgb555(const uint8_t*, uint8_t*), bgr555(const uint8_t*, uint8_t*), rgb565(const uint8_t*, uint8_t*), bgr565(const uint8_t*, uint8_t*); };
} // namespace hgn::base
