#pragma once
// From GT4 Revisited: engine/gt3r/src/formats/png_reader.h and encode_png of png_writer.h. MIT, see ../LICENSE.

#include "hal/campaign/core/base.h"

#include <optional>
#include <utility>
#include <vector>

namespace camp::gt3r {

struct PngImage {
    u32 width = 0, height = 0;
    std::vector<u32> rgba;
};

// Throws FormatError on unsupported or corrupt files, or images wider or taller than max_dim.
PngImage decode_png(ByteSpan file, u32 max_dim = 8192);
// Also limit the pixel count before inflating or allocating the image.
PngImage decode_png(ByteSpan file, u32 max_dim, u64 max_pixels);
// The image size from the header, without decoding (nullopt when it is no PNG).
std::optional<std::pair<u32, u32>> png_size(ByteSpan file);
// RGBA8 pixels (memory order R,G,B,A) as a PNG file.
Bytes encode_png(u32 width, u32 height, const std::vector<u32>& rgba);

} // namespace camp::gt3r
