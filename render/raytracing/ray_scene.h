#pragma once

// The scene as ray queries see it (docs/native_sdl_raytracing.md 5, 10 and 11, stages R4 and R5): a top level structure
// built each frame from the opaque pass' records (Work::GatherRays), which the ray traced passes trace through, over
// bottom levels of three kinds:
//
// * Static meshes (placed by the instance's world matrix alone, or a rigid bone): one bottom level a mesh, built the
//   first frame it is drawn and compacted a few frames later.
// * Posed meshes (skinned by weights, moved by blend shapes, or rewritten by the CPU every tick: the membranes): a
//   compute pass (render_ray_skin.hlsl RaySkinCS) writes the frame's positions, and an updatable bottom level of their
//   own is refitted to them each frame and rebuilt every so often. One a mesh's nth instance of the frame, so two
//   pinatas of a kind each have theirs.
// * The ground: the garden's 129 by 129 grid with the field's heights, built again when the ground is dug.
//
// Alpha tested surfaces (foliage, grass cards) are non opaque geometry; their candidate hits are kept or passed over by
// the material table (a row an instance: render_ray_common.hlsli), whose UVs a compute pass takes from the mesh once
// (RayUvCS) and whose textures are small copies in a texture array, blitted from the installed texture's level nearest
// 64 texels. Only on a device with ray queries, and only while ray tracing is on (Renderer::SetRayTracing); otherwise
// none of it runs and nothing is made.
//
// The check (DETIP_RAY_CHECK=<frames>, a test's switch): every so many frames a compute pass traces a ray from the
// camera through each point of a grid over the frame and compares where it hits with the depth the opaque step
// rasterised there (the G-buffer fill and the forward draws after the lighting); the counts are logged once the frame
// has been shown.

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "render/raytracing/ray_texture_array.h"
#include "render/render_types.h"
#include "render/rhi/rhi.h"

namespace detip::native::render {

namespace frame {
struct FrameContext;
class FrameTextures;
}

namespace models {
class ModelBuffers;
}

namespace terrain {
struct FieldImages;
struct GroundSurfaces;
}

namespace raytracing {

// What a mesh's draw does (RayMesh::traits): its pixels are cut by a texture's alpha (the opaque pass' alpha test, or
// alpha to mask), it is placed by a rigid bone, or it is posed (skinned by weights or moved by blend shapes). The check
// names them.
constexpr uint8_t kRayTraitAlphaTexture = 1;
constexpr uint8_t kRayTraitAlphaToMask = 2;
constexpr uint8_t kRayTraitRigid = 4;
constexpr uint8_t kRayTraitPosed = 8;

// A top level instance's mask (rhi::RayInstance::mask): drawn by the opaque step (what the view shows), cast into the
// shadow passes (what the game lets cast a shadow; the ray traced sun traces only these, so the sun's shadows fall from
// what the game's own fall from), or the ground (which the occlusion of the ground's own points leaves out, so its
// bumps do not shade it).
constexpr uint8_t kRayMaskView = 1;
constexpr uint8_t kRayMaskCaster = 2;
constexpr uint8_t kRayMaskGround = 4;

// The blend shape targets the posing reads (the heaviest; render_ray_skin.hlsl has seven slots beside the vertices).
constexpr uint32_t kRayBlendTargets = 7;

// A mesh a record draws, for the frame's top level structure: its vertices (models::NativeVertex, its position the first
// three floats) and its 16 bit triangle list, and the instance's row major object to world matrix (rhi::RayInstance).
struct RayMesh {
  BufferId vertices;
  BufferId indices;
  uint32_t index_count = 0;
  float transform[3][4] = {};
  uint8_t traits = 0;
  uint8_t mask = kRayMaskView;  // set by RayGather::Add

  // Posed (kRayTraitPosed): how the vertices are skinned (models::ModelSkinning, its bone influences and the palette's
  // first register), the palette's bones in RayGather::bones (12 floats a bone), and the blend shape targets.
  uint32_t skinning = 0;
  uint32_t influences = 0;
  uint32_t palette_base = 0;
  uint32_t bones_at = 0;
  uint32_t bone_count = 0;
  std::array<BufferId, kRayBlendTargets> blend_targets{};
  float blend_weights[kRayBlendTargets] = {};
  uint32_t blend_count = 0;

  // Alpha tested (kRayTraitAlphaTexture or kRayTraitAlphaToMask): the texture the opaque pass' alpha is read from, the
  // channel and UV set it is read with, and the reference a texel's alpha must reach.
  TextureRef alpha_texture;
  uint8_t alpha_channel = 3;
  uint8_t alpha_uv_set = 0;
  float alpha_reference = 0.5f;

  // The texture whose average colour stands for the surface's in the light a bounce ray brings back off it
  // (docs/native_sdl_raytracing.md 13): the draw's albedo. None: a mid grey. And what its vertex colours multiply that
  // colour by on average (docs/native_sdl_raytracing.md 14.4): without an albedo, the surface's colour is this alone.
  TextureRef albedo_texture;
  float albedo_tint[3] = {1.0f, 1.0f, 1.0f};
  // The white light test's emitter (render/render_quality.h LightTest): its surface's colour for the bounce is black.
  bool emits_albedo = false;

  // A glowing draw (docs/native_sdl_raytracing.md 18): the texture its glow is read from (its emissive texture, the
  // light test's logo's albedo) and the UV set it is read with, and what scales it, each channel. ray_emitters.h makes its
  // triangles emitters of the ray traced lights. No texture: the draw does not glow, unless it glows plain, in
  // its scale's colour alone (the cursor's tops, which have no texture: docs/native_sdl_raytracing.md 19).
  TextureRef emissive_texture;
  uint8_t emissive_uv_set = 0;
  float emissive_scale[3] = {1.0f, 1.0f, 1.0f};
  bool emits_plain = false;

  bool glows() const { return emissive_texture.texture || emits_plain; }
};

// A glowing particle's quad, an emitter of the ray traced lights and the bounce though the ray scene does not hold it
// (docs/native_sdl_raytracing.md 19): its corners in the world in order round it, their UVs in its texture, what its
// texels are scaled by (the particle's colour, and its alpha where it is blended by it), whether its light is its texels'
// times their alpha, and how much light it gives for the frame's choice of the brightest and largest (its area times its
// scale's brightness). It glows all round.
struct RayGlowQuad {
  float corners[4][3] = {};
  float uvs[4][2] = {};
  float scale[3] = {};
  TextureRef texture;
  bool texel_alpha = false;
  float score = 0.0f;
};

// Where a mesh of the frame's top level is read from this frame (RayScene::Source): its own vertex buffer (a static
// mesh, models::NativeVertex) or its posed positions in the frame's positions buffer (12 bytes a vertex from
// `first_vertex`). Null positions: the mesh is not in this frame's top level.
struct RaySource {
  const rhi::Buffer* positions = nullptr;
  uint32_t first_vertex = 0;
  bool posed = false;
};

// The garden's ground as a record draws it (terrain::TerrainWork): its field, the height decode (72, 31, the flat border's
// start, 1 / width), the grid's side, and the mods' surfaces on it, null for none.
struct RayGround {
  std::shared_ptr<const terrain::FieldImages> fields;
  std::shared_ptr<const terrain::GroundSurfaces> surfaces;
  float height_decode[4] = {};
  float width = 0.0f;
};

// The meshes the records of a frame hand over (Work::GatherRays): the opaque step's, then the shadow passes' casters
// (BeginCasters), which bring what casts a shadow into the view from outside it (a tree behind the camera). A caster
// the opaque step drew (the same triangles at the same place) is left out, the opaque step's draw of it marked as
// casting instead, and so is one a cascade before brought.
//
// Beside them, what glows but the ray scene does not hold, which only the emitters take (ray_emitters.h,
// docs/native_sdl_raytracing.md 19): glowing meshes drawn whole by no opaque record (the cursor's tops, cut by its clip
// plane), and the glowing particles' quads (Work::GatherGlow), in the world.
class RayGather {
 public:
  void Add(const RayMesh& mesh);
  // A glowing mesh the ray scene does not hold (RayMesh::glows): an emitter only, neither seen nor casting.
  void AddGlowMesh(const RayMesh& mesh) { glow_meshes_.push_back(mesh); }
  void AddGlowQuad(const RayGlowQuad& quad) { glow_quads_.push_back(quad); }
  // From here on the meshes added are the shadow passes' casters.
  void BeginCasters();
  bool casters() const { return casters_; }
  // The palette of a posed mesh, copied in: where it starts (RayMesh::bones_at).
  uint32_t AddBones(std::span<const float> rows) {
    const uint32_t at = uint32_t(bones_.size() / 12);
    bones_.insert(bones_.end(), rows.begin(), rows.end());
    return at;
  }
  void SetGround(const RayGround& ground) {
    if (!ground_.fields) {
      ground_ = ground;
    }
  }
  // The game's fade of the ground's sun shadow (the screen mask's, render_terrain.hlsl ScreenMaskShadow: xyz a point, w
  // the radius round it within which the shadow fades out at night; 0 by day), from the screen mask pass's ground.
  void SetShadowFade(const float fade[4]) {
    std::copy_n(fade, 4, shadow_fade_);
    has_shadow_fade_ = true;
  }
  const float* shadow_fade() const { return has_shadow_fade_ ? shadow_fade_ : nullptr; }
  std::span<const RayMesh> meshes() const { return meshes_; }
  std::span<const RayMesh> glow_meshes() const { return glow_meshes_; }
  std::span<const RayGlowQuad> glow_quads() const { return glow_quads_; }
  std::span<const float> bones() const { return bones_; }
  const RayGround& ground() const { return ground_; }
  void Clear() {
    meshes_.clear();
    glow_meshes_.clear();
    glow_quads_.clear();
    bones_.clear();
    ground_ = {};
    casters_ = false;
    has_shadow_fade_ = false;
    opaque_places_.clear();
    caster_draws_.clear();
  }

 private:
  std::vector<RayMesh> meshes_;
  std::vector<RayMesh> glow_meshes_;
  std::vector<RayGlowQuad> glow_quads_;
  bool casters_ = false;
  float shadow_fade_[4] = {};
  bool has_shadow_fade_ = false;
  std::unordered_multimap<uint64_t, uint32_t> opaque_places_;  // the opaque meshes' transforms, hashed, and their index
  std::unordered_set<uint64_t> caster_draws_;   // the casters' meshes and transforms, hashed
  std::vector<float> bones_;
  RayGround ground_;
};

class RayScene {
 public:
  // Render thread, outside every pass. The frame's structures: bottom levels made and built for static meshes seen the
  // first time (at most kBuildsPerFrame a frame, the rest left out until a later frame builds them), the posed meshes'
  // positions and refits, the ground, compactions of the static ones built a few frames ago, the material table, and
  // this frame's top level built from `gather`. False when there is no top level this frame (nothing to hold, or the
  // device has no ray queries).
  bool Build(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, frame::FrameTextures& textures, const RayGather& gather, uint64_t frame);
  // The top level structure Build made this frame, or null, and what a ray query shader binds beside it
  // (render_ray_common.hlsli): the texture array and the frame's material rows and the triangles' UVs.
  const rhi::AccelerationStructure* top() const { return top_; }
  rhi::TextureBinding atlas() const;
  const rhi::Buffer* materials() const { return materials_[material_slot_].get(); }
  const rhi::Buffer* uvs() const { return uvs_.get(); }
  // Where the gather's mesh of this index is read from this frame (RaySource), as Build placed it.
  RaySource Source(size_t mesh) const { return mesh < sources_.size() ? sources_[mesh] : RaySource{}; }

  // Render thread, outside every pass, once the opaque step has drawn: the check's compute pass, when one is due this
  // frame (DETIP_RAY_CHECK) and Build made a top level. `view` is the camera the step drew with.
  void RecordCheck(frame::FrameContext& context, const View& view, uint64_t frame);
  // Render thread, once the frame is submitted: the check's results read back and logged.
  void ReadCheck(rhi::Device* device);

  // Render thread: every structure let go (the device stops, or ray tracing was turned off), with the run's counts
  // logged when there were any.
  void Clear();

 private:
  // A mesh's bottom level structure, by its buffers.
  struct MeshKey {
    uint32_t vertices = 0;
    uint32_t indices = 0;
    uint32_t index_count = 0;
    bool operator==(const MeshKey&) const = default;
  };
  struct MeshKeyHash {
    size_t operator()(const MeshKey& key) const;
  };
  struct Bottom {
    rhi::AccelerationPtr structure;
    uint64_t built = 0;      // the frame it was built in
    uint64_t last_used = 0;  // the last frame an instance named it
    uint32_t triangles = 0;
    uint8_t traits = 0;            // the first instance's (RayMesh::traits)
    bool opaque = true;            // built without its alpha test (no UVs or texture layer for it yet)
    uint64_t input_bytes = 0;      // the vertex positions and indices it was built from
    uint64_t compacted_bytes = 0;  // 0 until it is compacted
  };
  // A posed mesh's bottom level, by its mesh and which of the frame's instances of it it is: its positions and the
  // refits since its last full build.
  struct PosedKey {
    MeshKey mesh;
    uint32_t occurrence = 0;
    bool operator==(const PosedKey&) const = default;
  };
  struct PosedKeyHash {
    size_t operator()(const PosedKey& key) const;
  };
  struct Posed {
    rhi::AccelerationPtr structure;
    uint32_t first_vertex = 0;  // its positions' place in this frame's positions buffer
    uint32_t vertex_count = 0;
    uint32_t triangles = 0;
    uint32_t refits = 0;  // since the last full build
    bool built = false;
    bool still = false;            // this frame's pose is the last one's: neither posed nor refitted
    std::vector<float> last_pose;  // the palette rows and blend weights it was last posed with
    bool opaque = true;
    uint8_t traits = 0;
    uint64_t last_used = 0;
  };
  // An alpha tested mesh's triangles' UVs in uvs_ (in triangles from its start), by its mesh and UV set.
  struct UvKey {
    MeshKey mesh;
    uint32_t uv_set = 0;
    bool operator==(const UvKey&) const = default;
  };
  struct UvKeyHash {
    size_t operator()(const UvKey& key) const;
  };
  struct UvRange {
    uint32_t at = 0;
    uint32_t triangles = 0;
    uint64_t last_used = 0;
  };
  // The ground's structure and what it was built from.
  struct Ground {
    rhi::BufferPtr positions;
    rhi::BufferPtr indices;
    rhi::AccelerationPtr structure;
    uint64_t serial = ~0ull;
    float width = 0.0f;
    float height_decode[4] = {};
  };
  // RayMaterialRow in ray_scene.cpp, as render_ray_common.hlsli reads it.
  struct MaterialRow {
    uint32_t flags = 0;
    uint32_t uvs = 0;
    uint32_t layer = 0;
    uint32_t channel = 3;
    float reference = 0.5f;
    uint32_t albedo = kGreyAlbedo;  // RGBA8, the surface's colour (RayMesh::albedo_texture's average)
    uint32_t unused[2] = {};
  };
  static constexpr uint32_t kGreyAlbedo = 0xFF808080u;
  static_assert(sizeof(MaterialRow) == 32);
  // The check of a frame, read back after it is shown, and the meshes of its instances, by id.
  struct PendingCheck {
    uint64_t frame = 0;
    uint32_t samples = 0;
    std::vector<MeshKey> meshes;
    std::vector<uint8_t> traits;  // each instance's (RayMesh::traits), kRayTraitGround for the ground
  };
  static constexpr uint8_t kRayTraitGround = 0x80;

  bool BuildStructures(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, frame::FrameTextures& textures, const RayGather& gather, uint64_t frame);
  void Evict(uint64_t frame);
  void Compact(rhi::CommandList* commands, rhi::Device* device, uint64_t frame);
  // The alpha tested mesh's material row (its UVs and texture layer made when missing); flags 0 when it cannot be had yet.
  MaterialRow AlphaRow(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, frame::FrameTextures& textures, const RayMesh& mesh, const MeshKey& key, uint64_t frame);
  // The texture array, its sampler and the first UV buffer, made once; false when they cannot be.
  bool MakeTables(rhi::CommandList* commands, rhi::Device* device);
  // Room in uvs_ for a mesh's triangles; a full buffer is made larger and its live ranges queued again.
  bool ReserveUvs(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, uint32_t triangles, uint32_t* at);
  void RunUvExtractions(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers);
  // A posed mesh's positions for this frame, given their place in the frame's positions buffer; then every one written
  // by RaySkinCS in one compute pass (false when it cannot run: the posed meshes are left out this frame).
  bool QueuePose(const models::ModelBuffers& buffers, const RayMesh& mesh, Posed& posed);
  bool RunPoses(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, const RayGather& gather, uint64_t frame);
  // The ground's structure, built when its field changed; null without one.
  const rhi::AccelerationStructure* BuildGround(rhi::CommandList* commands, rhi::Device* device, const RayGround& ground);

  rhi::Device* device_ = nullptr;
  std::unordered_map<MeshKey, Bottom, MeshKeyHash> bottoms_;
  std::unordered_map<PosedKey, Posed, PosedKeyHash> posed_;
  struct PoseJob {
    const RayMesh* mesh = nullptr;
    Posed* posed = nullptr;
  };
  std::vector<PoseJob> pose_jobs_;
  std::vector<float> scratch_pose_;
  uint32_t pose_vertices_ = 0;
  std::array<rhi::BufferPtr, 2> positions_;  // the posed meshes' positions, a buffer a frame in flight
  std::array<rhi::BufferPtr, kRayBlendTargets> no_deltas_;  // what RaySkinCS's slots without a target hold
  uint32_t positions_slot_ = 0;
  Ground ground_;

  // The material table: the frame's rows (one buffer a frame in flight), the triangles' UVs, and the texture array.
  std::vector<MaterialRow> rows_;
  std::vector<RaySource> sources_;  // the gather's meshes', by index
  std::array<rhi::BufferPtr, 2> materials_;
  uint32_t material_slot_ = 0;
  rhi::BufferPtr uvs_;
  uint32_t uv_capacity_ = 0;  // triangles
  uint32_t uv_used_ = 0;
  std::unordered_map<UvKey, UvRange, UvKeyHash> uv_ranges_;
  struct UvJob {
    BufferId vertices;
    BufferId indices;
    uint32_t at = 0;
    uint32_t triangles = 0;
    uint32_t uv_set = 0;
  };
  std::vector<UvJob> uv_jobs_;
  RayTextureArray atlas_;
  uint32_t new_layers_ = 0;  // blitted this frame
  // A top level structure for each frame in flight, so a frame never rebuilds the one the frame before still reads.
  std::array<rhi::AccelerationPtr, 2> tops_;
  const rhi::AccelerationStructure* top_ = nullptr;
  std::vector<rhi::RayInstance> instances_;
  std::vector<MeshKey> instance_meshes_;  // the mesh of each of instances_
  std::vector<uint8_t> instance_traits_;

  rhi::BufferPtr check_results_;
  PendingCheck pending_check_;
  bool check_pending_ = false;

  // The run's counts, logged by Clear.
  struct Counts {
    uint64_t frames = 0;           // frames with a top level structure
    uint64_t posed_builds = 0;
    uint64_t refits = 0;
    uint64_t still = 0;
    uint64_t ground_builds = 0;
    uint32_t most_posed = 0;       // posed instances in a frame
    uint32_t alpha_meshes = 0;     // UV ranges made
    uint32_t layers = 0;           // texture array layers filled
    uint64_t bottoms_built = 0;
    uint64_t triangles_built = 0;
    uint64_t compacted = 0;
    uint64_t compacted_from = 0;   // bytes: the vertex positions and indices the compacted ones were built from
    uint64_t compacted_to = 0;     // bytes: their compacted sizes
    uint64_t deferred_builds = 0;  // meshes left for a later frame by kBuildsPerFrame
    uint32_t most_instances = 0;
    uint32_t most_bottoms = 0;
    double build_ms = 0.0;       // the render thread's time in Build, all frames
    double most_build_ms = 0.0;  // and in its longest frame
  };
  Counts counts_;
  bool first_logged_ = false;
};

}  // namespace raytracing
}  // namespace detip::native::render
