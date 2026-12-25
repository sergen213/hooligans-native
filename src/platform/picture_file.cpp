#include "platform/picture_file.h"
#include "platform/files.h"
#include "platform/report.h"
#include <bit>
#include <cstdlib>
#include <cstring>

namespace hgn::platform {
#pragma pack(push, 1)
struct FileHead { char signature[2]; uint32_t bytes, unused, pixels_at; };
struct PictureFile::Info {                        // of the file; older versions end earlier
    static constexpr uint32_t kOldest = 12, kUsual = 0x28, kFourth = 0x6c, kFifth = 0x7c;
    static constexpr uint32_t kWithMasks = 3;     // a compression that is none
    uint32_t bytes;
    int32_t width, height;                        // height below 0: the first row is the highest
    uint16_t planes, bits;
    uint32_t compression, image_bytes, across, down, colors_used, colors_important;
    uint32_t red, green, blue, alpha;
    uint8_t color_space[kFifth - 0x38];
};
static_assert(sizeof(FileHead) == 14);
struct OldInfo { uint16_t width, height, planes, bits; };
#pragma pack(pop)

namespace {
struct Block {                                    // memory for a moment
    addr at;
    explicit Block(uint32_t bytes) : at(allocate(bytes)) {}
    ~Block() { release(at); }
    Block(const Block&) = delete;
    Block& operator=(const Block&) = delete;
};
uint32_t row_bytes(uint32_t width, uint32_t bits) {
    const uint32_t bytes = bits >= 15 ? (bits + 7) / 8 * width : bits == 8 ? width : bits == 4 ? (width + 1) / 2 : (width + 7) / 8;
    return (bytes + 3) & ~3u;
}
uint32_t index_at(const uint8_t* row, uint32_t x, uint32_t bits) {
    switch (bits) {
    case 8: return row[x];
    case 4: return x & 1 ? row[x / 2] & 15 : row[x / 2] >> 4;
    default: return row[x / 8] >> (7 - x % 8) & 1; // the original took the first eight pixels of each row from other memory
    }
}
template <class T, class Change> void convert_row(const uint8_t* from, uint32_t step, Pixel* to, int32_t count, Change change) {
    for (; count; --count, from += step) {
        T value{};
        std::memcpy(&value, from, step);
        *to++ = Pixel(change(uint32_t(value)));
    }
}
} // namespace

PictureFile::PictureFile(const char* name) : object_(allocate(0xe2)), title_(copy_of(name)) {}
PictureFile::~PictureFile() {
    release(title_);
    release(pixels_);
    release(object_);
}
bool PictureFile::resize(uint32_t pitch, int32_t width, int32_t height) {
    release(pixels_);
    if (!pitch || width < 1 || height < 1) return false;
    pixels_ = allocate(pitch * uint32_t(height));
    pitch_ = pitch;
    width_ = width;
    height_ = height;
    return pixels_ != 0;
}
bool PictureFile::read(addr file) {
    release(title_);
    release(pixels_);
    FileHead head;
    if (!read_all(file, &head, sizeof head)) { report("a picture cannot be read"); return false; }
    if (head.signature[0] != 'B' && head.signature[1] != 'M') { report("a picture is not a bitmap file"); return false; }

    Info info{};
    if (!read_all(file, &info.bytes, 4)) { report("a picture ends too early"); return false; }
    if (info.bytes > Info::kFifth) info.bytes = Info::kFifth;
    if (info.bytes == Info::kOldest) {
        OldInfo old;
        if (!read_all(file, &old, sizeof old)) { report("a picture ends too early"); return false; }
        info.width = old.width;
        info.height = old.height;
        info.planes = old.planes;
        info.bits = old.bits;
    } else if (info.bytes == Info::kUsual || info.bytes == Info::kFourth || info.bytes == Info::kFifth) {
        if (!read_all(file, &info.width, info.bytes - 4)) { report("a picture ends too early"); return false; }
    } else { report("a picture has an unknown kind of bitmap file"); return false; }

    const uint32_t bits = info.bits, color_bytes = info.bytes == Info::kOldest ? 3 : 4;
    color_count_ = 0;
    bool good = true;
    if (bits <= 8) good = read_colors(file, info, (head.pixels_at - info.bytes - uint32_t(sizeof head)) / color_bytes);
    if (good && (info.planes != 1 || (bits != 1 && bits != 4 && bits != 8 && bits != 16 && bits != 24 && bits != 32))) {
        report("a picture has {} bits for each pixel in {} planes", bits, info.planes);
        good = false;
    }
    const int32_t height = std::abs(info.height);
    if (!good || info.width < 1 || height < 1) { release(colors_); return false; }

    uint32_t red = 0xff0000, green = 0xff00, blue = 0xff, alpha = 0;
    if (bits == 16) { red = 0x7c00; green = 0x3e0; blue = 0x1f; }
    uint32_t pitch = row_bytes(uint32_t(info.width), bits);
    if (info.image_bytes) pitch = info.image_bytes / uint32_t(height);
    if (bits >= 16) {
        if (info.compression == Info::kWithMasks) {
            uint32_t masks[3];
            if (!read_all(file, masks, sizeof masks)) { report("a picture ends too early"); return false; }
            red = masks[0]; green = masks[1]; blue = masks[2];
        }
        if (info.colors_used && seek_file(file, int32_t(info.colors_used * 4), kFromHere) == -1) return false; // colours for old screens
    }
    if (info.bytes > Info::kUsual) { red = info.red; green = info.green; blue = info.blue; alpha = info.alpha; }
    if (uint64_t(pitch) * 8 < uint64_t(info.width) * bits) { report("the rows of a picture are too short"); release(colors_); return false; }

    if (bits <= 8) {
        good = resize(uint32_t(info.width) * 4, info.width, height) && read_indexed(file, bits, pitch, info.height > 0);
        release(colors_);
        return good;
    }
    bits_ = bits == 16 ? uint32_t(std::bit_width(red | green | blue | alpha)) : bits;
    upside_down_ = info.height > 0;
    if (red <= blue || alpha || (bits_ != 15 && bits_ != 16 && bits_ != 24 && bits_ != 32)) { report("a picture has an unknown order of colours"); return false; }
    if (resize(pitch, info.width, height) && read_all(file, guest::ptr(pixels_), pitch * uint32_t(height))) return true;
    release(pixels_);
    report("the pixels of a picture cannot be read");
    return false;
}
bool PictureFile::read_colors(addr file, const Info& info, uint32_t count) {
    if (int32_t(count) < 1 || count > 0x10000) { report("a picture has no table of colours"); return false; }
    colors_ = allocate(count * 4);
    if (!colors_) return false;
    color_count_ = count;
    if (info.bytes != Info::kOldest) return read_all(file, guest::ptr(colors_), count * 4);
    for (uint32_t i = 0; i < count; ++i) {
        guest::ref<uint32_t>(colors_ + i * 4) = 0;
        if (!read_all(file, guest::ptr(colors_ + i * 4), 3)) return false;
    }
    return true;
}
bool PictureFile::read_indexed(addr file, uint32_t bits, uint32_t pitch, bool upside_down) {
    const Block rows(pitch * uint32_t(height_));
    if (!rows.at || !read_all(file, guest::ptr(rows.at), pitch * uint32_t(height_))) { report("the pixels of a picture cannot be read"); return false; }
    const auto* const colors = guest::ptr<const uint32_t>(colors_);
    auto* to = guest::ptr<uint32_t>(pixels_);
    for (int32_t y = 0; y < height_; ++y) {
        const uint8_t* const row = guest::ptr<const uint8_t>(rows.at) + size_t(pitch) * size_t(upside_down ? height_ - 1 - y : y);
        for (uint32_t x = 0; x < uint32_t(width_); ++x) {
            const uint32_t i = index_at(row, x, bits);
            *to++ = i < color_count_ ? colors[i] : 0;
        }
    }
    bits_ = 32;
    upside_down_ = false;
    return true;
}
Graphic* PictureFile::graphic() const {
    if (!pixels_) return nullptr;
    Graphic* const g = make_graphic(width_, height_);
    if (!g) return nullptr;
    const Block lock(0x90);                       // the original used its own function to reach the pixels
    for (int32_t y = 0; y < height_; ++y) {
        const uint8_t* const from = guest::ptr<const uint8_t>(pixels_) + size_t(pitch_) * size_t(upside_down_ ? height_ - 1 - y : y);
        const auto true_color = [](uint32_t v) { return get_color(v >> 16, v >> 8, v); };
        switch (bits_) {
        case 15: convert_row<uint16_t>(from, 2, g->row(y), width_, [](uint32_t v) { return (v & 0x7fe0) << 1 | (v & 0x1f); }); break;
        case 16: std::memcpy(g->row(y), from, size_t(width_) * 2); break;
        case 24: convert_row<uint32_t>(from, 3, g->row(y), width_, true_color); break;
        default: convert_row<uint32_t>(from, 4, g->row(y), width_, true_color);
        }
    }
    return g;
}
} // namespace hgn::platform
