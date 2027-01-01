#include "game/modding/models/model_pictures.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <utility>
#include <vector>

#include "assets/asset_made.h"
#include "fabric/names.h"

namespace detip::native::modding::models {

namespace {

constexpr std::string_view kGamePrefix = "aid_";
constexpr std::string_view kGameTexture = "aid_texture_";
constexpr size_t kChannels = 4;
constexpr size_t kColours = 3;
constexpr double kScreenPower = 2.2;  // a picture's numbers to light's
constexpr uint32_t kPlainSide = 4;
constexpr double kCutAt = 0.5;         // the alpha what is cut out begins to be there at, for the game
constexpr double kLeastCutoff = 0.01;  // of a file, which may say 0

// Of something translucent (Solidity), when nothing is said.
constexpr double kWingWhole = 0.5;
constexpr double kWingMarks = 0.9;
constexpr double kWingEdge = 0.7;
constexpr double kEdgeWidth = 0.012;  // of the picture's side
constexpr double kLightThrough = 0.5;  // what is no more solid than this has no shadow, and what is more solid than the other a whole one
constexpr double kLightStopped = 0.9;
constexpr uint32_t kShadowSide = 512;  // finer than a shadow is
constexpr double kMarkFrom = 0.06;    // how far off a mark's colour is where it begins to be one, of the whole range, and where it is all one
constexpr double kMarkTo = 0.25;
constexpr uint8_t kWhole = 250;       // an alpha that is only a rounding from solid
constexpr size_t kGroundBits = 5;     // of each colour, that make two of them the same
constexpr float kFar = 1e9f;
constexpr float kAslant = 1.41421356f;
constexpr double kOnSide = 1e-9;

// The picture half as large each way, every texel the middle of four.
Picture Halved(const Picture& picture) {
  Picture half{.width = std::max(1u, picture.width / 2), .height = std::max(1u, picture.height / 2), .rgba = {}};
  half.rgba.reserve(size_t{half.width} * half.height * kChannels);
  for (uint32_t y = 0; y < half.height; ++y) {
    for (uint32_t x = 0; x < half.width; ++x) {
      const size_t left = size_t{std::min(x * 2, picture.width - 1)};
      const size_t right = size_t{std::min(x * 2 + 1, picture.width - 1)};
      const size_t upper = size_t{std::min(y * 2, picture.height - 1)} * picture.width;
      const size_t lower = size_t{std::min(y * 2 + 1, picture.height - 1)} * picture.width;
      for (size_t c = 0; c < kChannels; ++c) {
        const auto at = [&](size_t texel) { return uint32_t{picture.rgba[texel * kChannels + c]}; };
        half.rgba.push_back(static_cast<uint8_t>((at(upper + left) + at(upper + right) + at(lower + left) + at(lower + right) + 2) / 4));
      }
    }
  }
  return half;
}

// A colour of light, 0 to 1, as a picture's number.
uint8_t ToScreen(double light) {
  return static_cast<uint8_t>(std::lround(255.0 * std::pow(std::clamp(light, 0.0, 1.0), 1.0 / kScreenPower)));
}

void Shrink(Picture& picture, uint32_t most) {
  while (std::max(picture.width, picture.height) > most) {
    picture = Halved(picture);
  }
}

bool MakeFrom(const std::string& name, Picture picture, std::string* why) {
  Shrink(picture, kMostModelSide);
  return assets::MakeTexture(name, picture.width, picture.height, picture.rgba, why);
}

double Rising(double from, double to, double value) {
  const double t = std::clamp((value - from) / (to - from), 0.0, 1.0);
  return t * t * (3.0 - 2.0 * t);
}

// How far every texel is inside the triangles, in texels, 0 for one outside of them. A picture is laid again and again, so a
// place past its end is one from its start.
std::vector<float> DepthsInside(const Picture& picture, std::span<const std::array<float, 2>> corners) {
  const int64_t width = picture.width;
  const int64_t height = picture.height;
  std::vector<float> depths(static_cast<size_t>(width * height), 0.0f);
  const auto wrapped = [](int64_t at, int64_t size) { return static_cast<size_t>((at % size + size) % size); };
  for (size_t t = 0; t + 2 < corners.size(); t += 3) {
    std::array<std::array<double, 2>, 3> at{};
    for (size_t corner = 0; corner < at.size(); ++corner) {
      at[corner] = {corners[t + corner][0] * static_cast<double>(width) - 0.5, corners[t + corner][1] * static_cast<double>(height) - 0.5};
    }
    const double area = (at[1][0] - at[0][0]) * (at[2][1] - at[0][1]) - (at[1][1] - at[0][1]) * (at[2][0] - at[0][0]);
    const auto [left, right] = std::ranges::minmax({at[0][0], at[1][0], at[2][0]});
    const auto [upper, lower] = std::ranges::minmax({at[0][1], at[1][1], at[2][1]});
    if (area == 0.0 || right - left > static_cast<double>(width) * 2.0 || lower - upper > static_cast<double>(height) * 2.0) {
      continue;
    }
    for (int64_t y = std::llround(std::floor(upper)); y <= std::llround(std::ceil(lower)); ++y) {
      for (int64_t x = std::llround(std::floor(left)); x <= std::llround(std::ceil(right)); ++x) {
        bool inside = true;
        for (size_t side = 0; side < at.size() && inside; ++side) {
          const auto& a = at[side];
          const auto& b = at[(side + 1) % at.size()];
          inside = ((b[0] - a[0]) * (static_cast<double>(y) - a[1]) - (b[1] - a[1]) * (static_cast<double>(x) - a[0])) / area >= -kOnSide;
        }
        if (inside) {
          depths[wrapped(y, height) * static_cast<size_t>(width) + wrapped(x, width)] = kFar;
        }
      }
    }
  }
  // Each texel's is the least of its neighbours' and the way to them, once down and once up.
  const auto nearer = [&](int64_t x, int64_t y, int64_t dx, int64_t dy, float way) {
    const int64_t nextX = x + dx;
    const int64_t nextY = y + dy;
    const bool there = nextX >= 0 && nextX < width && nextY >= 0 && nextY < height;
    float& depth = depths[static_cast<size_t>(y * width + x)];
    depth = std::min(depth, (there ? depths[static_cast<size_t>(nextY * width + nextX)] : kFar) + way);
  };
  for (int64_t y = 0; y < height; ++y) {
    for (int64_t x = 0; x < width; ++x) {
      nearer(x, y, -1, 0, 1.0f);
      nearer(x, y, 0, -1, 1.0f);
      nearer(x, y, -1, -1, kAslant);
      nearer(x, y, 1, -1, kAslant);
    }
  }
  for (int64_t y = height - 1; y >= 0; --y) {
    for (int64_t x = width - 1; x >= 0; --x) {
      nearer(x, y, 1, 0, 1.0f);
      nearer(x, y, 0, 1, 1.0f);
      nearer(x, y, 1, 1, kAslant);
      nearer(x, y, -1, 1, kAslant);
    }
  }
  return depths;
}

// The colour most of the texels inside have, and whether one of them has an alpha of its own.
struct Ground {
  std::array<double, kColours> colour{};
  bool sheer = false;
};

Ground GroundOf(const Picture& picture, std::span<const float> depths) {
  std::vector<uint32_t> counts(size_t{1} << (kColours * kGroundBits), 0);
  Ground ground;
  const auto binOf = [&picture](size_t texel) {
    size_t bin = 0;
    for (size_t c = 0; c < kColours; ++c) {
      bin = (bin << kGroundBits) | (picture.rgba[texel * kChannels + c] >> (8 - kGroundBits));
    }
    return bin;
  };
  for (size_t texel = 0; texel < depths.size(); ++texel) {
    if (depths[texel] > 0.0f) {
      ++counts[binOf(texel)];
      ground.sheer = ground.sheer || picture.rgba[texel * kChannels + kColours] < kWhole;
    }
  }
  const size_t most = static_cast<size_t>(std::ranges::max_element(counts) - counts.begin());
  for (size_t texel = 0; texel < depths.size() && counts[most] != 0; ++texel) {
    if (depths[texel] > 0.0f && binOf(texel) == most) {
      for (size_t c = 0; c < kColours; ++c) {
        ground.colour[c] += static_cast<double>(picture.rgba[texel * kChannels + c]) / counts[most];
      }
    }
  }
  return ground;
}

}  // namespace

void Tint(Picture& picture, const std::array<float, 4>& colour) {
  if (std::ranges::all_of(std::span(colour).first(kColours), [](float part) { return part == 1.0f; })) {
    return;
  }
  std::array<std::array<uint8_t, 256>, kColours> tints{};
  for (size_t c = 0; c < kColours; ++c) {
    for (size_t value = 0; value < tints[c].size(); ++value) {
      tints[c][value] = ToScreen(std::pow(static_cast<double>(value) / 255.0, kScreenPower) * colour[c]);
    }
  }
  for (size_t i = 0; i < picture.rgba.size(); i += kChannels) {
    for (size_t c = 0; c < kColours; ++c) {
      picture.rgba[i + c] = tints[c][picture.rgba[i + c]];
    }
  }
}

bool IsGamePicture(std::string_view picture) {
  return picture.starts_with(kGamePrefix);
}

std::string TextureNamed(std::string_view picture, std::string* why) {
  if (!IsGamePicture(picture)) {
    return GameTextureOf(picture, why);
  }
  const std::string name = fabric::Lower(picture);
  if (!(name.starts_with(kGameTexture) || name.find('#') != std::string::npos) || !assets::HasAsset(name)) {
    *why = std::format("the game has no picture \"{}\"", picture);
    return {};
  }
  return name;
}

bool MakeModelPicture(const std::string& name, std::span<const uint8_t> file, const std::array<float, 4>& colour, std::optional<float> cutoff, std::string_view what, std::string* why) {
  std::optional<Picture> picture = DecodePicture(file, what, why);
  if (!picture) {
    return false;
  }
  Tint(*picture, colour);
  // The game cuts at a half. What is not cut is solid whatever its picture says of its alpha, which some of the game's shaders
  // read as something else.
  const double alpha = cutoff ? colour[kColours] * kCutAt / std::max(static_cast<double>(*cutoff), kLeastCutoff) : 0.0;
  for (size_t i = 0; i < picture->rgba.size(); i += kChannels) {
    picture->rgba[i + kColours] = cutoff ? static_cast<uint8_t>(std::lround(std::clamp(picture->rgba[i + kColours] * alpha, 0.0, 255.0))) : 255;
  }
  return MakeFrom(name, *std::move(picture), why);
}

bool MakeSheerPicture(const std::string& name, const std::string& shadow, Picture picture, const std::array<float, 4>& colour, std::span<const std::array<float, 2>> corners, const Solidity& solidity, std::string* why) {
  Shrink(picture, kMostModelSide);
  const std::vector<float> depths = DepthsInside(picture, corners);
  const Ground ground = GroundOf(picture, depths);
  const double whole = solidity.whole.value_or(ground.sheer ? 1.0 : kWingWhole);
  const double marks = solidity.marks.value_or(ground.sheer ? whole : std::max(whole, kWingMarks));
  const double edge = solidity.edge.value_or(ground.sheer ? whole : std::max(whole, kWingEdge));
  const double rim = kEdgeWidth * std::max(picture.width, picture.height);
  for (size_t texel = 0; texel < depths.size(); ++texel) {
    uint8_t* const parts = &picture.rgba[texel * kChannels];
    double off = 0.0;
    for (size_t c = 0; c < kColours; ++c) {
      off = std::max(off, std::fabs(parts[c] - ground.colour[c]) / 255.0);
    }
    const double inside = depths[texel];
    const double marked = inside > 0.0 ? whole + (marks - whole) * Rising(kMarkFrom, kMarkTo, off) : whole;
    const double solid = marked + (std::max(marked, edge) - marked) * (1.0 - Rising(0.0, rim, inside));
    parts[kColours] = static_cast<uint8_t>(std::lround(std::clamp(parts[kColours] * solid * colour[kColours], 0.0, 255.0)));
  }
  Picture stopped = picture;
  for (size_t i = kColours; i < stopped.rgba.size(); i += kChannels) {
    stopped.rgba[i] = static_cast<uint8_t>(std::lround(255.0 * Rising(kLightThrough, kLightStopped, stopped.rgba[i] / 255.0)));
  }
  Shrink(stopped, kShadowSide);
  if (!MakeFrom(shadow, std::move(stopped), why)) {
    return false;
  }
  Tint(picture, colour);
  return MakeFrom(name, std::move(picture), why);
}

bool MakePlainPicture(const std::string& name, const std::array<float, 4>& colour, std::string* why) {
  Picture picture{.width = kPlainSide, .height = kPlainSide, .rgba = {}};
  for (uint32_t i = 0; i < kPlainSide * kPlainSide; ++i) {
    picture.rgba.insert(picture.rgba.end(), {ToScreen(colour[0]), ToScreen(colour[1]), ToScreen(colour[2]), 255});
  }
  return MakeFrom(name, std::move(picture), why);
}

bool MakeFurFromBald(const std::string& name, std::string_view mask, std::string* why) {
  std::optional<Picture> picture = ReadPictureOf(mask, why);
  if (!picture) {
    return false;
  }
  for (size_t i = 0; i < picture->rgba.size(); i += kChannels) {
    const uint32_t light = (uint32_t{picture->rgba[i]} + picture->rgba[i + 1] + picture->rgba[i + 2]) / kColours;
    const uint8_t length = static_cast<uint8_t>(255 - light);
    std::fill_n(picture->rgba.begin() + static_cast<ptrdiff_t>(i), kColours, length);
    picture->rgba[i + kColours] = 255;
  }
  return MakeFrom(name, *std::move(picture), why);
}

}  // namespace detip::native::modding::models
