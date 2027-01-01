#include "render/terrain/ground_emitters.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace detip::native::render::terrain {

namespace {

// As render_terrain_surfaces.hlsli's kLongGrassGlowOnGround.
constexpr float kLongGrassGlowOnGround = 0.7f;
// How often the ground's pictures repeat over the garden (render_terrain.hlsl GroundVertexStage).
constexpr float kPictureRepeats = 4.0f;
// How far over the ground the light leaves: the grass's blades are a unit high (the last shell, render_terrain.hlsl
// g_ShellLayer), those that glow and those they light, which are lit where they stand on the ground. The long grass's are
// up to 15 and glow over all of their height.
constexpr float kLowLift = 2.0f;
constexpr float kLongGrassLift = 6.0f;
// A cell that gives less than this in every colour lights nothing anyone would see.
constexpr float kLeastGlow = 0.004f;

using Colour = std::array<float, 3>;

constexpr uint32_t VertexAt(uint32_t x, uint32_t z) {
  return z * kGridVertices + x;
}

float ChannelAt(const std::array<uint8_t, FieldImages::kTexels * 4>& image, uint32_t vertex, uint32_t channel) {
  return static_cast<float>(image[vertex * 4 + channel]) / 255.0f;
}

void Add(Colour& to, const float (&colour)[3], float share) {
  for (size_t k = 0; k < to.size(); ++k) {
    to[k] += colour[k] * share;
  }
}

bool Shows(const Colour& colour) {
  return std::ranges::any_of(colour, [](float light) { return light > kLeastGlow; });
}

// What a cell gives, gathered over its corners: in plain colour, near the ground and the long grass's, and by the look for
// those with a picture.
struct CellGlow {
  Colour plain{};
  Colour long_grass{};
  struct Pictured {
    uint8_t look = 0;
    float share = 0.0f;
  };
  std::array<Pictured, 8> pictured{};  // at most the sand's and the snow's of four corners
  size_t pictures = 0;

  void AddLook(const GroundSurfaces& surfaces, uint8_t entry, float share) {
    const uint8_t row = entry & (GroundSurfaces::kSharedByCell - 1);
    if (row == 0 || row >= surfaces.looks.size() || share <= 0.0f) {
      return;
    }
    const GroundLook& look = surfaces.looks[row];
    if (look.glow_layer < 0.0f) {
      return;  // its picture is not read yet
    }
    if (look.glow_layer == 0.0f) {
      Add(plain, look.glow, share);
      return;
    }
    const auto end = pictured.begin() + pictures;
    const auto found = std::find_if(pictured.begin(), end, [row](const Pictured& other) { return other.look == row; });
    if (found != end) {
      found->share += share;
    } else {
      pictured[pictures++] = {row, share};
    }
  }
};

// Adds a corner's quarter of its cell, each layer as far as it shows (render_terrain.hlsl GroundSurfaceOf): snow over sand,
// grass over both, mud, dried ground and water over all.
void AddCorner(CellGlow& cell, const FieldImages& fields, const GroundSurfaces& surfaces, const float height_decode[4], uint32_t vertex) {
  const float height = ChannelAt(fields.a, vertex, 0) * height_decode[0] - height_decode[1];
  const float grass = ChannelAt(fields.a, vertex, 2);
  const float bare = 0.25f * (1.0f - ChannelAt(fields.a, vertex, 1)) * (1.0f - std::clamp(height * -0.3f, 0.0f, 0.7f));
  const float cover = bare * (1.0f - grass) * (1.0f - ChannelAt(fields.a, vertex, 3) * 0.5f);
  const float snow = ChannelAt(fields.b, vertex, 1);
  cell.AddLook(surfaces, surfaces.ids[vertex * 4 + 2], ChannelAt(fields.b, vertex, 0) * (1.0f - snow) * cover);
  cell.AddLook(surfaces, surfaces.ids[vertex * 4 + 3], snow * cover);
  const auto addTint = [&](Colour& to, GroundSurfaces::Tint tint, float share) {
    const GroundSurfaces::Map& map = surfaces.tints[tint];
    Add(to, {ChannelAt(map, vertex, 0), ChannelAt(map, vertex, 1), ChannelAt(map, vertex, 2)}, share * GroundSurfaces::kMostGlow);
  };
  addTint(cell.plain, GroundSurfaces::kGrassGlow, grass * bare);
  addTint(cell.long_grass, GroundSurfaces::kLongGrassGlow, kLongGrassGlowOnGround * bare);
}

}  // namespace

std::vector<float> GroundPositions(const FieldImages& fields, const float height_decode[4], float width) {
  // Height field A's red, read with linear filtering at the vertex's field UV; 0 beyond the flat border.
  const auto field = [&](int x, int z) {
    x = std::clamp(x, 0, int(kGridVertices) - 1);
    z = std::clamp(z, 0, int(kGridVertices) - 1);
    return ChannelAt(fields.a, VertexAt(uint32_t(x), uint32_t(z)), 0);
  };
  std::vector<float> positions;
  positions.reserve(size_t(kGridVertices) * kGridVertices * 3);
  for (uint32_t z = 0; z < kGridVertices; ++z) {
    for (uint32_t x = 0; x < kGridVertices; ++x) {
      const float wx = float(x) * width / float(kGridCells) - width * 0.5f;
      const float wz = float(z) * width / float(kGridCells) - width * 0.5f;
      float height = 0.0f;
      if (std::max(std::abs(wx), std::abs(wz)) - height_decode[2] <= 0.0f) {
        const float u = (wx * height_decode[3] + 0.5f) * float(kGridVertices) - 0.5f;
        const float v = (wz * height_decode[3] + 0.5f) * float(kGridVertices) - 0.5f;
        const int x0 = int(std::floor(u));
        const int z0 = int(std::floor(v));
        const float fu = u - float(x0);
        const float fv = v - float(z0);
        const float top = field(x0, z0) * (1.0f - fu) + field(x0 + 1, z0) * fu;
        const float bottom = field(x0, z0 + 1) * (1.0f - fu) + field(x0 + 1, z0 + 1) * fu;
        height = (top * (1.0f - fv) + bottom * fv) * height_decode[0] - height_decode[1];
      }
      positions.insert(positions.end(), {wx, height, wz});
    }
  }
  return positions;
}

std::vector<GroundEmitter> GroundEmittersOf(const FieldImages& fields, const GroundSurfaces& surfaces, const float height_decode[4], float width) {
  std::vector<GroundEmitter> emitters;
  if (surfaces.glowing == 0 || width <= 0.0f) {
    return emitters;
  }
  const std::vector<float> positions = GroundPositions(fields, height_decode, width);
  for (uint32_t z = 0; z < kGridCells; ++z) {
    for (uint32_t x = 0; x < kGridCells; ++x) {
      const std::array<uint32_t, 4> corners = {VertexAt(x + 1, z), VertexAt(x, z), VertexAt(x, z + 1), VertexAt(x + 1, z + 1)};
      CellGlow cell;
      for (const uint32_t corner : corners) {
        AddCorner(cell, fields, surfaces, height_decode, corner);
      }
      const auto emit = [&](const Colour& colour, float lift, uint32_t picture = 0, float uv_scale = 1.0f) {
        if (!Shows(colour)) {
          return;
        }
        GroundEmitter& emitter = emitters.emplace_back();
        emitter.picture = picture;
        std::ranges::copy(colour, emitter.scale);
        for (size_t k = 0; k < corners.size(); ++k) {
          const float* const position = &positions[size_t(corners[k]) * 3];
          std::copy_n(position, 3, emitter.corners[k]);
          emitter.corners[k][1] += lift;
          emitter.uvs[k][0] = (position[0] / width + 0.5f) * kPictureRepeats * uv_scale;
          emitter.uvs[k][1] = (position[2] / width + 0.5f) * kPictureRepeats * uv_scale;
        }
      };
      emit(cell.plain, kLowLift);
      emit(cell.long_grass, kLongGrassLift);
      for (size_t k = 0; k < cell.pictures; ++k) {
        const GroundLook& look = surfaces.looks[cell.pictured[k].look];
        Colour colour{};
        Add(colour, look.glow, cell.pictured[k].share);
        emit(colour, kLowLift, static_cast<uint32_t>(look.glow_layer), look.uv_scale);
      }
    }
  }
  return emitters;
}

}  // namespace detip::native::render::terrain
