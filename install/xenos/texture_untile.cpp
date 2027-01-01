#include "install/xenos/texture_untile.h"

#include <algorithm>
#include <cstring>
#include <vector>

#include "install/xenos/byte_swap.h"
#include "install/xenos/xg_layout.h"

namespace detip::install::xenos {

namespace {

uint32_t AlignUp(uint32_t value, uint32_t alignment) { return (value + alignment - 1) / alignment * alignment; }

uint8_t Unorm(uint32_t value, uint32_t bits) {
  const uint32_t max = (1u << bits) - 1;
  return uint8_t((value * 255 + max / 2) / max);
}

void DecodeDxt3a(const uint8_t* block, uint8_t* dst, size_t dst_row) {
  for (uint32_t y = 0; y < 4; ++y) {
    const uint32_t row = uint32_t(block[y * 2]) | uint32_t(block[y * 2 + 1]) << 8;
    for (uint32_t x = 0; x < 4; ++x) {
      dst[y * dst_row + x] = uint8_t(((row >> (x * 4)) & 0xF) * 17);
    }
  }
}

void Expand(uint32_t guest_format, const uint8_t* src, uint8_t* dst) {
  uint32_t v = 0;
  std::memcpy(&v, src, guest_format == format::kTex_5_6_5 || guest_format == format::kTex_6_5_5 || guest_format == format::kTex_1_5_5_5 || guest_format == format::kTex_4_4_4_4 ? 2 : 4);
  auto put = [&](uint32_t r, uint32_t rb, uint32_t g, uint32_t gb, uint32_t b, uint32_t bb, uint32_t a, uint32_t ab) {
    dst[0] = Unorm(r, rb);
    dst[1] = Unorm(g, gb);
    dst[2] = Unorm(b, bb);
    dst[3] = ab ? Unorm(a, ab) : 255;
  };
  switch (guest_format) {
    case format::kTex_5_6_5: put(v & 31, 5, (v >> 5) & 63, 6, (v >> 11) & 31, 5, 0, 0); break;
    case format::kTex_6_5_5: put(v & 63, 6, (v >> 6) & 31, 5, (v >> 11) & 31, 5, 0, 0); break;
    case format::kTex_1_5_5_5: put(v & 31, 5, (v >> 5) & 31, 5, (v >> 10) & 31, 5, v >> 15, 1); break;
    case format::kTex_4_4_4_4: put(v & 15, 4, (v >> 4) & 15, 4, (v >> 8) & 15, 4, (v >> 12) & 15, 4); break;
    case format::kTex_2_10_10_10:
    case format::kTex_2_10_10_10_AS_16_16_16_16:
      put(v & 1023, 10, (v >> 10) & 1023, 10, (v >> 20) & 1023, 10, v >> 30, 2);
      break;
    case format::kTex_10_11_11:
    case format::kTex_10_11_11_AS_16_16_16_16:
      put(v & 2047, 11, (v >> 11) & 2047, 11, v >> 22, 10, 0, 0);
      break;
    case format::kTex_11_11_10:
    case format::kTex_11_11_10_AS_16_16_16_16:
      put(v & 1023, 10, (v >> 10) & 2047, 11, v >> 21, 11, 0, 0);
      break;
    case format::kTex_24_8:
    case format::kTex_24_8_FLOAT: {
      const float depth = float(v >> 8) / float(0xFFFFFF);
      std::memcpy(dst, &depth, 4);
      break;
    }
    default: std::memset(dst, 0, 4); break;
  }
}

void ExpandYuv422(uint32_t guest_format, const uint8_t* pair, uint32_t odd, uint8_t* dst) {
  const bool yuy2 = guest_format == format::kTex_Cr_Y1_Cb_Y0_REP;
  dst[0] = pair[yuy2 ? 1 : 0];
  dst[1] = pair[yuy2 ? odd * 2 : 1 + odd * 2];
  dst[2] = pair[yuy2 ? 3 : 2];
  dst[3] = 255;
}

HostFormat Signed(HostFormat host, uint32_t sign) {
  bool is_signed = false;
  for (uint32_t i = 0; i < 4; ++i) is_signed |= ((sign >> (i * 2)) & 3) == 1;
  if (!is_signed) return host;
  using F = HostFormat;
  switch (host) {
    case F::kR8_UNORM: return F::kR8_SNORM;
    case F::kRG8_UNORM: return F::kRG8_SNORM;
    case F::kRGBA8_UNORM: return F::kRGBA8_SNORM;
    case F::kR16_UNORM: return F::kR16_SNORM;
    case F::kRG16_UNORM: return F::kRG16_SNORM;
    case F::kRGBA16_UNORM: return F::kRGBA16_SNORM;
    case F::kBC4_UNORM: return F::kBC4_SNORM;
    case F::kBC5_UNORM: return F::kBC5_SNORM;
    default: return host;
  }
}

}  // namespace

LevelConversion::LevelConversion(const TextureFetch& f) : layout(format::Texture(f.format)) {
  out_bpp = layout.decode_dxt3a ? 1 : layout.expand_to_rgba8 ? 4 : layout.block_bytes;
  out_bw = layout.decode_dxt3a ? 1 : layout.block_width;
  decoded_edge = layout.decode_dxt3a ? layout.block_width : 1;
}

uint32_t Log2Bytes(uint32_t bytes) {
  uint32_t log = 0;
  while ((1u << log) < bytes) ++log;
  return log;
}

BaseLevel BaseLayout(const TextureFetch& f, const format::TextureLayout& layout) {
  const uint32_t bw = layout.block_width;
  BaseLevel level;
  level.blocks_w = (f.width + bw - 1) / bw;
  level.blocks_h = (f.height + bw - 1) / bw;
  level.layers = f.dimension == xg::kDimensionCube || f.dimension == xg::kDimension3D ? f.depth : 1;
  const bool in_tail = xg::BaseInMipTail(f.width, f.height, f.packed_mips);
  const uint32_t laid_w = in_tail ? 1u << xg::CeilLog2(f.width) : f.width;
  const uint32_t laid_h = in_tail ? 1u << xg::CeilLog2(f.height) : f.height;
  const uint32_t width = std::max((f.pitch + bw - 1) / bw, (laid_w + bw - 1) / bw);
  const xg::AlignedLevel aligned = xg::AlignTextureDimensions(width, (laid_h + bw - 1) / bw, level.layers, layout.block_bytes, f.dimension, f.tiled);
  level.pitch = aligned.width;
  level.rows = aligned.height;
  level.layer_stride = aligned.layer_bytes;
  level.bytes = aligned.total_bytes;
  if (in_tail) {
    const xg::TailCoords tail = xg::MipTailCoords(0, f.width, f.height, f.depth, bw, bw);
    level.base_x = tail.x;
    level.base_y = tail.y;
  }
  return level;
}

bool PlanLevel(const TextureFetch& f, const LevelConversion& c, const BaseLevel& guest, uint32_t width, uint32_t height, uint32_t row_alignment, uint32_t layer_alignment, ConvertedLevel* level) {
  if (c.layout.host == HostFormat::kUnknown) {
    return false;
  }
  uint32_t row_pitch = AlignUp(guest.blocks_w * c.decoded_edge * c.out_bpp, row_alignment);
  while (row_pitch % c.out_bpp != 0) {
    row_pitch += row_alignment;
  }
  const uint32_t rows = guest.blocks_h * c.decoded_edge;
  const uint32_t bw = c.layout.block_width;
  *level = {};
  level->format = Signed(c.layout.host, f.sign);
  level->width = c.out_bw > 1 ? guest.blocks_w * bw : width;
  level->height = c.out_bw > 1 ? guest.blocks_h * bw : height;
  level->depth = f.dimension == 2 ? f.depth : 1;
  level->layers = guest.layers;
  level->row_pitch = row_pitch;
  level->row_texels = row_pitch / c.out_bpp * c.out_bw;
  level->rows = rows;
  level->layer_pitch = f.dimension == 2 ? uint64_t(row_pitch) * rows : AlignUp(row_pitch * rows, layer_alignment);
  return true;
}

uint32_t LevelRows(const BaseLevel& guest) { return guest.layers * guest.blocks_h; }

void ConvertLevelRows(const TextureFetch& f, const LevelConversion& c, const BaseLevel& base, const ConvertedLevel& level, const uint8_t* src, uint8_t* dst, uint32_t first, uint32_t end) {
  const format::TextureLayout& layout = c.layout;
  const bool volume = f.dimension == 2;
  const uint32_t bw = layout.block_width;
  const uint32_t bpp = layout.block_bytes;
  const uint32_t log_bpp = Log2Bytes(bpp);
  const uint32_t blocks_w = base.blocks_w;
  const uint32_t blocks_h = base.blocks_h;
  const bool plain = !layout.decode_dxt3a && !layout.expand_to_rgba8 && !volume;
  const bool yuv422 = f.format == format::kTex_Cr_Y1_Cb_Y0_REP || f.format == format::kTex_Y1_Cr_Y0_Cb_REP;
  uint32_t run = f.tiled ? xg::TiledRun(bpp) : blocks_w;
  if (base.base_x % run != 0) {
    run = 1;
  }
  const uint32_t swap_unit = f.endian == 1 ? 2 : 4;
  const uint32_t swap = bpp >= swap_unit ? f.endian : 0;

  thread_local std::vector<uint8_t> gathered;
  if (plain && gathered.size() < size_t(blocks_w) * bpp) {
    gathered.resize(size_t(blocks_w) * bpp);
  }
  uint8_t block[16];
  for (uint32_t index = first; index < end; ++index) {
    const uint32_t layer = index / blocks_h;
    const uint32_t y = index % blocks_h;
    uint8_t* row = dst + layer * level.layer_pitch + size_t(y) * c.decoded_edge * level.row_pitch;
    if (plain) {
      const uint32_t sy = y + base.base_y;
      for (uint32_t x = 0; x < blocks_w; x += run) {
        const uint32_t sx = x + base.base_x;
        const size_t offset = size_t(layer) * base.layer_stride + (f.tiled ? size_t(xg::TiledOffset2D(sx, sy, base.pitch, log_bpp)) : (size_t(sy) * base.pitch + sx) * bpp);
        std::memcpy(gathered.data() + size_t(x) * bpp, src + offset, size_t(std::min(run, blocks_w - x)) * bpp);
      }
      CopySwapped(row, gathered.data(), blocks_w * bpp, swap);
      continue;
    }
    for (uint32_t x = 0; x < blocks_w; ++x) {
      const uint32_t sy = y + base.base_y;
      const uint32_t sx = yuv422 ? (x + base.base_x) & ~1u : x + base.base_x;
      const uint32_t read_bytes = yuv422 ? 4 : bpp;
      size_t offset;
      if (f.tiled && volume) {
        offset = xg::TiledOffset3D(sx, sy, layer, base.pitch, base.rows, log_bpp);
      } else if (f.tiled) {
        offset = size_t(layer) * base.layer_stride + xg::TiledOffset2D(sx, sy, base.pitch, log_bpp);
      } else {
        offset = size_t(layer) * base.layer_stride + (size_t(sy) * base.pitch + sx) * bpp;
      }
      std::memcpy(block, src + offset, read_bytes);
      CopySwapped(block, block, read_bytes, f.endian);
      if (layout.decode_dxt3a) {
        DecodeDxt3a(block, row + size_t(x) * bw, level.row_pitch);
      } else if (yuv422) {
        ExpandYuv422(f.format, block, (x + base.base_x) & 1, row + size_t(x) * 4);
      } else if (layout.expand_to_rgba8) {
        Expand(f.format, block, row + size_t(x) * 4);
      } else {
        std::memcpy(row + size_t(x) * bpp, block, bpp);
      }
    }
  }
}

}  // namespace detip::install::xenos
