#include "render/textures/dds_image.h"

#include <algorithm>
#include <cstring>
#include <fstream>
#include <iterator>

namespace detip::native::render {

namespace {

constexpr uint32_t kMagic = 0x20534444;  // "DDS "
constexpr uint32_t kHeaderSize = 124;
constexpr uint32_t kCaps2Cubemap = 0x200;
constexpr uint32_t kPixelAlpha = 0x1, kPixelFourCC = 0x4, kPixelRgb = 0x40;
constexpr uint32_t kMiscTextureCube = 0x4;
constexpr uint32_t kDimensionTexture2D = 3;
constexpr uint32_t kDxgiB8G8R8X8 = 88;

constexpr uint32_t FourCC(char a, char b, char c, char d) { return uint32_t(uint8_t(a)) | uint32_t(uint8_t(b)) << 8 | uint32_t(uint8_t(c)) << 16 | uint32_t(uint8_t(d)) << 24; }

uint32_t Get32(const std::vector<uint8_t>& bytes, size_t at) {
  uint32_t value = 0;
  std::memcpy(&value, bytes.data() + at, 4);
  return value;
}

// The DXGI_FORMAT numbers the install writes, and the few more a DDS of ours may hold.
rhi::Format FormatFromDxgi(uint32_t dxgi) {
  switch (dxgi) {
    case 28: return rhi::Format::kRGBA8;
    case 49: return rhi::Format::kRG8;
    case 61: return rhi::Format::kR8;
    case 71: return rhi::Format::kBC1;
    case 74: return rhi::Format::kBC2;
    case 77: return rhi::Format::kBC3;
    case 80: return rhi::Format::kBC4;
    case 83: return rhi::Format::kBC5;
    case 85: return rhi::Format::kB5G6R5;
    case 87: return rhi::Format::kBGRA8;
    case 88: return rhi::Format::kBGRA8;  // B8G8R8X8: the alpha byte is forced opaque (DdsImage::opaque_alpha)
    case 115: return rhi::Format::kBGRA4;
    default: return rhi::Format::kUnknown;
  }
}

// Whether a legacy header's 32 bit BGR layout leaves its fourth byte unused (B8G8R8X8).
bool LegacyAlphaUnused(const std::vector<uint8_t>& bytes) {
  const uint32_t flags = Get32(bytes, 80);
  return (flags & kPixelRgb) && !((flags & kPixelAlpha) && Get32(bytes, 104) == 0xFF000000);
}

// A legacy header's pixel format: a FourCC, or masks of an uncompressed layout.
rhi::Format FormatFromLegacy(const std::vector<uint8_t>& bytes) {
  const uint32_t flags = Get32(bytes, 80);
  if (flags & kPixelFourCC) {
    switch (Get32(bytes, 84)) {
      case FourCC('D', 'X', 'T', '1'): return rhi::Format::kBC1;
      case FourCC('D', 'X', 'T', '2'):
      case FourCC('D', 'X', 'T', '3'): return rhi::Format::kBC2;
      case FourCC('D', 'X', 'T', '4'):
      case FourCC('D', 'X', 'T', '5'): return rhi::Format::kBC3;
      case FourCC('A', 'T', 'I', '2'): return rhi::Format::kBC5;
      default: return rhi::Format::kUnknown;
    }
  }
  const uint32_t bits = Get32(bytes, 88);
  const uint32_t red = Get32(bytes, 92), green = Get32(bytes, 96), blue = Get32(bytes, 100), alpha = Get32(bytes, 104);
  if ((flags & kPixelRgb) && bits == 32 && red == 0x00FF0000 && green == 0x0000FF00 && blue == 0x000000FF) {
    return rhi::Format::kBGRA8;
  }
  if ((flags & kPixelRgb) && bits == 32 && red == 0x000000FF && green == 0x0000FF00 && blue == 0x00FF0000 && alpha == 0xFF000000) {
    return rhi::Format::kRGBA8;
  }
  return rhi::Format::kUnknown;
}

}  // namespace

rhi::Format FormatFromDxgiName(std::string_view name) {
  struct Named {
    std::string_view name;
    rhi::Format format;
  };
  static constexpr Named kNames[] = {
      {"BC1_UNORM", rhi::Format::kBC1},       {"BC2_UNORM", rhi::Format::kBC2},     {"BC3_UNORM", rhi::Format::kBC3},
      {"BC4_UNORM", rhi::Format::kBC4},       {"BC5_UNORM", rhi::Format::kBC5},     {"B8G8R8A8_UNORM", rhi::Format::kBGRA8},
      {"B8G8R8X8_UNORM", rhi::Format::kBGRA8}, {"R8G8B8A8_UNORM", rhi::Format::kRGBA8}, {"R8_UNORM", rhi::Format::kR8},
      {"R8G8_UNORM", rhi::Format::kRG8},       {"B5G6R5_UNORM", rhi::Format::kB5G6R5}, {"B4G4R4A4_UNORM", rhi::Format::kBGRA4},
  };
  for (const Named& named : kNames) {
    if (named.name == name) {
      return named.format;
    }
  }
  return rhi::Format::kUnknown;
}

std::optional<DdsImage> DdsImage::Read(const std::filesystem::path& file, std::string* error) {
  std::ifstream stream(file, std::ios::binary);
  if (!stream) {
    *error = "cannot open " + file.string();
    return std::nullopt;
  }
  std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
  return Parse(std::move(bytes), error);
}

std::optional<DdsImage> DdsImage::Parse(std::vector<uint8_t> bytes, std::string* error) {
  if (bytes.size() < 128 || Get32(bytes, 0) != kMagic || Get32(bytes, 4) != kHeaderSize) {
    *error = "not a DDS file";
    return std::nullopt;
  }
  DdsImage image;
  image.height_ = Get32(bytes, 12);
  image.width_ = Get32(bytes, 16);
  image.levels_ = std::max(Get32(bytes, 28), 1u);
  image.cube_ = (Get32(bytes, 112) & kCaps2Cubemap) != 0;
  if ((Get32(bytes, 80) & kPixelFourCC) && Get32(bytes, 84) == FourCC('D', 'X', '1', '0')) {
    if (bytes.size() < 148) {
      *error = "short DX10 header";
      return std::nullopt;
    }
    if (Get32(bytes, 132) != kDimensionTexture2D) {
      *error = "not a 2D texture";
      return std::nullopt;
    }
    image.header_bytes_ = 148;
    image.format_ = FormatFromDxgi(Get32(bytes, 128));
    image.opaque_alpha_ = Get32(bytes, 128) == kDxgiB8G8R8X8;
    image.cube_ = (Get32(bytes, 136) & kMiscTextureCube) != 0;
    image.elements_ = std::max(Get32(bytes, 140), 1u);
  } else {
    image.format_ = FormatFromLegacy(bytes);
    image.opaque_alpha_ = image.format_ == rhi::Format::kBGRA8 && LegacyAlphaUnused(bytes);
  }
  if (image.format_ == rhi::Format::kUnknown || !image.width_ || !image.height_) {
    *error = "unknown pixel format";
    return std::nullopt;
  }
  const rhi::FormatInfo& info = rhi::InfoOf(image.format_);
  image.block_edge_ = info.block_edge;
  image.block_bytes_ = info.block_bytes;
  for (uint32_t level = 0; level < image.levels_; ++level) {
    image.face_bytes_ += image.LevelBytes(level);
  }
  const uint64_t expected = image.header_bytes_ + image.face_bytes_ * image.faces() * image.elements_;
  if (bytes.size() < expected) {
    *error = "the file holds " + std::to_string(bytes.size()) + " bytes, its header needs " + std::to_string(expected);
    return std::nullopt;
  }
  image.bytes_ = std::move(bytes);
  return image;
}

uint32_t DdsImage::RowBytes(uint32_t level) const {
  const uint32_t width = std::max(width_ >> level, 1u);
  return (width + block_edge_ - 1) / block_edge_ * block_bytes_;
}

uint32_t DdsImage::Rows(uint32_t level) const {
  const uint32_t height = std::max(height_ >> level, 1u);
  return (height + block_edge_ - 1) / block_edge_;
}

std::span<const uint8_t> DdsImage::Level(uint32_t element, uint32_t face, uint32_t level) const {
  uint64_t offset = header_bytes_ + (uint64_t(element) * faces() + face) * face_bytes_;
  for (uint32_t l = 0; l < level; ++l) {
    offset += LevelBytes(l);
  }
  return std::span<const uint8_t>(bytes_.data() + offset, size_t(LevelBytes(level)));
}

}  // namespace detip::native::render
