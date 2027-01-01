#pragma once

// DDS files (docs/native_install.md 2.2): the legacy header (a FourCC or pixel masks) where one exists for the format
// and the texture is a single 2D texture or cube, the DX10 extension header otherwise. Data is in DDS order: array
// element, then cube face, then mip level, each level's rows of blocks packed with no padding.

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

namespace detip::install {

enum class DxgiFormat : uint32_t {
  kUnknown = 0,
  kR32G32B32A32_FLOAT = 2,
  kR32G32B32_FLOAT = 6,
  kR16G16B16A16_FLOAT = 10,
  kR16G16B16A16_UNORM = 11,
  kR32G32_FLOAT = 16,
  kR8G8B8A8_UNORM = 28,
  kR8G8B8A8_SNORM = 31,
  kR16G16_FLOAT = 34,
  kR16G16_UNORM = 35,
  kR32_FLOAT = 41,
  kR8G8_UNORM = 49,
  kR8G8_SNORM = 51,
  kR16_FLOAT = 54,
  kR16_UNORM = 56,
  kR8_UNORM = 61,
  kR8_SNORM = 63,
  kBC1_UNORM = 71,
  kBC2_UNORM = 74,
  kBC3_UNORM = 77,
  kBC4_UNORM = 80,
  kBC4_SNORM = 81,
  kBC5_UNORM = 83,
  kBC5_SNORM = 84,
  kB8G8R8A8_UNORM = 87,
  kB4G4R4A4_UNORM = 115,  // the font cache's strike pages: four 4 bit glyph cells a texel, as the console's glyph cache
};

std::string_view DxgiName(DxgiFormat format);
// Texels a block spans per edge, and its bytes; none for a format this doesn't know.
struct DxgiBlock {
  uint32_t edge = 1;
  uint32_t bytes = 0;
};
std::optional<DxgiBlock> BlockOf(DxgiFormat format);

struct DdsDescription {
  DxgiFormat format = DxgiFormat::kUnknown;
  uint32_t width = 0;
  uint32_t height = 0;
  uint32_t levels = 1;
  uint32_t elements = 1;  // array elements (a cube array: cubes)
  bool cube = false;
};

// Where each part of a DDS file sits.
class DdsLayout {
 public:
  explicit DdsLayout(const DdsDescription& description);

  bool Dx10() const { return dx10_; }
  uint64_t HeaderBytes() const { return dx10_ ? 148 : 128; }
  uint64_t FileBytes() const { return HeaderBytes() + element_bytes_ * description_.elements; }
  // The level's size in DDS terms: bytes per row of blocks, and rows of blocks.
  uint32_t RowBytes(uint32_t level) const;
  uint32_t Rows(uint32_t level) const;
  uint64_t LevelBytes(uint32_t level) const { return uint64_t(RowBytes(level)) * Rows(level); }
  // From the file's start to one element's face's level.
  uint64_t Offset(uint32_t element, uint32_t face, uint32_t level) const;
  uint32_t Faces() const { return description_.cube ? 6 : 1; }
  const DdsDescription& description() const { return description_; }

  // The header: "DDS ", DDS_HEADER, and DDS_HEADER_DXT10 when it takes one.
  std::vector<uint8_t> Header() const;

 private:
  DdsDescription description_;
  DxgiBlock block_;
  bool dx10_ = false;
  uint64_t face_bytes_ = 0;
  uint64_t element_bytes_ = 0;
};

// Reads a DDS header this writes back into a description; none for anything else.
std::optional<DdsDescription> ReadDdsHeader(std::span<const uint8_t> file);

}  // namespace detip::install
