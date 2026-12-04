// Minimal PNG writer (stored deflate blocks, no compression). Used to show
// reference rasters in the browser and to dump tiles while debugging.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace tc {

std::string encode_png_rgb(int w, int h, const std::vector<uint8_t>& rgb);

}  // namespace tc
