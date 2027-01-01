#pragma once

// Turning a Xenos texture level into host bytes: where a level's blocks sit in the guest's layout, and the conversion
// of a range of its rows (untiled, byte swapped, DXT3A and the packed formats decoded) from texels in host memory. It
// is the same untiling the game's texture cache runs, so the installed DDS holds exactly the blocks the game uploads.

#include <cstdint>

#include "install/xenos/formats.h"
#include "install/xenos/texture_fetch.h"

namespace detip::install::xenos {

// A level as the guest lays it out, in blocks.
struct BaseLevel {
  uint32_t blocks_w = 0, blocks_h = 0;
  uint32_t pitch = 0;  // blocks from one row to the next
  uint32_t rows = 0;   // rows of blocks a layer takes (aligned)
  uint32_t layers = 1;
  uint64_t layer_stride = 0;
  uint64_t bytes = 0;  // the whole level in guest memory
  uint32_t base_x = 0, base_y = 0;  // where the level starts when it sits in the packed mip tail
};
BaseLevel BaseLayout(const TextureFetch& fetch, const format::TextureLayout& layout);

// A level once converted: rows of host blocks, layer after layer (cube faces, or volume slices).
struct ConvertedLevel {
  HostFormat format = HostFormat::kUnknown;  // the host format, sign applied
  uint32_t width = 0, height = 0;  // texels
  uint32_t depth = 1;              // a volume's slices
  uint32_t layers = 1;             // cube faces or volume slices, each layer_pitch apart
  uint32_t row_pitch = 0;          // bytes from one row of blocks to the next
  uint32_t row_texels = 0;         // the row pitch in texels, for copies that take it so
  uint32_t rows = 0;               // rows of blocks in a layer
  uint64_t layer_pitch = 0;
  uint64_t bytes() const { return layer_pitch * layers; }
};

// How a fetch's blocks become host bytes: its layout, and what one guest block turns into.
struct LevelConversion {
  format::TextureLayout layout;
  uint32_t out_bpp = 0;       // host bytes per block (or per texel when decoded)
  uint32_t out_bw = 0;        // host block width
  uint32_t decoded_edge = 1;  // texels a decoded block spans per edge (DXT3A alpha is decoded to 4x4 texels)

  explicit LevelConversion(const TextureFetch& fetch);
};

// Plans the conversion of a level laid out as `guest`, `width` by `height` texels: false when the format has no host
// form. Rows are aligned to row_alignment bytes and layers to layer_alignment (a volume's slices are packed).
bool PlanLevel(const TextureFetch& fetch, const LevelConversion& conversion, const BaseLevel& guest, uint32_t width, uint32_t height, uint32_t row_alignment, uint32_t layer_alignment, ConvertedLevel* level);

// Rows of blocks over every layer of a level laid out as `guest`, the unit ConvertLevelRows works in.
uint32_t LevelRows(const BaseLevel& guest);

// Converts rows [first, end) of a level laid out as `guest` from `src` (the level's guest bytes, from its first byte)
// into `dst` (level.bytes() of it). Any thread; each call touches only its own rows of dst.
void ConvertLevelRows(const TextureFetch& fetch, const LevelConversion& conversion, const BaseLevel& guest, const ConvertedLevel& level, const uint8_t* src, uint8_t* dst, uint32_t first, uint32_t end);

// log2 of a power of two byte count, as the tiling functions take it.
uint32_t Log2Bytes(uint32_t bytes);

}  // namespace detip::install::xenos
