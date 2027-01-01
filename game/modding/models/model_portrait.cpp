#include "game/modding/models/model_portrait.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <vector>

namespace detip::native::modding::models {

namespace {

using namespace assets::authored;

constexpr uint32_t kFiner = 4;  // it is drawn this many times as large, then made smaller, so that its edges are smooth
constexpr int kSide = static_cast<int>(kPortraitSide * kFiner);
constexpr double kFilled = 0.92;  // how much of the picture's side it fills
constexpr double kTurn = -50.0 * std::numbers::pi / 180.0;    // it looks to the left and a little at the viewer,
constexpr double kAbove = 12.0 * std::numbers::pi / 180.0;    // who looks at it from a little above
constexpr Vec3 kLight = {-0.45, 0.70, 0.55};
constexpr double kShadeFrom = 0.15;  // a surface turned this far from the light is in the darker tone
constexpr double kShade = 0.72;
constexpr int kInk = 5;            // how wide the line is, in the larger picture
constexpr double kInkDepth = 0.08;  // of the picture's side: something this far behind its neighbour has a line before it
constexpr std::array<double, 3> kInkColour = {0.11, 0.07, 0.08};
constexpr double kLeastSolid = 0.5;

struct Point {
  Vec3 place;  // to the right, up and to the viewer, in the picture's numbers
  Vec3 normal;
  std::array<float, 2> uv;
};

struct Texel {
  std::array<double, 3> colour{};
  double depth = -1e30;
  bool drawn = false;
};

Vec3 Turned(const Vec3& v) {
  const Vec3 aside = {v.x * std::cos(kTurn) + v.z * std::sin(kTurn), v.y, v.z * std::cos(kTurn) - v.x * std::sin(kTurn)};
  return {aside.x, aside.y * std::cos(kAbove) - aside.z * std::sin(kAbove), aside.y * std::sin(kAbove) + aside.z * std::cos(kAbove)};
}

// A picture repeats past its sides.
std::array<double, 4> ColourAt(const Picture& picture, double u, double v) {
  const auto along = [](double at, uint32_t count) { return std::min(static_cast<uint32_t>((at - std::floor(at)) * count), count - 1); };
  const uint8_t* const texel = picture.rgba.data() + (size_t{along(v, picture.height)} * picture.width + along(u, picture.width)) * 4;
  std::array<double, 4> colour{};
  for (size_t i = 0; i < colour.size(); ++i) {
    colour[i] = texel[i] / 255.0;
  }
  return colour;
}

class Drawing {
 public:
  Drawing() : texels_(static_cast<size_t>(kSide) * kSide) {}

  void Fill(const std::array<Point, 3>& corners, const Picture& picture) {
    const auto& [a, b, c] = corners;
    const double area = (b.place.x - a.place.x) * (c.place.y - a.place.y) - (c.place.x - a.place.x) * (b.place.y - a.place.y);
    if (std::fabs(area) < 1e-9) {
      return;
    }
    const auto first = [](double at) { return std::max(static_cast<int>(std::floor(at)), 0); };
    const auto last = [](double at) { return std::min(static_cast<int>(std::ceil(at)), kSide - 1); };
    for (int y = first(std::min({a.place.y, b.place.y, c.place.y})); y <= last(std::max({a.place.y, b.place.y, c.place.y})); ++y) {
      for (int x = first(std::min({a.place.x, b.place.x, c.place.x})); x <= last(std::max({a.place.x, b.place.x, c.place.x})); ++x) {
        const double px = x + 0.5;
        const double py = y + 0.5;
        const double wb = ((px - a.place.x) * (c.place.y - a.place.y) - (c.place.x - a.place.x) * (py - a.place.y)) / area;
        const double wc = ((b.place.x - a.place.x) * (py - a.place.y) - (px - a.place.x) * (b.place.y - a.place.y)) / area;
        const double wa = 1.0 - wb - wc;
        if (wa >= 0.0 && wb >= 0.0 && wc >= 0.0) {
          Put(x, y, a.place.z * wa + b.place.z * wb + c.place.z * wc, a.normal * wa + b.normal * wb + c.normal * wc, ColourAt(picture, a.uv[0] * wa + b.uv[0] * wb + c.uv[0] * wc, a.uv[1] * wa + b.uv[1] * wb + c.uv[1] * wc));
        }
      }
    }
  }

  Picture Finished() const {
    std::vector<Texel> inked = texels_;
    for (int y = 0; y < kSide; ++y) {
      for (int x = 0; x < kSide; ++x) {
        if (IsLine(x, y)) {
          inked[At(x, y)] = {.colour = kInkColour, .drawn = true};
        }
      }
    }
    Picture small{.width = kPortraitSide, .height = kPortraitSide, .rgba = std::vector<uint8_t>(size_t{kPortraitSide} * kPortraitSide * 4)};
    for (uint32_t y = 0; y < kPortraitSide; ++y) {
      for (uint32_t x = 0; x < kPortraitSide; ++x) {
        std::array<double, 3> sum{};
        int drawn = 0;
        for (uint32_t i = 0; i < kFiner * kFiner; ++i) {
          // The picture's first row is the top one.
          const Texel& texel = inked[At(static_cast<int>(x * kFiner + i % kFiner), kSide - 1 - static_cast<int>(y * kFiner + i / kFiner))];
          if (texel.drawn) {
            ++drawn;
            std::ranges::transform(sum, texel.colour, sum.begin(), std::plus<>());
          }
        }
        uint8_t* const out = small.rgba.data() + (size_t{y} * kPortraitSide + x) * 4;
        for (size_t i = 0; i < sum.size() && drawn > 0; ++i) {
          out[i] = static_cast<uint8_t>(std::lround(std::clamp(sum[i] / drawn, 0.0, 1.0) * 255.0));
        }
        out[3] = static_cast<uint8_t>(std::lround(drawn * 255.0 / (kFiner * kFiner)));
      }
    }
    return small;
  }

 private:
  static size_t At(int x, int y) { return static_cast<size_t>(y) * kSide + static_cast<size_t>(x); }

  void Put(int x, int y, double depth, const Vec3& normal, const std::array<double, 4>& colour) {
    Texel& texel = texels_[At(x, y)];
    if (colour[3] < kLeastSolid || depth <= texel.depth) {
      return;
    }
    const double tone = Dot(Normalised(normal, {0.0, 0.0, 1.0}), Normalised(kLight, kLight)) > kShadeFrom ? 1.0 : kShade;
    texel = {.colour = {colour[0] * tone, colour[1] * tone, colour[2] * tone}, .depth = depth, .drawn = true};
  }

  // Beside what is much nearer to the viewer, or beside the first of it where there is nothing.
  bool IsLine(int x, int y) const {
    const Texel& texel = texels_[At(x, y)];
    for (int dy = -kInk; dy <= kInk; ++dy) {
      for (int dx = -kInk; dx <= kInk; ++dx) {
        if (dx * dx + dy * dy > kInk * kInk || x + dx < 0 || y + dy < 0 || x + dx >= kSide || y + dy >= kSide) {
          continue;
        }
        const Texel& other = texels_[At(x + dx, y + dy)];
        if (other.drawn && (!texel.drawn || other.depth - texel.depth > kInkDepth * kSide)) {
          return true;
        }
      }
    }
    return false;
  }

  std::vector<Texel> texels_;
};

}  // namespace

std::optional<Picture> DrawPortrait(std::span<const Piece> pieces, std::span<const Picture> colours, const std::function<bool(uint32_t joint)>& shown) {
  struct Shown {
    std::array<Point, 3> corners;
    const Picture* picture;
  };
  std::vector<Shown> triangles;
  Box box;
  for (const Piece& piece : pieces) {
    const Picture& picture = colours[std::min<size_t>(piece.material, colours.size() - 1)];
    if (picture.rgba.empty()) {
      continue;
    }
    for (size_t i = 0; i + 2 < piece.triangles.size(); i += 3) {
      const std::array<const Vertex*, 3> corners = {&piece.vertices[piece.triangles[i]], &piece.vertices[piece.triangles[i + 1]], &piece.vertices[piece.triangles[i + 2]]};
      if (!std::ranges::all_of(corners, [&shown](const Vertex* corner) { return shown(corner->joints[0]); })) {
        continue;
      }
      Shown& triangle = triangles.emplace_back(Shown{.corners = {}, .picture = &picture});
      for (size_t k = 0; k < corners.size(); ++k) {
        triangle.corners[k] = {.place = Turned(corners[k]->place), .normal = Turned(corners[k]->normal), .uv = corners[k]->uv};
        box.Add(triangle.corners[k].place);
      }
    }
  }
  const double size = std::max(box.Size().x, box.Size().y);
  if (triangles.empty() || size <= 0.0) {
    return std::nullopt;
  }
  Drawing drawing;
  const double scale = kSide * kFilled / size;
  const Vec3 middle = {kSide / 2.0, kSide / 2.0, 0.0};
  for (Shown& triangle : triangles) {
    for (Point& corner : triangle.corners) {
      corner.place = (corner.place - box.Middle()) * scale + middle;
    }
    drawing.Fill(triangle.corners, *triangle.picture);
  }
  return drawing.Finished();
}

}  // namespace detip::native::modding::models
