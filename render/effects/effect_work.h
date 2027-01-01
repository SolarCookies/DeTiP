#pragma once

// The particles' draws in a pass (docs/native_renderer.md 3.9, docs/re/effects.md 3.4 to 3.8): what the game drew
// inline on its main device for the fxNextGen emitters (fxEmitterGroupDraw) as one record of the pass, in the game's
// order. A draw names its program (the game's vertex and pixel shader pair, shaders/render_effects.hlsl), its whole
// draw state, its constants and a run of the record's vertices, which the game built on the CPU each frame
// (BeginVertices, DrawVerticesUP) and the record carries.

#include <array>
#include <cstdint>
#include <vector>

#include "render/render_frame.h"
#include "render/render_types.h"

namespace detip::native::render::effects {

// The shader pairs (shaders/render_effects.hlsl).
enum class EffectProgram : uint8_t {
  kSprite,              // SpriteBillboardVS / SpritePS: render type 0 (VS 0x82BF2664, PS 0x82BF4070)
  kSpriteOriented,      // SpriteOrientedVS / SpritePS: render type 2 (VS 0x82BF2654)
  kSpriteMask,          // SpriteBillboardMaskVS / SpriteMaskPS: type 0 with the emitter's mask (VS 0x82BF2684, PS 0x82BF4080)
  kSpriteOrientedMask,  // SpriteOrientedMaskVS / SpriteMaskPS: type 2 with the mask (VS 0x82BF2674)
  kSpriteLit,           // SpriteBillboardLitVS / SpriteLitPS: render type 1 (VS 0x82BF2644, PS 0x82BF4060)
  kSpriteOrientedLit,   // SpriteOrientedLitVS / SpriteLitPS: render type 3 (VS 0x82BF2634)
  kColour,              // EffectColourVS / EffectColourPS: a triangle particle, render type 6 (VS 0x82BF2384, PS 0x82BF3E20)
  kCount,
};

// The sprites' quads come four vertices a quad and are drawn through the renderer's own index list; triangles three a
// triangle.
enum class EffectTopology : uint8_t { kQuadList, kTriangleList };

// One vertex of a sprite (g_declSprite24 and g_declSprite32 in host form: the halves widened to floats, the DEC3N rows
// unpacked): the corner and uv every sprite has, the centre in view space (w the mask's scale, 1 / the emitter's mask
// radius, or 0), the colour as the bytes red, green, blue, alpha, then the billboard's roll or the oriented sprite's
// three rows (corner_view.x = dot(corner, row0) and so on).
struct SpriteVertex {
  float corner[2];
  float uv[2];
  float centre[4];
  uint8_t colour[4];
  float angle;
  float rows[3][3];
};
static_assert(sizeof(SpriteVertex) == 76, "SpriteVertex must match the input layout");

// One vertex of a triangle particle (g_declPos3Colour): its position in the particle's space and its colour bytes.
struct ColourVertex {
  float position[3];
  uint8_t colour[4];
};
static_assert(sizeof(ColourVertex) == 16, "ColourVertex must match the input layout");

// g_Flags.x bits.
constexpr uint32_t kFlagReversedDepth = 1;  // set by the renderer from the pass' view
constexpr uint32_t kFlagAlphaTest = 2;      // the fixed function alpha test, GREATER than alpha_reference.x
constexpr uint32_t kFlagAlphaToMask = 4;    // alpha to mask, the control byte in flags[1] (fxNextGen flag 0x40000)

// EffectConstants (shaders/render_effects.hlsl, b0 space 4), field for field. Matrices are the game's constant rows
// (register i is row i, the transpose of the D3DX matrix).
struct EffectConstants {
  float projection[4][4];             // the sprites' VS c4..c7: transpose(the effect camera's projection)
  float world_view_projection[4][4];  // the triangles' VS c0..c3: transpose(world * view * projection)
  float emitter_centre_view[4];       // the mask sprites' VS c0: the emitter's base in view space
  float lit_sun_direction[4];         // the lit sprites' PS c1 to c5: the sun turned into view space,
  float lit_sun_colour[4];            // its colour, the ambient, the half vector, the specular colour and power
  float lit_ambient[4];
  float lit_half_vector[4];
  float lit_specular[4];
  float alpha_reference[4];           // x: kept above (GREATER)
  uint32_t flags[4];                  // x: kFlag* bits; y: the alpha to mask control byte
  uint32_t texture_borders[2][4];     // x: each texture's border mode (frame::BorderMode), filled by the renderer
};
static_assert(sizeof(EffectConstants) == 288, "EffectConstants must match the shader's constant buffer");

struct EffectDraw {
  EffectProgram program = EffectProgram::kSprite;
  EffectTopology topology = EffectTopology::kQuadList;
  uint32_t first_vertex = 0;  // in the record's sprite or colour vertices, by the program
  uint32_t vertex_count = 0;
  BlendState blend;
  DepthState depth;
  std::array<TextureRef, 2> textures{};  // s0 and s1 of the game's draw
  EffectConstants constants{};
};

class EffectWork final : public Work {
 public:
  bool Record(frame::FrameContext& context) const override;  // effect_work_frame.cpp
  // Every draw a particle's (the Deferred Pass option's Particles).
  uint32_t DrawGroups() const override { return draws.empty() ? 0 : kDrawGroupParticles; }
  // The glowing particles' quads (effect_work_rays.cpp): each quad of a draw that adds its light to the picture, in the
  // world through the pass's camera, with its texture, its colour and its size.
  void GatherGlow(raytracing::RayGather& gather, const View& view) const override;

  std::vector<EffectDraw> draws;  // in the game's order
  std::vector<SpriteVertex> sprite_vertices;
  std::vector<ColourVertex> colour_vertices;
};

}  // namespace detip::native::render::effects
