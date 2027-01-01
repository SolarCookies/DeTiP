#pragma once

// The pictures of a mod's pinata pattern before they are textures (docs/native_fabric_variants.md 4.2 and 4.3), and their
// smaller levels. Any thread.

#include <array>
#include <cstdint>
#include <vector>

namespace detip::native::render {

// A part picture: a part's number a texel, row after row with no padding.
struct PartPicture {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> parts;
};

// A picture of colours or amounts laid over the parts: RGBA8, row after row.
struct MapPicture {
  uint32_t width = 0;
  uint32_t height = 0;
  std::vector<uint8_t> rgba;
};

// The levels a picture of this size has, down to one texel.
uint32_t PatternLevels(uint32_t width, uint32_t height);

// The next smaller level of a part picture: each texel the commonest of the four below it, a tie the first of them in
// reading order. An average of part numbers would be a part the picture does not have there.
PartPicture SmallerParts(const PartPicture& from);
// The next smaller level of a map: each texel the average of the four below it.
MapPicture SmallerMap(const MapPicture& from);

// A picture made smaller until it is at most `largest` texels wide and high.
PartPicture HeldTo(PartPicture picture, uint32_t largest);
MapPicture HeldTo(MapPicture picture, uint32_t largest);
// All of a picture's levels, from itself down to one texel.
std::vector<PartPicture> LevelsOf(PartPicture picture);
std::vector<MapPicture> LevelsOf(MapPicture picture);

// A map stretched or shrunk to a size, blended between its texels.
MapPicture Resized(const MapPicture& from, uint32_t width, uint32_t height);

// The colour a map sheds as light: the mean of its colours weighted by their brightness, as an installed texture's is
// (InstalledTextures::Average), so the dark round a glow does not dilute it.
std::array<float, 3> ShedColour(const MapPicture& picture);

}  // namespace detip::native::render
