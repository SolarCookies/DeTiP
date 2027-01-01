#include "render/textures/pattern_pictures.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <utility>

namespace detip::native::render {

namespace {

constexpr size_t kChannels = 4;

// The commonest of four numbers, a tie the first of them.
uint8_t Commonest(uint8_t a, uint8_t b, uint8_t c, uint8_t d) {
  if (a == b || a == c || a == d) {
    return a;  // two or more: nothing comes before it
  }
  return b == c || b == d ? b : c == d ? c : a;
}

// Every texel of the level below a picture: `texel(to, corners)` with its place in the new level and the places in the old
// one of the four it stands for, in reading order.
template <typename Texel>
void Halve(uint32_t width, uint32_t height, uint32_t to_width, uint32_t to_height, Texel&& texel) {
  for (uint32_t y = 0; y < to_height; ++y) {
    const size_t top = size_t{std::min(y * 2, height - 1)} * width;
    const size_t bottom = size_t{std::min(y * 2 + 1, height - 1)} * width;
    for (uint32_t x = 0; x < to_width; ++x) {
      const uint32_t left = std::min(x * 2, width - 1);
      const uint32_t right = std::min(x * 2 + 1, width - 1);
      texel(size_t{y} * to_width + x, std::array<size_t, 4>{top + left, top + right, bottom + left, bottom + right});
    }
  }
}

PartPicture Smaller(const PartPicture& from) { return SmallerParts(from); }
MapPicture Smaller(const MapPicture& from) { return SmallerMap(from); }

template <typename Picture>
Picture Held(Picture picture, uint32_t largest) {
  while (picture.width > largest || picture.height > largest) {
    picture = Smaller(picture);
  }
  return picture;
}

template <typename Picture>
std::vector<Picture> Levels(Picture picture) {
  std::vector<Picture> levels;
  levels.push_back(std::move(picture));
  while (levels.back().width > 1 || levels.back().height > 1) {
    levels.push_back(Smaller(levels.back()));
  }
  return levels;
}

}  // namespace

uint32_t PatternLevels(uint32_t width, uint32_t height) {
  return uint32_t(std::bit_width(std::max({width, height, 1u})));
}

PartPicture SmallerParts(const PartPicture& from) {
  PartPicture to{.width = std::max(from.width / 2, 1u), .height = std::max(from.height / 2, 1u)};
  to.parts.resize(size_t{to.width} * to.height);
  Halve(from.width, from.height, to.width, to.height, [&](size_t at, const std::array<size_t, 4>& corners) {
    to.parts[at] = Commonest(from.parts[corners[0]], from.parts[corners[1]], from.parts[corners[2]], from.parts[corners[3]]);
  });
  return to;
}

MapPicture SmallerMap(const MapPicture& from) {
  MapPicture to{.width = std::max(from.width / 2, 1u), .height = std::max(from.height / 2, 1u)};
  to.rgba.resize(size_t{to.width} * to.height * kChannels);
  Halve(from.width, from.height, to.width, to.height, [&](size_t at, const std::array<size_t, 4>& corners) {
    for (size_t c = 0; c < kChannels; ++c) {
      uint32_t sum = 2;  // rounded
      for (const size_t corner : corners) {
        sum += from.rgba[corner * kChannels + c];
      }
      to.rgba[at * kChannels + c] = static_cast<uint8_t>(sum / 4);
    }
  });
  return to;
}

PartPicture HeldTo(PartPicture picture, uint32_t largest) { return Held(std::move(picture), largest); }
MapPicture HeldTo(MapPicture picture, uint32_t largest) { return Held(std::move(picture), largest); }

std::vector<PartPicture> LevelsOf(PartPicture picture) { return Levels(std::move(picture)); }
std::vector<MapPicture> LevelsOf(MapPicture picture) { return Levels(std::move(picture)); }

MapPicture Resized(const MapPicture& from, uint32_t width, uint32_t height) {
  if (from.width == width && from.height == height) {
    return from;
  }
  MapPicture to{.width = width, .height = height};
  to.rgba.resize(size_t{width} * height * kChannels);
  // The two old texels a new one lies between along an axis, and how near the second it is.
  struct Between {
    uint32_t low, high;
    float share;
  };
  const auto between = [](uint32_t at, uint32_t to_size, uint32_t from_size) {
    const float place = std::clamp((float(at) + 0.5f) * float(from_size) / float(to_size) - 0.5f, 0.0f, float(from_size - 1));
    const uint32_t low = uint32_t(place);
    return Between{low, std::min(low + 1, from_size - 1), place - float(low)};
  };
  for (uint32_t y = 0; y < height; ++y) {
    const Between row = between(y, height, from.height);
    for (uint32_t x = 0; x < width; ++x) {
      const Between column = between(x, width, from.width);
      const auto texel = [&](uint32_t from_x, uint32_t from_y, size_t c) { return float(from.rgba[(size_t{from_y} * from.width + from_x) * kChannels + c]); };
      for (size_t c = 0; c < kChannels; ++c) {
        const float top = std::lerp(texel(column.low, row.low, c), texel(column.high, row.low, c), column.share);
        const float bottom = std::lerp(texel(column.low, row.high, c), texel(column.high, row.high, c), column.share);
        to.rgba[(size_t{y} * width + x) * kChannels + c] = static_cast<uint8_t>(std::lerp(top, bottom, row.share) + 0.5f);
      }
    }
  }
  return to;
}

std::array<float, 3> ShedColour(const MapPicture& picture) {
  std::array<double, 3> sum{};
  double weight = 0.0;
  for (size_t at = 0; at + kChannels <= picture.rgba.size(); at += kChannels) {
    const uint8_t* const texel = &picture.rgba[at];
    const double brightness = 0.299 * texel[0] + 0.587 * texel[1] + 0.114 * texel[2];
    for (size_t c = 0; c < sum.size(); ++c) {
      sum[c] += texel[c] * brightness;
    }
    weight += brightness;
  }
  std::array<float, 3> colour{};
  for (size_t c = 0; c < sum.size() && weight > 0.0; ++c) {
    colour[c] = float(sum[c] / weight / 255.0);
  }
  return colour;
}

}  // namespace detip::native::render
