#include "platform/alpha.h"
#include "platform/archive.h"
#include "platform/names.h"
#include "platform/report.h"
#include <bit>
#include <cstring>

namespace hgn::platform {
namespace {
constexpr char kSignature[4] = {'A', 'I', '1', '3'};
constexpr uint32_t kHeadBytes = 24;               // of a file

Alpha* read_alpha(addr file, int32_t start) {
    Alpha* const a = make<Alpha>();
    if (!a) return nullptr;
    const auto fail = [a](const char* why) -> Alpha* { report("LoadAlpha: {}", why); destroy_alpha(a); return nullptr; };
    if (!read_all(file, a, kHeadBytes) || std::memcmp(a->signature, kSignature, sizeof kSignature) != 0) return fail("this is no alpha file");
    for (uint32_t* v = &a->version; v <= &a->height; ++v) *v = std::byteswap(*v);
    if (a->version < Alpha::kFirstVersion || a->version > Alpha::kLastVersion) return fail("the file has an unknown version");
    if (a->shares_at < kHeadBytes || a->bytes != a->width * a->height) return fail("the file is damaged");
    const int32_t at = start + int32_t(a->shares_at);
    if (seek_file(file, at, kFromStart) != at) return fail("the file is too short");
    a->shares.value = allocate(a->bytes);
    if (!a->shares || !read_all(file, a->shares.get(), a->bytes)) return fail("the file is too short");
    return a;
}
} // namespace

Alpha* load_alpha(const char* name) {
    if (!name) { report("LoadAlpha: no name"); return nullptr; }
    const std::string file = with_ending(name, name, ".a13");
    if (!is_complete(name) && g_archive) {
        const addr archive = g_archive->file;
        const int32_t position = seek_file(archive, 0, kFromHere);
        int32_t at;
        uint32_t bytes;
        const addr f = lookup_compound(g_archive.get(), file.c_str(), &at, &bytes);
        Alpha* const a = f ? read_alpha(f, at) : nullptr;
        if (position != -1) seek_file(archive, position, kFromStart);
        if (f) return a;
    }
    const std::string path = in_folder(FolderType::Graphic, file.c_str());
    const addr f = open_file(path.c_str(), kRead, kExisting, 1);
    if (!f) { report("LoadAlpha: {} cannot be opened", path); return nullptr; }
    Alpha* const a = read_alpha(f, 0);
    close_file(f);
    return a;
}
Alpha* create_alpha(uint32_t width, uint32_t height, const uint8_t* bytes, int32_t pitch, uint32_t format, uint32_t first_row) {
    if (!bytes) return nullptr;
    Alpha* const a = make<Alpha>();
    if (!a) return nullptr;
    std::memcpy(a->signature, kSignature, sizeof kSignature);
    a->version = Alpha::kFirstVersion;
    a->shares_at = kHeadBytes;
    a->bytes = width * height;
    a->shares.value = allocate(a->bytes);
    if (!a->shares) { destroy_alpha(a); return nullptr; }
    a->width = width;
    a->height = height;
    if (first_row != 0 && first_row != 2) { report("CreateAlpha: unknown order of rows {}", first_row); destroy_alpha(a); return nullptr; }

    const uint32_t step = format == 2 ? 3 : format == 1 || format == 3 ? 4 : 1;
    if (format == 1) bytes += 3;
    uint8_t* to = a->shares.get();
    for (uint32_t y = 0; y < height; ++y) {
        const uint8_t* const row = bytes + ptrdiff_t(pitch) * ptrdiff_t(first_row == 0 ? height - 1 - y : y);
        for (uint32_t x = 0; x < width; ++x) *to++ = row[size_t(x) * step];
    }
    return a;
}
void destroy_alpha(Alpha* a) {
    if (!a) return;
    release(a->shares);
    addr block = guest::to_guest(a);
    release(block);
}
void get_alpha_size(const Alpha* a, int32_t* width, int32_t* height) {
    if (!a) report("GetAlphaSize: no alpha");
    *width = a ? int32_t(a->width) : 0;
    *height = a ? int32_t(a->height) : 0;
}
bool extract_alpha(const Alpha* a, uint8_t* bytes) {
    if (!a || !bytes || !a->bytes) { report("ExtractAlpha: no alpha or no place for it"); return false; }
    std::memcpy(bytes, a->shares.get(), a->bytes);
    return true;
}
} // namespace hgn::platform
