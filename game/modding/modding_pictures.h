#pragma once

// The mods' Texture assets as pictures (docs/native_fabric.md, Textures): their texels for whoever reads them, and a texture
// of the game for whoever draws them.

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace detip::native::modding {

// A picture's texels: RGBA8, row after row, the top one first.
struct Picture {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> rgba;
};

// A picture's file (png or jpg) read and decoded; none with `why`. Any thread. Slow: a 4096 square one takes a fifth of a
// second.
std::optional<Picture> ReadPicture(const std::filesystem::path& file, std::string* why);
// A picture that is inside another file, whose bytes are given; `name` is what `why` calls it. One larger than kMostSide either
// way is refused.
inline constexpr int kMostSide = 16384;
std::optional<Picture> DecodePicture(std::span<const uint8_t> bytes, std::string_view name, std::string* why);
// The picture of a Texture asset ("MyMod/Icons/Glow").
std::optional<Picture> ReadPictureOf(std::string_view texture, std::string* why);

// The name of the game's texture asset with a Texture asset's picture ("aid_texture_mod_..."), which any code that opens a
// texture by its name or its aid can use. Made at the first ask, so ask for each one in `makeAssets` (modding_features.h);
// later asks give the same name. Empty with `why` when it cannot be made.
std::string GameTextureOf(std::string_view texture, std::string* why);

}  // namespace detip::native::modding
