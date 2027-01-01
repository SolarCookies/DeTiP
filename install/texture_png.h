#pragma once

// The PNG copy of a texture (docs/native_install.md 2.2, PNG copies), written beside its DDS for model viewers, which
// cannot read DDS: the top mip level of the first frame (or array slice) decoded to 8 bit channels.
//
//   BC1, BC2, BC3, B8G8R8A8, R8G8B8A8   RGBA, or RGB when every texel's alpha is 255
//   BC5 (the normal maps)               RGB: red and green as stored, blue the normal's z rebuilt from them as the
//                                       game's shaders rebuild it, sqrt(|1 - x^2 - y^2|) with x and y from 0..1 to -1..1
//   R8G8                                RGB, blue 0
//   R8 (the DXT3A alpha masks)          grey
//
// A cube map has no PNG copy: no glTF material can use one, and one face of it would mislead. Neither has a texture of
// a format this does not decode (none is installed).

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "install/png.h"

namespace detip::install {

// The image a texture's PNG copy holds, decoded from the texture's DDS file as the converter writes it; none, with
// `why`, for a texture that has no PNG copy (a cube map, a format this does not decode) or a file that is not a DDS.
std::optional<PngImage> TexturePngImage(std::span<const uint8_t> dds, std::string* why);

// The PNG file of a texture's copy, made from its DDS file; empty for a texture that has none.
std::vector<uint8_t> TexturePng(std::span<const uint8_t> dds);

// Where a texture's PNG copy goes: its DDS file's path with the extension .png.
std::string TexturePngFile(std::string_view dds_file);

}  // namespace detip::install
