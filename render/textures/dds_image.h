#pragma once

// An installed DDS file in memory (docs/native_install.md 2.2): its header read, and where each element's face's level
// sits. Data is in DDS order: array element (a flipbook's frame, an array's slice), then cube face, then mip level, each
// level's rows of blocks packed with no padding. The block compressed data is the game's own blocks, so it uploads as
// it is.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "render/rhi/rhi.h"

namespace detip::native::render {

class DdsImage {
 public:
  // The file read whole and its header checked; nothing (with `error` set) when it is not a DDS this reads or is short.
  static std::optional<DdsImage> Read(const std::filesystem::path& file, std::string* error);
  static std::optional<DdsImage> Parse(std::vector<uint8_t> bytes, std::string* error);

  rhi::Format format() const { return format_; }
  // B8G8R8X8 is read as B8G8R8A8: its fourth byte means nothing and has to be made opaque when uploaded.
  bool opaque_alpha() const { return opaque_alpha_; }
  uint32_t width() const { return width_; }
  uint32_t height() const { return height_; }
  uint32_t levels() const { return levels_; }
  uint32_t elements() const { return elements_; }
  bool cube() const { return cube_; }
  uint32_t faces() const { return cube_ ? 6 : 1; }

  // Texels a block spans per edge (4 for block compressed formats, else 1).
  uint32_t block_edge() const { return block_edge_; }
  // A level's bytes per row of blocks, rows of blocks, and bytes.
  uint32_t RowBytes(uint32_t level) const;
  uint32_t Rows(uint32_t level) const;
  uint64_t LevelBytes(uint32_t level) const { return uint64_t(RowBytes(level)) * Rows(level); }
  // One element's face's level.
  std::span<const uint8_t> Level(uint32_t element, uint32_t face, uint32_t level) const;

 private:
  std::vector<uint8_t> bytes_;
  uint64_t header_bytes_ = 128;
  rhi::Format format_ = rhi::Format::kUnknown;
  bool opaque_alpha_ = false;
  uint32_t width_ = 0, height_ = 0;
  uint32_t levels_ = 1;
  uint32_t elements_ = 1;
  bool cube_ = false;
  uint32_t block_edge_ = 1;
  uint32_t block_bytes_ = 4;
  uint64_t face_bytes_ = 0;
};

// The interface's format of a DXGI format name as textures.csv writes it ("BC1_UNORM"), or kUnknown.
rhi::Format FormatFromDxgiName(std::string_view name);

}  // namespace detip::native::render
