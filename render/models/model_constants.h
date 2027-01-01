#pragma once

// A model draw's shader constants (model_work.h ModelConstants), filled on the render thread: what every draw of the
// work shares once, then each draw's material with its textures by role. Ported from the old game's
// native/scene/model_constants.h.

#include <array>

#include "render/models/model_work.h"
#include "render/textures/texture_binding.h"

namespace detip::native::render::frame {

struct FrameContext;

}  // namespace detip::native::render::frame

namespace detip::native::render::models {

// A draw's eight textures as bound for it (model_work_frame.cpp), in its material's order.
using DrawTextures = std::array<TextureBinding, kModelTextures>;

// The rows every draw of the work shares: its light and whether it receives the sun's shadow.
void FillWorkConstants(const frame::FrameContext& context, const ModelWork& work, ModelConstants& constants);

// A room's bits of the models' flags (kModelFlagSpot to kModelFlagProjector1): which lights shine, with their shadows
// and projected textures; 0 for an instance lit by the sun.
uint32_t RoomLightFlags(const ModelRoomLights& room);

// The roles a material's textures play when all of them are there, a bit for each ModelRole.
uint32_t RolesOf(const PixelMaterial& material);

// A draw's own rows over them: its matrix through the pass' view, its material's switches and textures, skinning, fur,
// displacement, blend weights and UV animation.
void FillDrawConstants(const frame::FrameContext& context, const ModelWork& work, const ModelDraw& draw, const DrawTextures& textures, ModelConstants& constants);

// After it, whether the draw is a plain one (render_model_plain.hlsl), which every pixel it covers keeps: opaque, its
// textures never see through enough for its alpha test, with no clip planes, lit by the sun alone and in its own colours.
bool DrawsPlain(const ModelWork& work, const ModelDraw& draw, const DrawTextures& textures, const ModelConstants& constants);

// After it for a draw in a mod's coat (coat_look.h): the light's highlight is on it whatever its own material does with one, and
// a coat of metal mirrors in the place of the model's own reflection.
void FillCoatedMaterial(bool metal, ModelConstants& constants);

}  // namespace detip::native::render::models
