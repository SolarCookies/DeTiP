#include "install/xenos_texture.h"

#include <algorithm>
#include <array>

#include "install/xenos/xg_layout.h"

namespace detip::install {

namespace {

namespace xg = xenos::xg;

constexpr size_t kDbTextureBytes = 28;

// dbTextureFormatLookupTable (0x82BF4F38), as the retail executable holds it: index 0 is no format.
constexpr std::array<uint32_t, 16> kFormatWords = {0xFFFFFFFF, 0x1A200152, 0x1A200153, 0x1A200154, 0x18280186, 0x28280186, 0x18280086, 0x28280086, 0x28000102, 0x0800014A, 0x28280144, 0x1828014F, 0x1A200171, 0x1A20017A, 0x2D20014A, 0x1A20000B};

uint32_t BigU32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
uint16_t BigU16(const uint8_t* p) { return uint16_t((p[0] << 8) | p[1]); }

uint32_t Pow2(uint32_t value) { return 1u << xg::CeilLog2(value); }

}  // namespace

std::optional<DbTexture> DbTexture::Parse(std::span<const uint8_t> data, std::string* why) {
  if (data.size() < kDbTextureBytes) {
    *why = "its .data section is too small for a dbTexture";
    return std::nullopt;
  }
  const uint8_t* p = data.data();
  DbTexture texture;
  texture.format_index = BigU32(p);
  texture.width = BigU16(p + 8);
  texture.height = BigU16(p + 10);
  if (p[12] > 2) {
    *why = "its type is " + std::to_string(p[12]) + ", which no dbTexture has";
    return std::nullopt;
  }
  texture.type = TextureType(p[12]);
  texture.flags = p[13];
  texture.levels = std::max<uint8_t>(p[15], 1);
  texture.fps = p[16];
  texture.frames = std::max<uint8_t>(p[17], 1);
  texture.texels = BigU32(p + 20);
  texture.frame_bytes = BigU32(p + 24);
  if (texture.width == 0 || texture.height == 0) {
    *why = "its size is 0";
    return std::nullopt;
  }
  return texture;
}

std::optional<uint32_t> FormatWord(uint32_t format_index) {
  if (format_index == 0 || format_index >= kFormatWords.size()) return std::nullopt;
  return kFormatWords[format_index];
}

xenos::TextureFetch FetchOf(const DbTexture& texture, uint32_t word) {
  xenos::TextureFetch fetch;
  fetch.format = word & 0x3F;
  fetch.endian = (word >> 6) & 3;
  fetch.tiled = ((word >> 8) & 1) != 0;
  fetch.sign = (word >> 9) & 0xFF;
  fetch.swizzle = (word >> 18) & 0xFFF;
  fetch.width = texture.width;
  fetch.height = texture.height;
  // The small levels share a tail only where there are mips: a texture of one level has its base at the start of its
  // storage however small it is (the models' 256 by 2 velvet ramps, the weather's 32 by 2 linear colour tables, which
  // the game reads there itself, weatherExtractLightColours, 0x822A5AE8).
  fetch.packed_mips = fetch.tiled && texture.levels > 1;
  fetch.pitch = 0;
  if (texture.type == TextureType::kCube) {
    fetch.dimension = xg::kDimensionCube;
    fetch.depth = 6;
  } else {
    // An array is a 2D texture with its slices stacked, which is how Xenos stores a stacked texture's.
    fetch.dimension = xg::kDimension2D;
    fetch.depth = texture.Layers();
  }
  fetch.max_mip = texture.levels - 1;
  return fetch;
}

GuestChain LayOutChain(const xenos::TextureFetch& f, const xenos::format::TextureLayout& layout, uint32_t levels) {
  const uint32_t bw = layout.block_width;
  const uint32_t layers = f.depth;
  // The level whose storage holds the mip tail: the first whose shorter side is 16 texels or less (MipTailCoords' base).
  const uint32_t log2_short = std::min(xg::CeilLog2(f.width), xg::CeilLog2(f.height));
  const uint32_t tail = f.packed_mips ? (log2_short > 4 ? log2_short - 4 : 0) : UINT32_MAX;
  const uint32_t width_pow2 = Pow2(f.width);
  const uint32_t height_pow2 = Pow2(f.height);

  // The storage of level s: the base at its own size (a power of two once it is the tail), later levels at the base's
  // power of two size halved s times. Each layer of it 4 KB aligned.
  auto storage = [&](uint32_t s) {
    uint32_t width = 0;
    uint32_t height = 0;
    if (s == 0) {
      width = tail == 0 ? width_pow2 : f.width;
      height = tail == 0 ? height_pow2 : f.height;
    } else {
      width = std::max(width_pow2 >> s, 1u);
      height = std::max(height_pow2 >> s, 1u);
    }
    // The base's rows are at least the fetch's pitch apart; the mips have no pitch of their own.
    const uint32_t pitch_blocks = s == 0 ? (f.pitch + bw - 1) / bw : 0;
    const uint32_t blocks_w = std::max(pitch_blocks, (width + bw - 1) / bw);
    return xg::AlignTextureDimensions(blocks_w, (height + bw - 1) / bw, layers, layout.block_bytes, xg::kDimension2D, f.tiled);
  };

  GuestChain chain;
  // Storage offsets: the base first, then levels 1 up to the tail's level, one after another.
  const uint32_t last_storage = std::min(levels - 1, tail);
  std::vector<uint64_t> offsets(last_storage + 1, 0);
  std::vector<xg::AlignedLevel> storages;
  uint64_t at = 0;
  for (uint32_t s = 0; s <= last_storage; ++s) {
    storages.push_back(storage(s));
    offsets[s] = at;
    at += storages.back().total_bytes;
  }
  chain.bytes = at;

  for (uint32_t l = 0; l < levels; ++l) {
    const uint32_t s = std::min(l, last_storage);
    GuestLevel level;
    level.width = std::max(f.width >> l, 1u);
    level.height = std::max(f.height >> l, 1u);
    level.storage_offset = offsets[s];
    xenos::BaseLevel& g = level.guest;
    g.blocks_w = (level.width + bw - 1) / bw;
    g.blocks_h = (level.height + bw - 1) / bw;
    g.layers = layers;
    g.pitch = storages[s].width;
    g.rows = storages[s].height;
    g.layer_stride = storages[s].layer_bytes;
    g.bytes = storages[s].total_bytes;
    if (l >= tail) {
      const xg::TailCoords coords = xg::MipTailCoords(l, f.width, f.height, 1, bw, bw);
      g.base_x = coords.x;
      g.base_y = coords.y;
    }
    chain.levels.push_back(level);
  }
  return chain;
}

}  // namespace detip::install
