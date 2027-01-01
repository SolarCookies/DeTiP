#pragma once

// The XG texture layout of Xenos: how a level's dimensions are aligned in memory, where the smallest levels sit inside
// the packed mip tail, and the tiled address of a block.

#include <algorithm>
#include <bit>
#include <cstdint>

namespace detip::install::xenos::xg {

inline constexpr uint32_t kDimension1D = 0;
inline constexpr uint32_t kDimension2D = 1;
inline constexpr uint32_t kDimension3D = 2;
inline constexpr uint32_t kDimensionCube = 3;

inline uint32_t CeilLog2(uint32_t value) { return value > 1 ? 32 - uint32_t(std::countl_zero(value - 1)) : 0; }

inline uint32_t AlignUp(uint32_t value, uint32_t alignment) { return (value + alignment - 1) / alignment * alignment; }

struct AlignedLevel {
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t depth = 0;
  uint64_t slice_bytes = 0;
  uint64_t layer_bytes = 0;
  uint64_t total_bytes = 0;
};

inline AlignedLevel AlignTextureDimensions(uint32_t width, uint32_t height, uint32_t depth, uint32_t block_bytes, uint32_t dimension, bool tiled) {
  uint32_t width_alignment = 32;
  if (!tiled && block_bytes && 256 / block_bytes >= 32) {
    width_alignment = 256 / block_bytes;
  }
  const uint32_t height_alignment = dimension == kDimension1D ? 1 : 32;
  const uint32_t depth_alignment = dimension == kDimension3D ? 4 : 1;
  AlignedLevel level;
  level.width = AlignUp(width, width_alignment);
  level.height = AlignUp(height, height_alignment);
  level.depth = AlignUp(depth, depth_alignment);
  level.slice_bytes = uint64_t(level.width) * block_bytes * level.height;
  if (dimension == kDimension3D) {
    level.layer_bytes = level.slice_bytes;
    level.total_bytes = AlignUp(uint32_t(level.slice_bytes * level.depth), 4096);
  } else {
    level.layer_bytes = AlignUp(uint32_t(level.slice_bytes), 4096);
    level.total_bytes = level.layer_bytes * level.depth;
  }
  return level;
}

inline bool BaseInMipTail(uint32_t width, uint32_t height, bool packed_mips) {
  return packed_mips && ((1u << CeilLog2(width)) <= 16 || (1u << CeilLog2(height)) <= 16);
}

struct TailCoords {
  uint32_t x = 0, y = 0, z = 0;
};

inline TailCoords MipTailCoords(uint32_t level, uint32_t width, uint32_t height, uint32_t depth, uint32_t block_width, uint32_t block_height) {
  const uint32_t log2_width = CeilLog2(width);
  const uint32_t log2_height = CeilLog2(height);
  const uint32_t tail_base = std::min(log2_width, log2_height) > 4 ? std::min(log2_width, log2_height) - 4 : 0;
  TailCoords coords;
  if (level < tail_base) {
    return coords;
  }
  const uint32_t tail_level = level - tail_base;
  const uint32_t tail_width = 1u << (log2_width - tail_base);
  const uint32_t tail_height = 1u << (log2_height - tail_base);
  const uint32_t log2_depth = depth > 1 && CeilLog2(depth) > tail_base ? CeilLog2(depth) - tail_base : 0;
  uint32_t texels[2] = {};
  const uint32_t along = tail_height < tail_width ? 1 : 0;
  if (tail_level < 3) {
    texels[along] = 16 >> tail_level;
  } else {
    const uint32_t across = along ^ 1;
    texels[across] = (across ? tail_height : tail_width) >> (tail_level - 2);
    if (texels[across] < 4) {
      coords.z = 4 * std::max<int32_t>(int32_t(log2_depth) - int32_t(tail_level), 1);
    }
  }
  coords.x = texels[0] / block_width;
  coords.y = texels[1] / block_height;
  return coords;
}

inline uint32_t TiledOffset2D(uint32_t x, uint32_t y, uint32_t width, uint32_t log_bpp) {
  const uint32_t shift = log_bpp + 6;
  const uint32_t macro = (((x >> 5) + (y >> 5) * (AlignUp(width, 32) >> 5)) << shift) & 0x1FFFFFFF;
  const uint32_t micro = (((x & 7) + ((y << 2) & 0x18)) << shift) >> 6;
  const uint32_t offset = 2 * (macro + (micro & ~15u)) + (micro & 15) + (((y >> 3) & 1) << shift) + ((y << 4) & 0x10);
  const uint32_t bank = ((((x >> 3) + ((y >> 2) & 2)) << 1) & 6) + ((y >> 4) & 1);
  return 8 * (4 * (8 * (((bank << 3) & 8) + ((offset >> 6) & 7)) + (bank & ~1u)) + (offset & ~0x1FFu)) + (offset & 0x3F);
}

inline uint32_t TiledOffset3D(uint32_t x, uint32_t y, uint32_t z, uint32_t width, uint32_t height, uint32_t log_bpp) {
  const uint32_t shift = log_bpp + 6;
  const uint32_t slab = z >> 2;
  const uint32_t macro_row = ((y >> 4) + slab * (AlignUp(height, 32) >> 4)) * (AlignUp(width, 32) >> 5);
  const uint32_t micro = (((x & 7) + ((y << 2) & 0x18)) << shift) >> 6;
  const uint32_t parity = ((y >> 3) + slab) & 1;
  const uint32_t offset = 2 * (((((x >> 5) + macro_row) << shift) << 1 & 0x1FFFFFFE) + (micro & ~15u)) + (micro & 15) + ((z & 3) << shift) + ((y << 4) & 0x10);
  const uint32_t bank = ((((x >> 3) + 2 * parity) << 1) & 6) + parity;
  return 8 * (4 * (8 * (((bank << 3) & 8) + ((offset >> 6) & 7)) + (bank & ~1u)) + (offset & ~0x1FFu)) + (offset & 0x3F);
}

// How many blocks of a tiled row lie one after another in memory.
inline uint32_t TiledRun(uint32_t block_bytes) {
  return 1u << ((block_bytes >> 4) - (block_bytes >> 2) + 3);
}

}  // namespace detip::install::xenos::xg
