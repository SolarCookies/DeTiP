#include "install/texture_png.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <format>

#include "install/dds.h"

namespace detip::install {

namespace {

constexpr uint32_t kBlockEdge = 4;
constexpr uint32_t kBlockTexels = kBlockEdge * kBlockEdge;

// One decoded 4 x 4 block: RGBA, rows top to bottom.
using Block = std::array<uint8_t, kBlockTexels * 4>;

uint16_t Little16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
uint32_t Little32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint64_t Little48(const uint8_t* p) { return uint64_t(Little32(p)) | uint64_t(Little16(p + 4)) << 32; }

// A 5:6:5 colour widened to 8 bits a channel, the top bits repeated into the bottom ones.
std::array<uint8_t, 3> Expand565(uint16_t colour) {
  const uint32_t r = colour >> 11 & 31, g = colour >> 5 & 63, b = colour & 31;
  return {uint8_t(r << 3 | r >> 2), uint8_t(g << 2 | g >> 4), uint8_t(b << 3 | b >> 2)};
}

// A BC1 colour block (8 bytes) into the block's RGBA. In BC1 itself a first colour not above the second makes a three
// colour block whose fourth index is transparent black; BC2 and BC3 always read four colours (`always_four`).
void DecodeColourBlock(const uint8_t* src, bool always_four, Block& out) {
  const uint16_t c0 = Little16(src), c1 = Little16(src + 2);
  const std::array<uint8_t, 3> a = Expand565(c0), b = Expand565(c1);
  std::array<std::array<uint8_t, 4>, 4> palette;
  palette[0] = {a[0], a[1], a[2], 255};
  palette[1] = {b[0], b[1], b[2], 255};
  const bool four = always_four || c0 > c1;
  for (int c = 0; c < 3; ++c) {
    palette[2][c] = four ? uint8_t((2 * a[c] + b[c]) / 3) : uint8_t((a[c] + b[c]) / 2);
    palette[3][c] = four ? uint8_t((a[c] + 2 * b[c]) / 3) : 0;
  }
  palette[2][3] = 255;
  palette[3][3] = four ? 255 : 0;
  const uint32_t indices = Little32(src + 4);
  for (uint32_t t = 0; t < kBlockTexels; ++t) std::memcpy(&out[t * 4], palette[indices >> (2 * t) & 3].data(), 4);
}

// A BC4 block (8 bytes: two end points and sixteen 3 bit indices) into one channel of the block's RGBA.
void DecodeBc4Block(const uint8_t* src, uint32_t channel, Block& out) {
  const uint32_t a0 = src[0], a1 = src[1];
  std::array<uint8_t, 8> values = {uint8_t(a0), uint8_t(a1)};
  if (a0 > a1) {
    for (uint32_t i = 1; i < 7; ++i) values[i + 1] = uint8_t(((7 - i) * a0 + i * a1) / 7);
  } else {
    for (uint32_t i = 1; i < 5; ++i) values[i + 1] = uint8_t(((5 - i) * a0 + i * a1) / 5);
    values[6] = 0;
    values[7] = 255;
  }
  const uint64_t indices = Little48(src + 2);
  for (uint32_t t = 0; t < kBlockTexels; ++t) out[t * 4 + channel] = values[indices >> (3 * t) & 7];
}

// BC2's explicit alpha (8 bytes, 4 bits a texel) into the block's alpha.
void DecodeExplicitAlpha(const uint8_t* src, Block& out) {
  for (uint32_t t = 0; t < kBlockTexels; ++t) out[t * 4 + 3] = uint8_t((src[t / 2] >> (4 * (t & 1)) & 15) * 17);
}

// The normal's z from its x and y (each stored 0..255 for -1..1), as the game's shaders rebuild it, stored the same way.
uint8_t NormalZ(uint8_t x, uint8_t y) {
  const float nx = x / 255.0f * 2.0f - 1.0f, ny = y / 255.0f * 2.0f - 1.0f;
  const float z = std::sqrt(std::abs(1.0f - nx * nx - ny * ny));
  return uint8_t(std::lround(std::clamp(z * 0.5f + 0.5f, 0.0f, 1.0f) * 255.0f));
}

// The top level of a block compressed texture as RGBA, its blocks decoded by `decode` and cropped to the image.
template <typename Decode>
std::vector<uint8_t> DecodeBlocks(const uint8_t* level, uint32_t width, uint32_t height, uint32_t block_bytes, Decode decode) {
  std::vector<uint8_t> rgba(size_t(width) * height * 4);
  const uint32_t across = (width + kBlockEdge - 1) / kBlockEdge, down = (height + kBlockEdge - 1) / kBlockEdge;
  Block block;
  for (uint32_t by = 0; by < down; ++by) {
    for (uint32_t bx = 0; bx < across; ++bx) {
      block.fill(255);
      decode(level + (size_t(by) * across + bx) * block_bytes, block);
      for (uint32_t y = 0; y < kBlockEdge && by * kBlockEdge + y < height; ++y) {
        const uint32_t columns = std::min(kBlockEdge, width - bx * kBlockEdge);
        std::memcpy(&rgba[((size_t(by) * kBlockEdge + y) * width + bx * kBlockEdge) * 4], &block[y * kBlockEdge * 4], columns * 4);
      }
    }
  }
  return rgba;
}

// The image of an RGBA buffer: RGB when every alpha is 255.
PngImage RgbaImage(uint32_t width, uint32_t height, std::vector<uint8_t> rgba) {
  bool opaque = true;
  for (size_t i = 3; i < rgba.size() && opaque; i += 4) opaque = rgba[i] == 255;
  if (!opaque) return {width, height, 4, std::move(rgba)};
  std::vector<uint8_t> rgb(size_t(width) * height * 3);
  for (size_t t = 0; t < size_t(width) * height; ++t) std::memcpy(&rgb[t * 3], &rgba[t * 4], 3);
  return {width, height, 3, std::move(rgb)};
}

// The image of a level of whole texels, each its channels mapped to the image's by `texel`.
template <typename Texel>
PngImage TexelImage(const uint8_t* level, uint32_t width, uint32_t height, uint32_t texel_bytes, uint32_t channels, Texel texel) {
  PngImage image{width, height, channels, std::vector<uint8_t>(size_t(width) * height * channels)};
  for (size_t t = 0; t < size_t(width) * height; ++t) texel(level + t * texel_bytes, &image.pixels[t * channels]);
  return image;
}

}  // namespace

std::optional<PngImage> TexturePngImage(std::span<const uint8_t> dds, std::string* why) {
  const std::optional<DdsDescription> description = ReadDdsHeader(dds);
  if (!description) {
    *why = "not a DDS file the converter writes";
    return std::nullopt;
  }
  if (description->cube) {
    *why = "a cube map";
    return std::nullopt;
  }
  const DdsLayout layout(*description);
  const uint64_t offset = layout.Offset(0, 0, 0);
  if (layout.FileBytes() > dds.size()) {
    *why = std::format("the file holds {} bytes of the {} its header describes", dds.size(), layout.FileBytes());
    return std::nullopt;
  }
  const uint8_t* level = dds.data() + offset;
  const uint32_t w = description->width, h = description->height;
  switch (description->format) {
    case DxgiFormat::kBC1_UNORM:
      return RgbaImage(w, h, DecodeBlocks(level, w, h, 8, [](const uint8_t* src, Block& out) { DecodeColourBlock(src, false, out); }));
    case DxgiFormat::kBC2_UNORM:
      return RgbaImage(w, h, DecodeBlocks(level, w, h, 16, [](const uint8_t* src, Block& out) {
        DecodeColourBlock(src + 8, true, out);
        DecodeExplicitAlpha(src, out);
      }));
    case DxgiFormat::kBC3_UNORM:
      return RgbaImage(w, h, DecodeBlocks(level, w, h, 16, [](const uint8_t* src, Block& out) {
        DecodeColourBlock(src + 8, true, out);
        DecodeBc4Block(src, 3, out);
      }));
    case DxgiFormat::kBC5_UNORM: {
      std::vector<uint8_t> rgba = DecodeBlocks(level, w, h, 16, [](const uint8_t* src, Block& out) {
        DecodeBc4Block(src, 0, out);
        DecodeBc4Block(src + 8, 1, out);
      });
      for (size_t t = 0; t < size_t(w) * h; ++t) rgba[t * 4 + 2] = NormalZ(rgba[t * 4], rgba[t * 4 + 1]);
      return RgbaImage(w, h, std::move(rgba));
    }
    case DxgiFormat::kB8G8R8A8_UNORM:
      return RgbaImage(w, h, TexelImage(level, w, h, 4, 4, [](const uint8_t* src, uint8_t* dst) { dst[0] = src[2]; dst[1] = src[1]; dst[2] = src[0]; dst[3] = src[3]; }).pixels);
    case DxgiFormat::kR8G8B8A8_UNORM:
      return RgbaImage(w, h, std::vector<uint8_t>(level, level + size_t(w) * h * 4));
    case DxgiFormat::kR8G8_UNORM:
      return TexelImage(level, w, h, 2, 3, [](const uint8_t* src, uint8_t* dst) { dst[0] = src[0]; dst[1] = src[1]; dst[2] = 0; });
    case DxgiFormat::kR8_UNORM:
      return TexelImage(level, w, h, 1, 1, [](const uint8_t* src, uint8_t* dst) { dst[0] = src[0]; });
    default:
      *why = std::format("its format {} is not decoded", DxgiName(description->format));
      return std::nullopt;
  }
}

std::vector<uint8_t> TexturePng(std::span<const uint8_t> dds) {
  std::string why;
  const std::optional<PngImage> image = TexturePngImage(dds, &why);
  return image ? EncodePng(*image) : std::vector<uint8_t>();
}

std::string TexturePngFile(std::string_view dds_file) {
  const size_t dot = dds_file.rfind('.');
  const size_t slash = dds_file.rfind('/');
  const std::string_view stem = dot != std::string_view::npos && (slash == std::string_view::npos || dot > slash) ? dds_file.substr(0, dot) : dds_file;
  return std::string(stem) + ".png";
}

}  // namespace detip::install
