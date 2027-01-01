#pragma once

// PNG files for the textures' viewer copies (docs/native_install.md 2.2, PNG copies): 8 bit grey, RGB or RGBA images,
// not interlaced. The writer picks each row's filter by the smallest sum of its bytes as signed values (the usual
// heuristic) and deflates them with miniz; the reader takes back what the writer makes (and any other PNG of those
// colour types at 8 bits), for the checks. A file can also carry chunks of the program's own, which the photos keep crates in
// (docs/native_photos.md).

#include <array>
#include <cstdint>
#include <functional>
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

// A chunk of the program's own beside the image. Other programs show the picture and skip a chunk whose type starts with a
// small letter.
struct PngChunk {
  std::array<char, 4> type{};
  std::vector<uint8_t> data;
};

// The PNG file of an image, with the chunks after its pixels; empty for an image of no pixels or another channel count.
std::vector<uint8_t> EncodePng(const PngImage& image, std::span<const PngChunk> chunks = {});

// The data of the first chunk of a type in a PNG file, a view into `file`; none when the file is no whole PNG, has no such
// chunk or holds it damaged. The image itself is not read.
std::optional<std::span<const uint8_t>> FindPngChunk(std::span<const uint8_t> file, const std::array<char, 4>& type);

// The same chunk of a file too big to read for it: `read` gives bytes of the file, false when it cannot, and a chunk of more
// than `most` bytes is not given.
using PngSource = std::function<bool(uint64_t at, std::span<uint8_t> into)>;
std::optional<std::vector<uint8_t>> ReadPngChunk(const PngSource& read, uint64_t size, const std::array<char, 4>& type, uint32_t most);

// The PNG file with the chunk in place of the one of its type, or before its end when it has none. Empty when the file is no
// whole PNG.
std::vector<uint8_t> WithPngChunk(std::span<const uint8_t> file, const PngChunk& chunk);

// The image of a PNG file; none, with `why`, for a file that is not a PNG this reads or is of more than 2^26 pixels. Safe on
// files from anyone.
std::optional<PngImage> DecodePng(std::span<const uint8_t> file, std::string* why);

}  // namespace detip::install
