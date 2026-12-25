#pragma once
// Tables that tell for each pixel of a picture how much of it is seen: 0 nothing, 255 all of it. Files have the ending ".a13".
#include "platform/heap.h"

namespace hgn::platform {
struct Alpha {
    static constexpr uint32_t kFirstVersion = 0x1030000, kLastVersion = 0x1070802;
    char signature[4];                            // the first six fields are as in a file, there with the high byte first
    uint32_t version, shares_at, bytes, width, height;
    Ptr<uint8_t> shares;
    uint32_t unused[5];
};
static_assert(sizeof(Alpha) == 0x30);

Alpha* load_alpha(const char* name);              // from the current archive or the folder for pictures
// From one of the bytes of each pixel. Format: 0 there is only this one, 1 the last of four, 2 the first of three, 3 the first of four.
// First row: 0 the lowest one, 2 the highest one.
Alpha* create_alpha(uint32_t width, uint32_t height, const uint8_t* bytes, int32_t pitch, uint32_t format, uint32_t first_row);
void destroy_alpha(Alpha*);
void get_alpha_size(const Alpha*, int32_t* width, int32_t* height);
bool extract_alpha(const Alpha*, uint8_t* bytes);
} // namespace hgn::platform
