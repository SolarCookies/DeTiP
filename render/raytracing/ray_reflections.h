#pragma once

// Ray traced reflections (docs/native_sdl_raytracing.md 16, stage R9): reflections traced from the pixel a draw colours,
// through the frame's ray scene (ray_scene.h), by fragment shaders that trace rays:
//
// * the water (render_terrain.hlsl TerrainWaterRayPS): its mirrored ray traced in place of the screen space trace, the
//   screen's colour kept where what it hits shows on the screen, the hit's own colour lit by the sun elsewhere;
// * with All, every surface that reads the game's environment cube (render_model.hlsl ModelGBufferReflectPS for the
//   deferred renderer's fill, ModelReflectPS for what it draws forward): the reflection traced in the cube's place, the
//   cube kept for a ray that hits nothing.
//
// The renderer keeps the frame's structures here once its ray scene is built (KeepReflections); the draws that reflect
// read them (FrameReflectionsOf) and bind them after their own textures (BindReflections). Render thread only. Nothing
// here reaches the game, so replays cannot see it.

#include "render/render_quality.h"
#include "render/rhi/rhi.h"

namespace detip::native::render {

namespace frame {
struct FrameContext;
}

namespace raytracing {

class RayScene;

// What the frame's reflecting draws trace through: the top level structure and what a ray query shader binds beside it
// (render_ray_common.hlsli), and what reflects. Null top: nothing traces this frame.
struct FrameReflections {
  quality::RayReflections mode = quality::RayReflections::kOff;
  const rhi::AccelerationStructure* top = nullptr;
  rhi::TextureBinding atlas;
  const rhi::Buffer* materials = nullptr;
  const rhi::Buffer* uvs = nullptr;

  // Whether the water traces its reflection, and whether the shiny surfaces do.
  bool water() const { return top != nullptr && mode != quality::RayReflections::kOff; }
  bool surfaces() const { return top != nullptr && mode == quality::RayReflections::kAll; }
};

// A test's view of the traced reflections alone (DETIP_REFLECT_VIEW=1): the water shows what its rays bring back, blue
// where they hit nothing.
bool ReflectView();

// The frame's reflections, or none (no ray scene this frame, or the option off).
const FrameReflections& FrameReflectionsOf(const frame::FrameContext& context);

// The renderer, once the frame's ray scene is built: what the frame's draws reflect through. Nothing is kept when the
// scene has no top level structure or the option is off.
void KeepReflections(frame::FrameContext& context, const RayScene& scene, quality::RayReflections mode);

// A reflecting draw's ray scene bound in its render pass: the material rows and triangle UVs at the fragment storage
// slots from `first_storage`, the top level structure after them. The texture array goes in the draw's own texture slot.
void BindReflections(rhi::CommandList* commands, const FrameReflections& reflections, uint32_t first_storage);

}  // namespace raytracing
}  // namespace detip::native::render
