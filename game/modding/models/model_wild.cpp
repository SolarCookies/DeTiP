#include "game/modding/models/model_wild.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "assets/authored/coat_tones.h"

namespace detip::native::modding::models {

namespace {

using namespace assets::authored;

constexpr size_t kChannels = 4;
constexpr int kSteps = 4;  // a triangle is looked at in the middle of the 16 it falls into with each side in as many parts

double LightOn(const Picture& picture, double u, double v) {
  const auto along = [](double at, uint32_t count) { return std::min(static_cast<uint32_t>((at - std::floor(at)) * count), count - 1); };
  const uint8_t* const texel = picture.rgba.data() + (size_t{along(v, picture.height)} * picture.width + along(u, picture.width)) * kChannels;
  return (texel[0] + texel[1] + texel[2]) / (3.0 * 255.0);
}

void AddTriangle(const Picture& picture, const Vertex& a, const Vertex& b, const Vertex& c, CoatTones& tones) {
  const double area = Length(Cross(b.place - a.place, c.place - a.place)) / 2.0 / (kSteps * kSteps);
  const auto look = [&](double toB, double toC) {
    const double toA = 1.0 - toB - toC;
    tones.Add(LightOn(picture, a.uv[0] * toA + b.uv[0] * toB + c.uv[0] * toC, a.uv[1] * toA + b.uv[1] * toB + c.uv[1] * toC), area);
  };
  for (int i = 0; i < kSteps; ++i) {
    for (int j = 0; i + j < kSteps; ++j) {
      look((i + 1.0 / 3.0) / kSteps, (j + 1.0 / 3.0) / kSteps);
      if (i + j + 1 < kSteps) {
        look((i + 2.0 / 3.0) / kSteps, (j + 2.0 / 3.0) / kSteps);
      }
    }
  }
}

}  // namespace

double WildCutOf(std::span<const Piece> pieces, std::span<const Picture* const> colours, std::optional<double> white) {
  CoatTones tones;
  for (const Piece& piece : pieces) {
    const Picture* const picture = colours[std::min<size_t>(piece.material, colours.size() - 1)];
    if (picture == nullptr) {
      continue;
    }
    for (size_t i = 0; i + 2 < piece.triangles.size(); i += 3) {
      AddTriangle(*picture, piece.vertices[piece.triangles[i]], piece.vertices[piece.triangles[i + 1]], piece.vertices[piece.triangles[i + 2]], tones);
    }
  }
  return white ? tones.WildCutFor(*white) : tones.WildCut();
}

}  // namespace detip::native::modding::models
