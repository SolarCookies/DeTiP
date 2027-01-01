#pragma once

// The Xbox 360's texture formats (a fetch constant's format field) and the host format each converts to: the layout of
// one guest block, and what it becomes once untiled and byte swapped (texture_untile.h).

#include <cstdint>

namespace detip::install::xenos {

// The host formats a texture converts to, before the sign bits are applied. textures.cpp turns each into its DXGI
// format for the DDS header.
enum class HostFormat : uint8_t {
  kUnknown,
  kR8_UNORM,
  kR8_SNORM,
  kRG8_UNORM,
  kRG8_SNORM,
  kRGBA8_UNORM,
  kRGBA8_SNORM,
  kR16_UNORM,
  kR16_SNORM,
  kRG16_UNORM,
  kRG16_SNORM,
  kRGBA16_UNORM,
  kRGBA16_SNORM,
  kR16_FLOAT,
  kRG16_FLOAT,
  kRGBA16_FLOAT,
  kR32_FLOAT,
  kRG32_FLOAT,
  kRGB32_FLOAT,
  kRGBA32_FLOAT,
  kBC1_UNORM,
  kBC2_UNORM,
  kBC3_UNORM,
  kBC4_UNORM,
  kBC4_SNORM,
  kBC5_UNORM,
  kBC5_SNORM,
};

namespace format {

enum TextureFormat : uint32_t {
  kTex_8 = 2,
  kTex_1_5_5_5 = 3,
  kTex_5_6_5 = 4,
  kTex_6_5_5 = 5,
  kTex_8_8_8_8 = 6,
  kTex_2_10_10_10 = 7,
  kTex_8_A = 8,
  kTex_8_B = 9,
  kTex_8_8 = 10,
  kTex_Cr_Y1_Cb_Y0_REP = 11,
  kTex_Y1_Cr_Y0_Cb_REP = 12,
  kTex_8_8_8_8_A = 14,
  kTex_4_4_4_4 = 15,
  kTex_10_11_11 = 16,
  kTex_11_11_10 = 17,
  kTex_DXT1 = 18,
  kTex_DXT2_3 = 19,
  kTex_DXT4_5 = 20,
  kTex_24_8 = 22,
  kTex_24_8_FLOAT = 23,
  kTex_16 = 24,
  kTex_16_16 = 25,
  kTex_16_16_16_16 = 26,
  kTex_16_FLOAT = 30,
  kTex_16_16_FLOAT = 31,
  kTex_16_16_16_16_FLOAT = 32,
  kTex_32 = 33,
  kTex_32_32 = 34,
  kTex_32_32_32_32 = 35,
  kTex_32_FLOAT = 36,
  kTex_32_32_FLOAT = 37,
  kTex_32_32_32_32_FLOAT = 38,
  kTex_DXN = 49,
  kTex_8_8_8_8_AS_16_16_16_16 = 50,
  kTex_DXT1_AS_16_16_16_16 = 51,
  kTex_DXT2_3_AS_16_16_16_16 = 52,
  kTex_DXT4_5_AS_16_16_16_16 = 53,
  kTex_2_10_10_10_AS_16_16_16_16 = 54,
  kTex_10_11_11_AS_16_16_16_16 = 55,
  kTex_11_11_10_AS_16_16_16_16 = 56,
  kTex_32_32_32_FLOAT = 57,
  kTex_DXT3A = 58,
  kTex_DXT5A = 59,
};

// One guest format's blocks: their width in texels and bytes, the host format they convert to, and whether they are
// decoded on the way (the packed formats widened to RGBA8, DXT3A's alpha to one byte per texel).
struct TextureLayout {
  uint32_t block_width = 1;
  uint32_t block_bytes = 0;
  HostFormat host = HostFormat::kUnknown;
  bool expand_to_rgba8 = false;
  bool decode_dxt3a = false;
};

inline TextureLayout Texture(uint32_t guest_format) {
  using F = HostFormat;
  switch (guest_format) {
    case kTex_8:
    case kTex_8_A:
    case kTex_8_B: return {1, 1, F::kR8_UNORM};
    case kTex_8_8: return {1, 2, F::kRG8_UNORM};
    case kTex_Cr_Y1_Cb_Y0_REP:
    case kTex_Y1_Cr_Y0_Cb_REP: return {1, 2, F::kRGBA8_UNORM, true};
    case kTex_1_5_5_5:
    case kTex_5_6_5:
    case kTex_6_5_5:
    case kTex_4_4_4_4: return {1, 2, F::kRGBA8_UNORM, true};
    case kTex_8_8_8_8:
    case kTex_8_8_8_8_A:
    case kTex_8_8_8_8_AS_16_16_16_16: return {1, 4, F::kRGBA8_UNORM};
    case kTex_2_10_10_10:
    case kTex_2_10_10_10_AS_16_16_16_16:
    case kTex_10_11_11:
    case kTex_11_11_10:
    case kTex_10_11_11_AS_16_16_16_16:
    case kTex_11_11_10_AS_16_16_16_16: return {1, 4, F::kRGBA8_UNORM, true};
    case kTex_DXT1:
    case kTex_DXT1_AS_16_16_16_16: return {4, 8, F::kBC1_UNORM};
    case kTex_DXT2_3:
    case kTex_DXT2_3_AS_16_16_16_16: return {4, 16, F::kBC2_UNORM};
    case kTex_DXT4_5:
    case kTex_DXT4_5_AS_16_16_16_16: return {4, 16, F::kBC3_UNORM};
    case kTex_DXN: return {4, 16, F::kBC5_UNORM};
    case kTex_DXT3A: return {4, 8, F::kR8_UNORM, false, true};
    case kTex_DXT5A: return {4, 8, F::kBC4_UNORM};
    case kTex_24_8:
    case kTex_24_8_FLOAT: return {1, 4, F::kR32_FLOAT, true};
    case kTex_16: return {1, 2, F::kR16_UNORM};
    case kTex_16_16: return {1, 4, F::kRG16_UNORM};
    case kTex_16_16_16_16: return {1, 8, F::kRGBA16_UNORM};
    case kTex_16_FLOAT: return {1, 2, F::kR16_FLOAT};
    case kTex_16_16_FLOAT: return {1, 4, F::kRG16_FLOAT};
    case kTex_16_16_16_16_FLOAT: return {1, 8, F::kRGBA16_FLOAT};
    case kTex_32:
    case kTex_32_FLOAT: return {1, 4, F::kR32_FLOAT};
    case kTex_32_32:
    case kTex_32_32_FLOAT: return {1, 8, F::kRG32_FLOAT};
    case kTex_32_32_32_32:
    case kTex_32_32_32_32_FLOAT: return {1, 16, F::kRGBA32_FLOAT};
    case kTex_32_32_32_FLOAT: return {1, 12, F::kRGB32_FLOAT};
    default: return {};
  }
}

}  // namespace format

}  // namespace detip::install::xenos
