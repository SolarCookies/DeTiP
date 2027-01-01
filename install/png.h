#pragma once

// PNG files for the textures' viewer copies (docs/native_install.md 2.2, PNG copies): 8 bit grey, RGB or RGBA images,
// not interlaced. The writer picks each row's filter by the smallest sum of its bytes as signed values (the usual
// heuristic) and deflates them with miniz; the reader takes back what the writer makes (and any other PNG of those
// colour types at 8 bits), for the checks.

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace detip::install {

// An image of 8 bit channels, rows top to bottom with no padding: 1 grey, 3 RGB or 4 RGBA.
struct PngImage {
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t channels = 4;
  std::vector<uint8_t> pixels;
};

// The PNG file of an image; empty for an image of no pixels or another channel count.
std::vector<uint8_t> EncodePng(const PngImage& image);

// The image of a PNG file; none, with `why`, for a file that is not a PNG this reads.
std::optional<PngImage> DecodePng(std::span<const uint8_t> file, std::string* why);

}  // namespace detip::install
