#include "game/modding/models/model_egg.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <map>
#include <vector>

namespace detip::native::modding::models {

namespace {

using namespace assets::authored;

using Colour = std::array<double, 3>;  // 0 to 255 each

constexpr size_t kChannels = 4;
constexpr double kUnlike = 70.0;     // how far apart two colours are at least to be two of the model's
constexpr double kLeastShare = 0.01;  // of the model's surface: less of a colour than this is none of its own
constexpr int kStep = 24;            // colours this near each other are counted as one
constexpr double kDarker = 0.62;     // of a model that has only one colour
constexpr double kLighter = 0.45;

// The places of the game's pattern, in texels.
constexpr uint32_t kBandEnd = 57;
constexpr uint32_t kLeftEnd = 48;
constexpr uint32_t kStairAt = 97;    // below it the left one ends further in
constexpr uint32_t kStairEnd = 40;
constexpr uint32_t kSpotEnd = 74;
constexpr uint32_t kSpotBottom = 83;
constexpr uint32_t kPatchTop = 102;
constexpr uint32_t kPatchEnd = 35;

// The band, from the top: a stripe, a row of teeth, a stripe with dots and teeth again.
constexpr uint32_t kTeeth = 8;  // around the egg, which a pattern goes around once
constexpr uint32_t kStripeEnd = 7;
constexpr uint32_t kTeethEnd = 22;
constexpr uint32_t kDotsEnd = 38;
constexpr uint32_t kLastTeethEnd = 50;
constexpr double kDotSize = 4.0;

double Apart(const Colour& a, const Colour& b) {
  return std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
}

Colour Between(const Colour& a, const Colour& b, double part) {
  return {std::lerp(a[0], b[0], part), std::lerp(a[1], b[1], part), std::lerp(a[2], b[2], part)};
}

double Brightness(const Colour& colour) {
  return 0.30 * colour[0] + 0.59 * colour[1] + 0.11 * colour[2];
}

Colour ColourOn(const Picture& picture, double u, double v) {
  const auto along = [](double at, uint32_t count) { return std::min(static_cast<uint32_t>((at - std::floor(at)) * count), count - 1); };
  const uint8_t* const texel = picture.rgba.data() + (size_t{along(v, picture.height)} * picture.width + along(u, picture.width)) * kChannels;
  return {static_cast<double>(texel[0]), static_cast<double>(texel[1]), static_cast<double>(texel[2])};
}

// The model's colours by how much of its surface they are, the most first, each unlike those before it.
std::vector<Colour> MainColours(std::span<const Piece> pieces, std::span<const Picture> pictures) {
  struct Seen {
    double area = 0.0;
    Colour sum{};
  };
  std::map<std::array<int, 3>, Seen> seen;
  double whole = 0.0;
  for (const Piece& piece : pieces) {
    const Picture& picture = pictures[std::min<size_t>(piece.material, pictures.size() - 1)];
    if (picture.rgba.empty()) {
      continue;
    }
    for (size_t i = 0; i + 2 < piece.triangles.size(); i += 3) {
      const Vertex& a = piece.vertices[piece.triangles[i]];
      const Vertex& b = piece.vertices[piece.triangles[i + 1]];
      const Vertex& c = piece.vertices[piece.triangles[i + 2]];
      const double area = Length(Cross(b.place - a.place, c.place - a.place)) / 2.0;
      const Colour colour = ColourOn(picture, (a.uv[0] + b.uv[0] + c.uv[0]) / 3.0, (a.uv[1] + b.uv[1] + c.uv[1]) / 3.0);
      Seen& one = seen[{static_cast<int>(colour[0]) / kStep, static_cast<int>(colour[1]) / kStep, static_cast<int>(colour[2]) / kStep}];
      one.area += area;
      whole += area;
      std::ranges::transform(one.sum, colour, one.sum.begin(), [area](double sum, double part) { return sum + part * area; });
    }
  }
  std::vector<Seen> byArea;
  std::ranges::transform(seen, std::back_inserter(byArea), [](const auto& one) { return one.second; });
  std::ranges::stable_sort(byArea, std::ranges::greater(), &Seen::area);
  std::vector<Colour> colours;
  for (const Seen& one : byArea) {
    if (one.area <= whole * kLeastShare) {
      break;
    }
    const Colour colour = {one.sum[0] / one.area, one.sum[1] / one.area, one.sum[2] / one.area};
    if (std::ranges::all_of(colours, [&colour](const Colour& other) { return Apart(colour, other) > kUnlike; })) {
      colours.push_back(colour);
    }
  }
  return colours;
}

// The three an egg is painted in: the model's most, another, and one for the marks.
struct EggColours {
  Colour most;
  Colour other;
  Colour marks;
};

EggColours ColoursFor(const std::vector<Colour>& own) {
  constexpr Colour kWhite = {255.0, 255.0, 255.0};
  constexpr Colour kBlack{};
  const Colour most = own.empty() ? kWhite : own[0];
  const Colour other = own.size() > 1 ? own[1] : Between(kBlack, most, kDarker);
  // The third stands out from both: lighter than the lighter of them when the model has none.
  const Colour& lighter = Brightness(most) > Brightness(other) ? most : other;
  return {.most = most, .other = other, .marks = own.size() > 2 ? own[2] : Between(lighter, kWhite, kLighter)};
}

// Whether a texel is on one of a row of teeth between two heights, which point up.
bool OnTooth(uint32_t x, uint32_t y, uint32_t top, uint32_t bottom) {
  const double width = static_cast<double>(kEggSide) / kTeeth;
  const double fromMiddle = std::fabs(std::fmod(x + 0.5, width) - width / 2.0) / (width / 2.0);
  return fromMiddle < (y + 0.5 - top) / static_cast<double>(bottom - top);
}

bool OnDot(uint32_t x, uint32_t y) {
  const double width = static_cast<double>(kEggSide) / kTeeth;
  return std::hypot(std::fmod(x + 0.5, width) - width / 2.0, y + 0.5 - (kTeethEnd + kDotsEnd) / 2.0) < kDotSize;
}

const Colour& BandAt(const EggColours& egg, uint32_t x, uint32_t y) {
  if (y < kStripeEnd) {
    return egg.marks;
  }
  if (y < kTeethEnd) {
    return OnTooth(x, y, kStripeEnd, kTeethEnd) ? egg.other : egg.most;
  }
  if (y < kDotsEnd) {
    return OnDot(x, y) ? egg.marks : egg.other;
  }
  if (y < kLastTeethEnd) {
    return OnTooth(x, y, kDotsEnd, kLastTeethEnd) ? egg.most : egg.other;
  }
  return egg.most;
}

const Colour& EndsAt(const EggColours& egg, uint32_t x, uint32_t y) {
  if (x >= kLeftEnd && x < kSpotEnd && y < kSpotBottom) {
    return egg.marks;
  }
  if (x < kPatchEnd && y >= kPatchTop) {
    return egg.marks;
  }
  return x < (y < kStairAt ? kLeftEnd : kStairEnd) ? egg.most : egg.other;
}

}  // namespace

Picture DrawEgg(std::span<const Piece> pieces, std::span<const Picture> colours) {
  const EggColours egg = ColoursFor(MainColours(pieces, colours));
  Picture picture{.width = kEggSide, .height = kEggSide, .rgba = {}};
  picture.rgba.reserve(size_t{kEggSide} * kEggSide * kChannels);
  for (uint32_t y = 0; y < kEggSide; ++y) {
    for (uint32_t x = 0; x < kEggSide; ++x) {
      for (const double part : y < kBandEnd ? BandAt(egg, x, y) : EndsAt(egg, x, y)) {
        picture.rgba.push_back(static_cast<uint8_t>(std::lround(part)));
      }
      picture.rgba.push_back(255);
    }
  }
  return picture;
}

}  // namespace detip::native::modding::models
