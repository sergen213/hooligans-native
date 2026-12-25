#pragma once
// Reads a Windows bitmap file (".bmp") with 1, 4, 8, 16, 24 or 32 bits for each pixel, not compressed.
#include "platform/graphic.h"

namespace hgn::platform {
class PictureFile {
public:
    explicit PictureFile(const char* name);
    ~PictureFile();
    PictureFile(const PictureFile&) = delete;
    PictureFile& operator=(const PictureFile&) = delete;

    bool read(addr file);                         // from its current position
    Graphic* graphic() const;                     // a new one with the picture

private:
    struct Info;
    bool read_colors(addr file, const Info&, uint32_t count);
    bool read_indexed(addr file, uint32_t bits, uint32_t pitch, bool upside_down);
    bool resize(uint32_t pitch, int32_t width, int32_t height);

    // The game sorts some of its lists by address. So the heap has to go through the same steps as with the original, which has an object
    // with a copy of the name here.
    addr object_, title_;
    addr pixels_ = 0, colors_ = 0;
    uint32_t color_count_ = 0;
    uint32_t bits_ = 0, pitch_ = 0;               // bits: 15, 16, 24 or 32
    int32_t width_ = 0, height_ = 0;
    bool upside_down_ = false;                    // the first row in memory is the lowest one
};
} // namespace hgn::platform
