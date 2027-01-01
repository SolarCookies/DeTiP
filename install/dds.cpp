#include "install/dds.h"

#include <algorithm>
#include <cstring>

namespace detip::install {

namespace {

constexpr uint32_t kMagic = 0x20534444;  // "DDS "
constexpr uint32_t kHeaderSize = 124;
constexpr uint32_t kPixelFormatSize = 32;

// DDS_HEADER flags, caps and the pixel format's flags.
constexpr uint32_t kFlagCaps = 0x1, kFlagHeight = 0x2, kFlagWidth = 0x4, kFlagPitch = 0x8, kFlagPixelFormat = 0x1000, kFlagMipCount = 0x20000, kFlagLinearSize = 0x80000;
constexpr uint32_t kCapsComplex = 0x8, kCapsTexture = 0x1000, kCapsMipmap = 0x400000;
constexpr uint32_t kCaps2Cubemap = 0x200, kCaps2AllFaces = 0xFC00;
constexpr uint32_t kPixelAlpha = 0x1, kPixelFourCC = 0x4, kPixelRgb = 0x40;
constexpr uint32_t kDimensionTexture2D = 3;
constexpr uint32_t kMiscTextureCube = 0x4;

constexpr uint32_t FourCC(char a, char b, char c, char d) { return uint32_t(uint8_t(a)) | uint32_t(uint8_t(b)) << 8 | uint32_t(uint8_t(c)) << 16 | uint32_t(uint8_t(d)) << 24; }

// The legacy pixel format of a format that has one: its FourCC, or for B8G8R8A8 its masks.
struct LegacyFormat {
  uint32_t four_cc = 0;
  bool masks = false;
};

std::optional<LegacyFormat> Legacy(DxgiFormat format) {
  switch (format) {
    case DxgiFormat::kBC1_UNORM: return LegacyFormat{FourCC('D', 'X', 'T', '1')};
    case DxgiFormat::kBC2_UNORM: return LegacyFormat{FourCC('D', 'X', 'T', '3')};
    case DxgiFormat::kBC3_UNORM: return LegacyFormat{FourCC('D', 'X', 'T', '5')};
    case DxgiFormat::kB8G8R8A8_UNORM: return LegacyFormat{0, true};
    default: return std::nullopt;
  }
}

void Put32(std::vector<uint8_t>& bytes, size_t at, uint32_t value) { std::memcpy(bytes.data() + at, &value, 4); }
uint32_t Get32(std::span<const uint8_t> bytes, size_t at) {
  uint32_t value = 0;
  std::memcpy(&value, bytes.data() + at, 4);
  return value;
}

}  // namespace

std::string_view DxgiName(DxgiFormat format) {
  switch (format) {
    case DxgiFormat::kR32G32B32A32_FLOAT: return "R32G32B32A32_FLOAT";
    case DxgiFormat::kR32G32B32_FLOAT: return "R32G32B32_FLOAT";
    case DxgiFormat::kR16G16B16A16_FLOAT: return "R16G16B16A16_FLOAT";
    case DxgiFormat::kR16G16B16A16_UNORM: return "R16G16B16A16_UNORM";
    case DxgiFormat::kR32G32_FLOAT: return "R32G32_FLOAT";
    case DxgiFormat::kR8G8B8A8_UNORM: return "R8G8B8A8_UNORM";
    case DxgiFormat::kR8G8B8A8_SNORM: return "R8G8B8A8_SNORM";
    case DxgiFormat::kR16G16_FLOAT: return "R16G16_FLOAT";
    case DxgiFormat::kR16G16_UNORM: return "R16G16_UNORM";
    case DxgiFormat::kR32_FLOAT: return "R32_FLOAT";
    case DxgiFormat::kR8G8_UNORM: return "R8G8_UNORM";
    case DxgiFormat::kR8G8_SNORM: return "R8G8_SNORM";
    case DxgiFormat::kR16_FLOAT: return "R16_FLOAT";
    case DxgiFormat::kR16_UNORM: return "R16_UNORM";
    case DxgiFormat::kR8_UNORM: return "R8_UNORM";
    case DxgiFormat::kR8_SNORM: return "R8_SNORM";
    case DxgiFormat::kBC1_UNORM: return "BC1_UNORM";
    case DxgiFormat::kBC2_UNORM: return "BC2_UNORM";
    case DxgiFormat::kBC3_UNORM: return "BC3_UNORM";
    case DxgiFormat::kBC4_UNORM: return "BC4_UNORM";
    case DxgiFormat::kBC4_SNORM: return "BC4_SNORM";
    case DxgiFormat::kBC5_UNORM: return "BC5_UNORM";
    case DxgiFormat::kBC5_SNORM: return "BC5_SNORM";
    case DxgiFormat::kB8G8R8A8_UNORM: return "B8G8R8A8_UNORM";
    case DxgiFormat::kB4G4R4A4_UNORM: return "B4G4R4A4_UNORM";
    case DxgiFormat::kUnknown: break;
  }
  return "UNKNOWN";
}

std::optional<DxgiBlock> BlockOf(DxgiFormat format) {
  switch (format) {
    case DxgiFormat::kBC1_UNORM:
    case DxgiFormat::kBC4_UNORM:
    case DxgiFormat::kBC4_SNORM: return DxgiBlock{4, 8};
    case DxgiFormat::kBC2_UNORM:
    case DxgiFormat::kBC3_UNORM:
    case DxgiFormat::kBC5_UNORM:
    case DxgiFormat::kBC5_SNORM: return DxgiBlock{4, 16};
    case DxgiFormat::kR8_UNORM:
    case DxgiFormat::kR8_SNORM: return DxgiBlock{1, 1};
    case DxgiFormat::kR8G8_UNORM:
    case DxgiFormat::kR8G8_SNORM:
    case DxgiFormat::kR16_FLOAT:
    case DxgiFormat::kR16_UNORM:
    case DxgiFormat::kB4G4R4A4_UNORM: return DxgiBlock{1, 2};
    case DxgiFormat::kR8G8B8A8_UNORM:
    case DxgiFormat::kR8G8B8A8_SNORM:
    case DxgiFormat::kB8G8R8A8_UNORM:
    case DxgiFormat::kR16G16_FLOAT:
    case DxgiFormat::kR16G16_UNORM:
    case DxgiFormat::kR32_FLOAT: return DxgiBlock{1, 4};
    case DxgiFormat::kR16G16B16A16_FLOAT:
    case DxgiFormat::kR16G16B16A16_UNORM:
    case DxgiFormat::kR32G32_FLOAT: return DxgiBlock{1, 8};
    case DxgiFormat::kR32G32B32_FLOAT: return DxgiBlock{1, 12};
    case DxgiFormat::kR32G32B32A32_FLOAT: return DxgiBlock{1, 16};
    case DxgiFormat::kUnknown: break;
  }
  return std::nullopt;
}

DdsLayout::DdsLayout(const DdsDescription& description) : description_(description), block_(BlockOf(description.format).value_or(DxgiBlock{1, 4})) {
  dx10_ = !Legacy(description.format) || description.elements > 1;
  for (uint32_t level = 0; level < description.levels; ++level) face_bytes_ += LevelBytes(level);
  element_bytes_ = face_bytes_ * Faces();
}

uint32_t DdsLayout::RowBytes(uint32_t level) const {
  const uint32_t width = std::max(description_.width >> level, 1u);
  return (width + block_.edge - 1) / block_.edge * block_.bytes;
}

uint32_t DdsLayout::Rows(uint32_t level) const {
  const uint32_t height = std::max(description_.height >> level, 1u);
  return (height + block_.edge - 1) / block_.edge;
}

uint64_t DdsLayout::Offset(uint32_t element, uint32_t face, uint32_t level) const {
  uint64_t offset = HeaderBytes() + element * element_bytes_ + face * face_bytes_;
  for (uint32_t l = 0; l < level; ++l) offset += LevelBytes(l);
  return offset;
}

std::vector<uint8_t> DdsLayout::Header() const {
  std::vector<uint8_t> bytes(HeaderBytes(), 0);
  const bool compressed = block_.edge > 1;
  const bool mipped = description_.levels > 1;
  Put32(bytes, 0, kMagic);
  Put32(bytes, 4, kHeaderSize);
  Put32(bytes, 8, kFlagCaps | kFlagHeight | kFlagWidth | kFlagPixelFormat | (mipped ? kFlagMipCount : 0) | (compressed ? kFlagLinearSize : kFlagPitch));
  Put32(bytes, 12, description_.height);
  Put32(bytes, 16, description_.width);
  Put32(bytes, 20, compressed ? uint32_t(LevelBytes(0)) : RowBytes(0));
  Put32(bytes, 28, description_.levels);
  // The pixel format at 76.
  Put32(bytes, 76, kPixelFormatSize);
  const std::optional<LegacyFormat> legacy = Legacy(description_.format);
  if (dx10_) {
    Put32(bytes, 80, kPixelFourCC);
    Put32(bytes, 84, FourCC('D', 'X', '1', '0'));
  } else if (legacy->masks) {
    Put32(bytes, 80, kPixelRgb | kPixelAlpha);
    Put32(bytes, 88, 32);
    Put32(bytes, 92, 0x00FF0000);
    Put32(bytes, 96, 0x0000FF00);
    Put32(bytes, 100, 0x000000FF);
    Put32(bytes, 104, 0xFF000000);
  } else {
    Put32(bytes, 80, kPixelFourCC);
    Put32(bytes, 84, legacy->four_cc);
  }
  Put32(bytes, 108, kCapsTexture | (mipped || description_.cube || description_.elements > 1 ? kCapsComplex : 0) | (mipped ? kCapsMipmap : 0));
  Put32(bytes, 112, description_.cube ? kCaps2Cubemap | kCaps2AllFaces : 0);
  if (dx10_) {
    Put32(bytes, 128, uint32_t(description_.format));
    Put32(bytes, 132, kDimensionTexture2D);
    Put32(bytes, 136, description_.cube ? kMiscTextureCube : 0);
    Put32(bytes, 140, description_.elements);
  }
  return bytes;
}

std::optional<DdsDescription> ReadDdsHeader(std::span<const uint8_t> file) {
  if (file.size() < 128 || Get32(file, 0) != kMagic || Get32(file, 4) != kHeaderSize) return std::nullopt;
  DdsDescription description;
  description.height = Get32(file, 12);
  description.width = Get32(file, 16);
  description.levels = std::max(Get32(file, 28), 1u);
  description.cube = (Get32(file, 112) & kCaps2Cubemap) != 0;
  const uint32_t pixel_flags = Get32(file, 80);
  const uint32_t four_cc = Get32(file, 84);
  if ((pixel_flags & kPixelFourCC) && four_cc == FourCC('D', 'X', '1', '0')) {
    if (file.size() < 148) return std::nullopt;
    description.format = DxgiFormat(Get32(file, 128));
    description.cube = (Get32(file, 136) & kMiscTextureCube) != 0;
    description.elements = std::max(Get32(file, 140), 1u);
  } else if (pixel_flags & kPixelFourCC) {
    if (four_cc == FourCC('D', 'X', 'T', '1')) description.format = DxgiFormat::kBC1_UNORM;
    else if (four_cc == FourCC('D', 'X', 'T', '3')) description.format = DxgiFormat::kBC2_UNORM;
    else if (four_cc == FourCC('D', 'X', 'T', '5')) description.format = DxgiFormat::kBC3_UNORM;
    else return std::nullopt;
  } else if ((pixel_flags & kPixelRgb) && Get32(file, 88) == 32 && Get32(file, 92) == 0x00FF0000) {
    description.format = DxgiFormat::kB8G8R8A8_UNORM;
  } else {
    return std::nullopt;
  }
  return description;
}

}  // namespace detip::install
