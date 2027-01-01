#pragma once

// The frame's emitters (docs/native_sdl_raytracing.md 18 and 19): every triangle of the ray scene's glowing draws
// (RayMesh::glows: an emissive texture, a pinata's shine, the white light test's logo), of the glowing draws the ray scene
// does not hold (the cursor's tops), of the glowing particles' quads and of the mods' glowing ground
// (docs/native_fabric_packets.md 4.8), each with the light its own texels give, so the
// ray traced lights and the bounce light the scene from the glowing texels themselves rather than from a point and a
// reach the game's data gives.
//
// Each frame, once the ray scene is built (RayScene::Build), on the GPU:
//
// 1. RayEmitterBuildCS (shaders/render_ray_emitters.hlsl), a dispatch a glowing mesh and a thread a triangle: its three
//    corners in the world (from the mesh's vertices, or a posed mesh's positions of this frame), their UVs in the
//    emissive texture's set, and its power, its area times the brightness of the texels it covers (its texture read at
//    16 points over it, at the level that covers the triangle). The glowing textures are small copies in a texture
//    array of their own (RayTextureArray, 128 texels square, with their levels), so a ray query shader reads a glowing
//    point's own colour.
// 2. RayEmitterQuadCS (shaders/render_ray_emitter_quads.hlsl), one dispatch: the glowing particles' quads the frame
//    keeps (the brightest and largest, at most kMostGlowQuads), two triangles each that glow all round, their power read
//    from the particle's texture the same way. A second one for the ground's quads when a mod's ground glows; they
//    are made and uploaded only when the ground changed.
// 3. RayEmitterScanCS, one thread group: the powers summed into a running total (a cumulative distribution), so a
//    shader picks a triangle in proportion to its power by a binary search (shaders/render_ray_emit.hlsli).
//
// A triangle whose texels are all dark has no power and is never picked. Its light at a point of it is the texture
// there times the draw's scale, the same light the G-buffer's emissive shows there (without the vertex colours), or the
// light the particle adds to the picture there.
//
// Render thread only. Nothing here reaches the game.

#include <cstdint>
#include <vector>

#include "render/raytracing/ray_scene.h"
#include "render/raytracing/ray_texture_array.h"
#include "render/rhi/rhi.h"

namespace detip::native::render {

namespace frame {
class FrameTextures;
}

namespace models {
class ModelBuffers;
}

namespace raytracing {

// How bright an emitter's light is against its texel's colour at the ray traced options' Normal: the light a white
// texel gives as a light's radiance, in the game's light (a surface facing a hemisphere of it is lit as by a sun of 1).
constexpr float kEmitterGain = 10.0f;
// The same for the mods' glowing ground: a wide patch of it gives what it shows and no more. kEmitterGain makes up for how
// little of a room a strip or a flame fills; ground fills a great part of it, and at that gain it lit what flew high over
// it brighter than itself.
constexpr float kGroundGain = 1.0f;
// The nearest an emitter's light is measured from (world units): a surface against a glowing triangle is lit as at this
// distance, not without bound.
constexpr float kEmitterNearest = 0.5f;

// What the shaders that pick emitters bind (render_ray_emit.hlsli): the triangles, the cumulative powers and the
// glowing textures, and how many triangles there are. A frame with none still has the buffers (their header says none),
// so a shader that may pick binds them alike; null buffers only when they could not be made.
struct FrameEmitters {
  const rhi::Buffer* triangles = nullptr;
  const rhi::Buffer* powers = nullptr;
  rhi::TextureBinding textures;
  uint32_t count = 0;
};

class RayEmitters {
 public:
  // Render thread, outside every pass, once `scene` is built from `gather` this frame: the glowing meshes' and particles'
  // triangles written and their powers summed. False when there is none (or the shaders cannot be had); emitters() then
  // holds no triangle.
  bool Build(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, frame::FrameTextures& textures, const RayGather& gather, const RayScene& scene);
  const FrameEmitters& emitters() const { return frame_; }

  // Every buffer and texture let go (ray tracing turned off, or the device stops).
  void Clear();

 private:
  // One glowing mesh's dispatch: the mesh, where its positions are read from, and its texture's layer
  // (kEmitterNone for none).
  struct Job {
    const RayMesh* mesh = nullptr;
    RaySource source;
    uint32_t first = 0;
    uint32_t triangles = 0;
    uint32_t layer = 0;
  };
  // A glowing particle's quad as RayEmitterQuadCS reads it (shaders/render_ray_emitter_quads.hlsl): its corners, their
  // UVs, its scale, and its texture's layer with its triangles' flags.
  struct QuadRow {
    float corners[4][3];
    float uvs[4][2];
    float scale[3];
    uint32_t layer_flags;
  };
  static_assert(sizeof(QuadRow) == 96);

  // The ground's quads and what they were made from.
  struct GroundQuads {
    uint64_t fields = 0;  // the serials
    uint64_t maps = 0;
    uint64_t looks = 0;
    rhi::BufferPtr rows;     // QuadRow
    uint32_t capacity = 0;   // quads
    uint32_t count = 0;
    bool made = false;
  };

  bool Ensure(rhi::Device* device, uint32_t triangles);
  // The layer holding a glowing texture, blitted in now when none does and the frame may take another
  // (kNewTexturesPerFrame); false when it cannot be had this frame.
  bool LayerOf(rhi::CommandList* commands, frame::FrameTextures& textures, const TextureRef& ref, uint32_t* layer);
  // A glowing mesh's job, its triangles from `total` on; false when it cannot be had this frame (its textures not in
  // yet, or the frame's emitters full).
  bool AddJob(rhi::CommandList* commands, frame::FrameTextures& textures, const RayMesh& mesh, const RaySource& source, uint32_t& total);
  // The particles' quads the frame keeps, the brightest and largest, written into quad_rows_ with their textures' layers.
  void PickQuads(rhi::CommandList* commands, frame::FrameTextures& textures, const RayGather& gather);
  // The glowing ground's quads in ground_, made again when the ground changed; how many there are.
  uint32_t GroundQuadsOf(rhi::CommandList* commands, rhi::Device* device, const RayGround& ground);

  rhi::Device* device_ = nullptr;
  RayTextureArray textures_;
  rhi::BufferPtr triangles_;
  rhi::BufferPtr powers_;
  rhi::BufferPtr no_positions_;  // what a static mesh's positions slot holds (it reads its own vertices)
  rhi::BufferPtr quads_;         // the particles' quads (QuadRow)
  GroundQuads ground_;
  uint32_t capacity_ = 0;        // triangles
  std::vector<Job> jobs_;
  std::vector<const RayGlowQuad*> picked_;
  std::vector<QuadRow> quad_rows_;
  uint32_t new_textures_ = 0;  // blitted in this frame
  FrameEmitters frame_;
  bool logged_ = false;
  bool full_logged_ = false;
};

}  // namespace raytracing
}  // namespace detip::native::render
