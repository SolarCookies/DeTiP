#pragma once

// The parts of a guest texture's fetch constant the installer lays a texture out by: its format, byte order, tiling,
// size, dimension and sampling swizzle. FetchOf (xenos_texture.h) fills it the way the game's texture init would.

#include <cstdint>

namespace detip::install::xenos {

struct TextureFetch {
  uint32_t format = 0;
  uint32_t endian = 0;
  uint32_t width = 1, height = 1, depth = 1;
  uint32_t dimension = 1;
  bool tiled = false;
  bool packed_mips = false;
  uint32_t pitch = 0;
  uint32_t sign = 0;
  uint32_t swizzle = 0;
  uint32_t max_mip = 0;
};

}  // namespace detip::install::xenos
