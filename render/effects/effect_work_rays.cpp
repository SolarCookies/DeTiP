// The glowing particles as emitters of the ray traced lights and the bounce (effect_work.h, raytracing/ray_emitters.h,
// docs/native_sdl_raytracing.md 19): the quads of the draws that add their light to the picture (flames, sparks, glows),
// placed as the sprites' vertex shaders place them (shaders/render_effects.hlsl) and taken back to the world.

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

#include "render/effects/effect_work.h"
#include "render/raytracing/ray_scene.h"
#include "render/render_matrix.h"

namespace detip::native::render::effects {

namespace {

// Whether a draw's particles add their light to the picture: an unlit, textured sprite blended over the scene with the
// scene kept whole (the destination's factor one), its source scaled by its alpha or taken as it is. The lit sprites
// (smoke, leaves, dust the sun lights) and the triangle particles glow not.
bool Glows(const EffectDraw& draw) {
  switch (draw.program) {
    case EffectProgram::kSprite:
    case EffectProgram::kSpriteOriented:
    case EffectProgram::kSpriteMask:
    case EffectProgram::kSpriteOrientedMask: break;
    default: return false;
  }
  const BlendState& blend = draw.blend;
  const bool adds = blend.enable && blend.op == BlendOp::kAdd && blend.dst == Blend::kOne && (blend.src == Blend::kSrcAlpha || blend.src == Blend::kOne);
  return adds && draw.topology == EffectTopology::kQuadList && draw.textures[0].texture;
}

// How much light a glowing particle casts against what it adds to the picture: a flame is drawn as a few sprites, each a
// thin, faint slice of its glow, so the light it casts is taken at this many times their sum. A lantern's flame then
// lights the ground round it about as far as the game's own light for it reached (a radius of 33 units,
// docs/native_deferred.md 11.12).
constexpr float kParticleGlow = 4.0f;

bool Oriented(EffectProgram program) { return program == EffectProgram::kSpriteOriented || program == EffectProgram::kSpriteOrientedMask; }

// A sprite's corner in the camera's space, as SpriteBillboardVS (the corner turned by the roll) or SpriteOrientedVS (the
// corner through the sprite's own rows) places it.
void ViewCorner(const SpriteVertex& v, bool oriented, double out[3]) {
  const double cx = v.corner[0];
  const double cy = v.corner[1];
  if (oriented) {
    for (int axis = 0; axis < 3; ++axis) {
      out[axis] = cx * v.rows[axis][0] + cy * v.rows[axis][1] + v.centre[axis];
    }
    return;
  }
  const double s = std::sin(double(v.angle));
  const double c = std::cos(double(v.angle));
  out[0] = cx * c - cy * s + v.centre[0];
  out[1] = cx * s + cy * c + v.centre[1];
  out[2] = v.centre[2];
}

}  // namespace

void EffectWork::GatherGlow(raytracing::RayGather& gather, const View& view) const {
  // The camera's space back to the world: the inverse of the pass's view (the game's row vector order).
  double rows[4][4];
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      rows[r][c] = view.view.m[r][c];
    }
  }
  float to_world[4][4];
  if (!InvertRows(rows, to_world)) {
    return;
  }
  for (const EffectDraw& draw : draws) {
    if (!Glows(draw) || size_t(draw.first_vertex) + draw.vertex_count > sprite_vertices.size()) {
      continue;
    }
    const bool oriented = Oriented(draw.program);
    // Blended by its alpha, a particle adds its texels times their alpha times its colour times its own alpha; blended
    // as it is, its texels times its colour.
    const bool by_alpha = draw.blend.src == Blend::kSrcAlpha;
    for (uint32_t quad = 0; quad + 4 <= draw.vertex_count; quad += 4) {
      raytracing::RayGlowQuad glow;
      glow.texture = draw.textures[0];
      glow.texel_alpha = by_alpha;
      float colour[4] = {};
      for (uint32_t k = 0; k < 4; ++k) {
        const SpriteVertex& v = sprite_vertices[draw.first_vertex + quad + k];
        double corner[3];
        ViewCorner(v, oriented, corner);
        for (int axis = 0; axis < 3; ++axis) {
          glow.corners[k][axis] = float(corner[0] * to_world[0][axis] + corner[1] * to_world[1][axis] + corner[2] * to_world[2][axis] + to_world[3][axis]);
        }
        glow.uvs[k][0] = v.uv[0];
        glow.uvs[k][1] = v.uv[1];
        for (int c = 0; c < 4; ++c) {
          colour[c] += float(v.colour[c]) * (1.0f / (4.0f * 255.0f));
        }
      }
      const float alpha = by_alpha ? colour[3] : 1.0f;
      for (int c = 0; c < 3; ++c) {
        glow.scale[c] = colour[c] * alpha * kParticleGlow;
      }
      // Its size and brightness: its area (the parallelogram its first three corners span) times its colour's.
      const float* p0 = glow.corners[0];
      const float* p1 = glow.corners[1];
      const float* p3 = glow.corners[3];
      const float a[3] = {p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]};
      const float b[3] = {p3[0] - p0[0], p3[1] - p0[1], p3[2] - p0[2]};
      const float across[3] = {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
      const float area = std::sqrt(across[0] * across[0] + across[1] * across[1] + across[2] * across[2]);
      glow.score = area * (0.299f * glow.scale[0] + 0.587f * glow.scale[1] + 0.114f * glow.scale[2]);
      if (glow.score > 0.0f) {
        gather.AddGlowQuad(glow);
      }
    }
  }
}

}  // namespace detip::native::render::effects
