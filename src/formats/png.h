#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace hgn::formats {
struct Image { int width = 0, height = 0; std::vector<uint32_t> rgba; }; // little-endian RGBA8
// Writes 8-bit RGBA. Empty images are rejected, PNG cannot hold them.
bool write_png(const std::filesystem::path&, const Image&, std::string& error);
} // namespace hgn::formats
