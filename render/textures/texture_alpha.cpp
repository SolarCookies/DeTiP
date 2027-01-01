#include "render/textures/texture_alpha.h"

#include <algorithm>
#include <cstddef>

namespace detip::native::render {

namespace {

constexpr uint8_t kOpaque = 255;
constexpr size_t kBlockTexels = 16;

// A little endian number of up to eight bytes.
uint64_t Number(const uint8_t* bytes, size_t count) {
  uint64_t value = 0;
  for (size_t k = 0; k < count; ++k) {
    value |= uint64_t(bytes[k]) << (8 * k);
  }
  return value;
}

// Whether any of a block's sixteen texels has the index, each `bits` wide.
bool Uses(uint64_t indices, uint32_t bits, uint64_t index) {
  const uint64_t mask = (uint64_t{1} << bits) - 1;
  for (size_t texel = 0; texel < kBlockTexels; ++texel) {
    if ((indices >> (bits * texel) & mask) == index) {
      return true;
    }
  }
  return false;
}

// A block whose first colour is not the greater keeps its last index for a clear texel.
uint8_t LowestOfBc1(const uint8_t* block) {
  constexpr uint64_t kClear = 3;
  const bool four_colours = Number(block, 2) > Number(block + 2, 2);
  return !four_colours && Uses(Number(block + 4, 4), 2, kClear) ? 0 : kOpaque;
}

// Four bits a texel.
uint8_t LowestOfBc2(const uint8_t* block) {
  uint8_t lowest = 15;
  for (size_t k = 0; k < 8; ++k) {
    lowest = std::min({lowest, uint8_t(block[k] & 15), uint8_t(block[k] >> 4)});
  }
  return uint8_t(lowest * 17);
}

// Two ends and the steps between them; where the first is not the greater, an index of its own for 0 (and one for 255).
uint8_t LowestOfBc3(const uint8_t* block) {
  constexpr uint64_t kZero = 6;
  if (block[0] > block[1]) {
    return block[1];
  }
  return Uses(Number(block + 2, 6), 3, kZero) ? 0 : block[0];
}

template <size_t kBytes, typename Lowest>
uint8_t LowestOfBlocks(std::span<const uint8_t> data, Lowest lowest_of) {
  uint8_t lowest = kOpaque;
  for (size_t at = 0; at + kBytes <= data.size() && lowest != 0; at += kBytes) {
    lowest = std::min(lowest, lowest_of(data.data() + at));
  }
  return lowest;
}

}  // namespace

uint8_t LowestAlpha(std::span<const uint8_t> data, rhi::Format format) {
  switch (format) {
    case rhi::Format::kBC1: return LowestOfBlocks<8>(data, LowestOfBc1);
    case rhi::Format::kBC2: return LowestOfBlocks<16>(data, LowestOfBc2);
    case rhi::Format::kBC3: return LowestOfBlocks<16>(data, LowestOfBc3);
    case rhi::Format::kRGBA8:
    case rhi::Format::kBGRA8: return LowestOfBlocks<4>(data, [](const uint8_t* texel) { return texel[3]; });
    case rhi::Format::kR8:
    case rhi::Format::kRG8:
    case rhi::Format::kB5G6R5:
    case rhi::Format::kBC4:
    case rhi::Format::kBC5: return kOpaque;
    default: return 0;
  }
}

}  // namespace detip::native::render
