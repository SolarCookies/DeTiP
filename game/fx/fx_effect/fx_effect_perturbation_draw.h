#pragma once

// fx effects, native: the perturbation family's draw (docs/native_device_draw.md, "The perturbation family"): the heat
// and water distortion of the flat effects (effectPerturbation), of the emitters' distortion particles
// (fxNextGenParticleDrawPerturbation) and of the wake (effectPinataWake). Each reads the scene's colour moved by a
// normal map and draws through the game's device by hand, with the flat distortion shaders.

#include <cstdint>

#include "game/fx/fx_types.h"
#include "game/render/render_device_draw.h"

namespace detip::native::fx {

// The perturbation flags the draw reads: drawn on the screen (the size a share of it, at the effect's position), a
// billboard facing the camera, or a quad along the effect's velocity; else a quad on the ground.
inline constexpr uint32_t kPerturbationBillboard = 4;
inline constexpr uint32_t kPerturbationAlignVelocity = 8;

// effectPerturbation::setTexturesAndShaders(tex0, tex2, screen) (sub_82218690): the distortion map on s0 and the colour
// texture (when given) on s2, each bound only when it differs from the one bound last; the screen space shaders or the
// world ones, set only when they change.
void effectPerturbation__setTexturesAndShaders(db::dbTexture_s* perturbationTexture, db::dbTexture_s* colourTexture, uint32_t screen);

// effectPerturbation::drawWithPredication(primitive, count, vertices) (sub_822184B0): `count` vertices of the flat
// effects' kind drawn, PS c5 the u clamp of the whole screen. The console drew once per predication tile, clamping u to
// the tile; natively the frame is never tiled, so it draws once.
void effectPerturbation__drawWithPredication(uint32_t primitive, uint32_t count, const render::renderPos3UvColour2_s* vertices);

// effectPerturbation::drawScreenAlignedWriteOne(cursor, pos, size, scale, colour0, colour1) (sub_82218110) and
// drawAlignVelocityWriteOne(cursor, pos, velocity, size, scale, colour0, colour1) (sub_82217D08): a quad of four
// vertices written at *cursor, which moves past them: one facing the main camera, reaching `size` each way across and
// `size * scale` each way up, or one along the velocity (`size * scale` each way) and `size` each way across the view.
void effectPerturbation__drawScreenAlignedWriteOne(render::renderPos3UvColour2_s** cursor, const ml::mlVec* pos, float size, float scale, uint32_t colour0, uint32_t colour1);
void effectPerturbation__drawAlignVelocityWriteOne(render::renderPos3UvColour2_s** cursor, const ml::mlVec* pos, const ml::mlVec* velocity, float size, float scale, uint32_t colour0, uint32_t colour1);

}  // namespace detip::native::fx
