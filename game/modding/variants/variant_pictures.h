#pragma once

// The pictures of the mods' pinata patterns (docs/native_fabric_variants.md 2.1), read from the file of a Texture asset: a
// part picture is grey, each grey one part of the pinata; a modifier's says where the pinata's own face shows, what glows and
// what is metal. And the small pictures the renderer's lights and its bounce read, made of those.
//
// Any thread.

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "render/textures/pattern_pictures.h"

namespace detip::native::modding::variants {

// What a picture holds, as the checks and the palettes need it.
struct PictureInfo {
  std::string error;  // why it cannot be read, empty when it was
  bool grey = true;   // every texel's red, green and blue are alike
  bool opaque = true;
  std::vector<uint8_t> greys;  // the ones it uses, ascending
};

// Read once and kept until the file changes.
PictureInfo PictureInfoOf(const std::filesystem::path& file);

// Its greys (the red of each texel); none, with `why`, when it cannot be read. Slow: a 4096 square picture takes a fifth of
// a second, so the renderer's worker calls it (render/textures/pattern_textures.h).
std::optional<render::PartPicture> ReadParts(const std::filesystem::path& file, std::string* why);
// Its colours; none, with `why`, when it cannot be read. As slow.
std::optional<render::MapPicture> ReadMap(const std::filesystem::path& file, std::string* why);

// The glow's and the metal's pictures as the pattern's shader reads them in one (shaders/render_model_pattern.hlsli): the
// glow in red, green and blue, a mask's red in all three and a coloured one's colours under its alpha, and the metal mask's
// red in alpha. Either may be null; two of different sizes are brought to the larger.
render::MapPicture PackedMaps(const render::MapPicture* glow, bool glow_coloured, const render::MapPicture* metal);

// The palette's colour of each texel of a part picture, all of it opaque.
render::MapPicture Coloured(const render::PartPicture& parts, const std::array<uint32_t, 256>& colours);
// What the pattern glows, before its brightness: the parts' colours under the mask, or the glow's own.
render::MapPicture GlowDrawn(const render::PartPicture& parts, const std::array<uint32_t, 256>& colours, const render::MapPicture& maps, bool glow_coloured);

}  // namespace detip::native::modding::variants
