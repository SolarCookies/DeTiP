#pragma once

// The fur physics prepass (docs/re/fur.md 6, docs/native_device_draw.md, Fur physics). On the console a furry model's
// prepass vertex shaders wrote one simulated hair tip per vertex with memexport before the model drew; its fur shells
// then stood between each skinned root and its tip. Natively the game's prepass walk (game/scenegraph/
// scenegraph_render.cpp, scenegraphDrawFurPhysicsPrepass) builds one FurPhysicsWork per instance, a dispatch per fur
// geometry node, added with the opaque job's records; the renderer records its compute work before the frame's passes
// (Work::RecordCompute), so every shell of the frame reads this frame's tips. A device without compute (the OpenGL 3.3
// tier) records none, and the shells stand along the normals as the game drew them without valid tips.
//
// The tips are a pair of buffers per vertex buffer node of an instance, a float4 a vertex in the world: the one written
// this frame and the one written the frame before, swapped by the captured state's toggle (the console's inst[84] and
// inst[85]). They never feed the game's simulation.

#include <array>
#include <cstdint>
#include <vector>

#include "render/models/model_work.h"
#include "render/render_frame.h"
#include "render/render_types.h"

namespace detip::native::render::models {

// One fur geometry node's prepass: the tips of the vertices its triangles name.
struct FurPhysicsDispatch {
  BufferId vertices;             // the vertex buffer node's vertices (NativeVertex) as the prepass technique reads them
  BufferId indices;              // the node's triangle list, 16 bit indices
  uint32_t index_count = 0;
  BufferId previous;             // last frame's tips
  BufferId tips;                 // this frame's, written
  ModelSkinning skinning = ModelSkinning::kNone;
  uint32_t first_bone = 0;       // into FurPhysicsWork::bones, in bones
  uint32_t bone_count = 0;
  uint32_t bone_influences = 0;
  // The blend shapes: the node's deltas, every target's float3 a vertex one target after another, and the targets the
  // instance's unit sorted to the front with their weights (as the main walk's BlendShapes).
  BufferId deltas;
  uint32_t vertex_count = 0;
  uint32_t blend_count = 0;
  std::array<uint32_t, kMaxBlendTargets> blend_targets{};
  std::array<float, kMaxBlendTargets> blend_weights{};
  float length = 0.0f;  // the hair length L (VS c5.z)
  float anchor = 0.0f;  // the anchor's distance along the normal (c253.x)
  float reach = 0.0f;   // the farthest a tip strays from the anchor, in the world (c253.y)
  float keep = 0.0f;    // the share of last frame's tip the target keeps: the stiffness K, 1 while paused
};

class FurPhysicsWork final : public Work {
 public:
  float world[4][4] = {{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}};  // the model's basis
  std::vector<FurPhysicsDispatch> dispatches;
  std::vector<float> bones;  // 12 floats a bone, as ModelWork::bones
  uint32_t palette_base = 0;

  // Nothing is drawn in the pass: the work is all compute.
  bool Record([[maybe_unused]] frame::FrameContext& context) const override { return true; }
  void RecordCompute(frame::FrameContext& context) const override;  // model_fur_physics.cpp
};

// Whether the prepass wrote these tips this frame, so a shell may draw to them (the GPU side of the game's VS b0).
bool FurTipsWritten(frame::FrameContext& context, BufferId tips);

}  // namespace detip::native::render::models
