#pragma once

// A texture asset as the game ships it (docs/re/fx_assets.md 13): the 28 byte dbTexture in its .data section, its
// texels in its .gpu section laid out for Xenos, every frame `frame_bytes` after the last. This works out the fetch
// constant the game's init would give it (XGSetTextureHeader from the format table's word) and where every mip level
// of a frame sits: the base level, the levels after it each in their own aligned storage, and the smallest ones packed
// together into one level's storage (the mip tail).

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "install/xenos/formats.h"
#include "install/xenos/texture_fetch.h"
#include "install/xenos/texture_untile.h"

namespace detip::install {

enum class TextureType : uint8_t {
  k2D = 0,
  kCube = 1,
  kArray = 2,  // one texture whose slices are the frames
};

// dbTexture_s, as stored.
struct DbTexture {
  uint32_t format_index = 0;  // into the format table (dbTextureFormatLookupTable)
  uint16_t width = 0;
  uint16_t height = 0;
  TextureType type = TextureType::k2D;
  uint8_t flags = 0;          // 0x40: lives inside another allocation; bits 0 and 1 set by the game's tools, read by nothing
  uint8_t levels = 1;         // maxLOD, the level count given to XGSetTextureHeader
  uint8_t fps = 0;
  uint8_t frames = 1;
  uint32_t texels = 0;        // where the texels start in the .gpu section
  uint32_t frame_bytes = 0;   // from one frame's texels to the next

  static std::optional<DbTexture> Parse(std::span<const uint8_t> data, std::string* why);
  // Frames stored one after another (an array keeps its frames as the slices of one).
  uint32_t StoredFrames() const { return type == TextureType::kArray ? 1 : frames; }
  // Slices of each stored frame: a cube's faces, an array's frames.
  uint32_t Layers() const { return type == TextureType::kCube ? 6 : type == TextureType::kArray ? frames : 1; }
};

// The Direct3D format word of each format index (dbTextureFormatLookupTable, 0x82BF4F38); none for an index without one.
std::optional<uint32_t> FormatWord(uint32_t format_index);

// The fetch constant XGSetTextureHeader would make: format, endian, tiling, sign and swizzle from the word, the size
// and the dimension from the dbTexture, packed mips. Its base address is left 0: the texels come with the call.
xenos::TextureFetch FetchOf(const DbTexture& texture, uint32_t format_word);

// One mip level of a frame: its size in texels, its guest layout and where its storage starts in the frame.
struct GuestLevel {
  uint32_t width = 0;
  uint32_t height = 0;
  xenos::BaseLevel guest;
  uint64_t storage_offset = 0;
};

// Every level of a frame, and the bytes a frame's texels take (what frame_bytes should be).
struct GuestChain {
  std::vector<GuestLevel> levels;
  uint64_t bytes = 0;
};

GuestChain LayOutChain(const xenos::TextureFetch& fetch, const xenos::format::TextureLayout& layout, uint32_t levels);

}  // namespace detip::install
