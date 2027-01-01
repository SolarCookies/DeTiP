#include "render/raytracing/ray_emitters.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <span>

#include "render/frame/frame_textures.h"
#include "render/models/model_buffers.h"
#include "render/raytracing/ray_scene.h"
#include "render/render_log.h"
#include "render/terrain/ground_emitters.h"
#include "render/terrain/ground_surfaces.h"

namespace detip::native::render::raytracing {

namespace {

// The most emitting triangles a frame holds; a glowing mesh past them is left out.
constexpr uint32_t kMostTriangles = 1u << 18;
// The first size of the triangles' buffers; they double when a frame needs more.
constexpr uint32_t kFirstTriangles = 1u << 14;
// An emitting triangle's bytes (shaders/render_ray_emit.hlsli EmitterTriangle), and the powers' header.
constexpr uint32_t kTriangleBytes = 96;
constexpr uint32_t kPowersHeader = 16;
// The glowing textures' array: its side, layers and levels, and the new textures one frame blits in.
constexpr uint32_t kTextureSide = 128;
constexpr uint32_t kTextureLayers = 128;
constexpr uint32_t kTextureLevels = 8;
constexpr uint32_t kNewTexturesPerFrame = 8;
// The compute entries' threads (shaders/render_ray_emitters.hlsl, render_ray_emitter_quads.hlsl).
constexpr uint32_t kBuildThreads = 64;
// A texture layer word's half for no texture, and the triangles' flags (shaders/render_ray_emit.hlsli kEmitter*).
constexpr uint32_t kNoLayer = 0xFFFF;
constexpr uint32_t kTexelAlpha = 1;
constexpr uint32_t kAllRound = 2;
// The most particle quads a frame keeps as emitters (docs/native_sdl_raytracing.md 19): the brightest and largest, and of
// those only the ones that give at least kLeastQuadShare of the brightest one's light (a spark beside a flame adds
// nothing but noise).
constexpr size_t kMostGlowQuads = 256;
constexpr float kLeastQuadShare = 0.01f;

// shaders/render_ray_emitters.hlsl's constants, row for row.
struct BuildConstants {
  float transform[3][4];  // the mesh's object to world rows
  uint32_t mesh[4];       // x its triangles, y the first one's place in the list, z 1 when posed (its positions at slot 2), w the first posed vertex
  uint32_t texture[4];    // x the glowing texture's layer (kNoLayer for none), z the triangles' flags, w the UV set
  float scale[4];         // rgb what its texels are scaled by
};
// shaders/render_ray_emitter_quads.hlsl's.
struct QuadConstants {
  uint32_t quads[4];  // x the quads, y the first triangle's place in the list
};
struct ScanConstants {
  uint32_t count[4];  // x the triangles
};

}  // namespace

bool RayEmitters::Ensure(rhi::Device* device, uint32_t triangles) {
  if (!no_positions_) {
    rhi::BufferDesc desc;
    desc.size = 16;
    desc.usage = rhi::kUsageStorage;
    desc.name = "ray emitters no positions";
    no_positions_ = device->CreateBuffer(desc);
  }
  if (!quads_) {
    rhi::BufferDesc desc;
    desc.size = kMostGlowQuads * sizeof(QuadRow);
    desc.usage = rhi::kUsageStorage;
    desc.name = "ray emitters' particle quads";
    quads_ = device->CreateBuffer(desc);
  }
  if (!triangles_ || capacity_ < triangles) {
    const uint32_t capacity = std::max(kFirstTriangles, std::bit_ceil(triangles));
    rhi::BufferDesc desc;
    desc.usage = rhi::kUsageStorage | rhi::kUsageComputeWrite;
    desc.size = uint64_t(capacity) * kTriangleBytes;
    desc.name = "ray emitters";
    triangles_ = device->CreateBuffer(desc);
    desc.size = kPowersHeader + uint64_t(capacity) * 4;
    desc.name = "ray emitters' powers";
    powers_ = device->CreateBuffer(desc);
    capacity_ = triangles_ && powers_ ? capacity : 0;
  }
  return triangles_ && powers_ && no_positions_ && quads_ && capacity_ >= triangles;
}

bool RayEmitters::LayerOf(rhi::CommandList* commands, frame::FrameTextures& textures, const TextureRef& ref, uint32_t* layer) {
  if (textures_.Find(commands, textures, ref, layer)) {
    return true;
  }
  if (new_textures_ == kNewTexturesPerFrame || !textures_.Layer(commands, textures, ref, layer)) {
    return false;
  }
  ++new_textures_;
  return true;
}

bool RayEmitters::AddJob(rhi::CommandList* commands, frame::FrameTextures& textures, const RayMesh& mesh, const RaySource& source, uint32_t& total) {
  Job job;
  job.mesh = &mesh;
  job.source = source;
  job.triangles = mesh.index_count / 3;
  job.layer = kNoLayer;
  if (mesh.emissive_texture.texture && !LayerOf(commands, textures, mesh.emissive_texture, &job.layer)) {
    return false;
  }
  if (total + job.triangles > kMostTriangles) {
    if (!full_logged_) {
      LogWarn("raytracing: the frame's emitters passed {} triangles; the glowing meshes past them are left out", kMostTriangles);
      full_logged_ = true;
    }
    return false;
  }
  job.first = total;
  total += job.triangles;
  jobs_.push_back(job);
  return true;
}

void RayEmitters::PickQuads(rhi::CommandList* commands, frame::FrameTextures& textures, const RayGather& gather) {
  quad_rows_.clear();
  picked_.clear();
  for (const RayGlowQuad& quad : gather.glow_quads()) {
    if (quad.score > 0.0f && quad.texture.texture) {
      picked_.push_back(&quad);
    }
  }
  const auto brighter = [](const RayGlowQuad* a, const RayGlowQuad* b) { return a->score > b->score; };
  const size_t kept = std::min(picked_.size(), kMostGlowQuads);
  std::partial_sort(picked_.begin(), picked_.begin() + kept, picked_.end(), brighter);
  picked_.resize(kept);
  for (const RayGlowQuad* quad : picked_) {
    uint32_t layer = 0;
    if (quad->score < picked_.front()->score * kLeastQuadShare || !LayerOf(commands, textures, quad->texture, &layer)) {
      continue;
    }
    QuadRow row;
    std::memcpy(row.corners, quad->corners, sizeof(row.corners));
    std::memcpy(row.uvs, quad->uvs, sizeof(row.uvs));
    std::copy_n(quad->scale, 3, row.scale);
    row.layer_flags = layer | ((kAllRound | (quad->texel_alpha ? kTexelAlpha : 0u)) << 16);
    quad_rows_.push_back(row);
  }
}

uint32_t RayEmitters::GroundQuadsOf(rhi::CommandList* commands, rhi::Device* device, const RayGround& ground) {
  if (!ground.fields || !ground.surfaces || ground.surfaces->glowing == 0) {
    return 0;
  }
  const terrain::GroundSurfaces& surfaces = *ground.surfaces;
  if (ground_.made && ground_.fields == ground.fields->serial && ground_.maps == surfaces.maps_serial && ground_.looks == surfaces.looks_serial) {
    return ground_.count;
  }
  std::vector<QuadRow> rows;
  for (const terrain::GroundEmitter& emitter : terrain::GroundEmittersOf(*ground.fields, surfaces, ground.height_decode, ground.width)) {
    uint32_t layer = kNoLayer;
    if (emitter.picture != 0 && !textures_.Picture(commands, surfaces.pictures[emitter.picture - 1], &layer)) {
      continue;
    }
    QuadRow& row = rows.emplace_back();
    std::memcpy(row.corners, emitter.corners, sizeof(row.corners));
    std::memcpy(row.uvs, emitter.uvs, sizeof(row.uvs));
    std::ranges::transform(emitter.scale, row.scale, [](float light) { return light * (kGroundGain / kEmitterGain); });
    row.layer_flags = layer | (kAllRound << 16);
  }
  if (rows.size() > ground_.capacity) {
    rhi::BufferDesc desc;
    desc.size = uint64_t(std::bit_ceil(rows.size())) * sizeof(QuadRow);
    desc.usage = rhi::kUsageStorage;
    desc.name = "ray emitters' ground quads";
    ground_.rows = device->CreateBuffer(desc);
    ground_.capacity = ground_.rows ? uint32_t(std::bit_ceil(rows.size())) : 0;
  }
  ground_.count = ground_.capacity >= rows.size() ? uint32_t(rows.size()) : 0;
  if (ground_.count != 0) {
    commands->UploadBuffer(ground_.rows.get(), 0, std::span(reinterpret_cast<const uint8_t*>(rows.data()), rows.size() * sizeof(QuadRow)));
  }
  ground_.fields = ground.fields->serial;
  ground_.maps = surfaces.maps_serial;
  ground_.looks = surfaces.looks_serial;
  ground_.made = true;
  return ground_.count;
}

bool RayEmitters::Build(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, frame::FrameTextures& textures, const RayGather& gather, const RayScene& scene) {
  frame_ = {};
  if (device_ != device) {
    Clear();
    device_ = device;
  }
  const rhi::ComputePipeline* build = device->GetComputePipeline("RayEmitterBuildCS");
  const rhi::ComputePipeline* quads = device->GetComputePipeline("RayEmitterQuadCS");
  const rhi::ComputePipeline* scan = device->GetComputePipeline("RayEmitterScanCS");
  if (!build || !quads || !scan || !textures_.Make(commands, device, kTextureSide, kTextureLayers, kTextureLevels, "ray emitters' textures")) {
    return false;
  }
  // A full array starts again: the textures still glowing are blitted in again over the next frames.
  if (textures_.full()) {
    textures_.Forget();
    ground_.made = false;
  }
  new_textures_ = 0;

  // The glowing meshes of this frame's top level, then the glowing meshes it does not hold (static ones, read from their
  // own vertices), each with its textures' layers.
  jobs_.clear();
  uint32_t total = 0;
  for (size_t index = 0; index < gather.meshes().size(); ++index) {
    const RayMesh& mesh = gather.meshes()[index];
    const RaySource source = scene.Source(index);
    if (mesh.glows() && source.positions != nullptr && buffers.Get(mesh.vertices) && buffers.Get(mesh.indices)) {
      AddJob(commands, textures, mesh, source, total);
    }
  }
  for (const RayMesh& mesh : gather.glow_meshes()) {
    if (mesh.glows() && (mesh.traits & kRayTraitPosed) == 0 && buffers.Get(mesh.vertices) && buffers.Get(mesh.indices)) {
      AddJob(commands, textures, mesh, RaySource{no_positions_.get(), 0, false}, total);
    }
  }
  // The glowing particles' quads, two triangles each, after the meshes'.
  PickQuads(commands, textures, gather);
  const uint32_t first_quad_triangle = total;
  const uint32_t quad_triangles = std::min(uint32_t(quad_rows_.size()), (kMostTriangles - total) / 2) * 2;
  total += quad_triangles;
  // The glowing ground's, two triangles a cell or more.
  const uint32_t ground_first = total;
  const uint32_t ground_triangles = std::min(GroundQuadsOf(commands, device, gather.ground()), (kMostTriangles - total) / 2) * 2;
  total += ground_triangles;
  if (!Ensure(device, std::max(total, 1u))) {
    return false;
  }
  frame_.triangles = triangles_.get();
  frame_.powers = powers_.get();
  frame_.textures = textures_.binding();
  if (total == 0) {
    // None glows: a header of no triangles, which the shaders that pick emitters find nothing in.
    static constexpr uint8_t kNone[kPowersHeader] = {};
    commands->UploadBuffer(powers_.get(), 0, kNone);
    return false;
  }
  if (quad_triangles != 0) {
    commands->UploadBuffer(quads_.get(), 0, std::span(reinterpret_cast<const uint8_t*>(quad_rows_.data()), size_t(quad_triangles / 2) * sizeof(QuadRow)));
  }

  // 1. The meshes' triangles and their powers, then the quads'.
  const rhi::Buffer* const written[] = {triangles_.get(), powers_.get()};
  commands->BeginComputePass(written);
  const rhi::TextureBinding array = textures_.binding();
  if (!jobs_.empty()) {
    commands->SetComputePipeline(build);
    commands->SetTextures(rhi::Stage::kCompute, 0, std::span(&array, 1));
  }
  for (const Job& job : jobs_) {
    const RayMesh& mesh = *job.mesh;
    BuildConstants constants{};
    std::memcpy(constants.transform, mesh.transform, sizeof(constants.transform));
    constants.mesh[0] = job.triangles;
    constants.mesh[1] = job.first;
    constants.mesh[2] = job.source.posed ? 1u : 0u;
    constants.mesh[3] = job.source.first_vertex;
    constants.texture[0] = job.layer;
    constants.texture[1] = 0;
    constants.texture[2] = 0;
    constants.texture[3] = mesh.emissive_uv_set;
    std::copy_n(mesh.emissive_scale, 3, constants.scale);
    const rhi::Buffer* const inputs[] = {buffers.Get(mesh.vertices), buffers.Get(mesh.indices), job.source.posed ? job.source.positions : no_positions_.get()};
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, inputs);
    commands->PushUniforms(rhi::Stage::kCompute, 0, constants);
    commands->Dispatch((job.triangles + kBuildThreads - 1) / kBuildThreads);
  }
  const auto write_quads = [&](const rhi::Buffer* rows, uint32_t first, uint32_t triangles) {
    if (triangles == 0) {
      return;
    }
    QuadConstants constants{};
    constants.quads[0] = triangles / 2;
    constants.quads[1] = first;
    commands->SetComputePipeline(quads);
    commands->SetTextures(rhi::Stage::kCompute, 0, std::span(&array, 1));
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, std::span(&rows, 1));
    commands->PushUniforms(rhi::Stage::kCompute, 0, constants);
    commands->Dispatch((triangles + kBuildThreads - 1) / kBuildThreads);
  };
  write_quads(quads_.get(), first_quad_triangle, quad_triangles);
  write_quads(ground_.rows.get(), ground_first, ground_triangles);
  commands->EndComputePass();

  // 2. Their powers summed into the running total.
  const rhi::Buffer* const summed[] = {powers_.get()};
  commands->BeginComputePass(summed);
  commands->SetComputePipeline(scan);
  ScanConstants scan_constants{};
  scan_constants.count[0] = total;
  commands->PushUniforms(rhi::Stage::kCompute, 0, scan_constants);
  commands->Dispatch(1);
  commands->EndComputePass();

  frame_.count = total;
  if (!logged_) {
    LogInfo("raytracing: the first frame with emitters: {} glowing meshes, {} particle quads, {} triangles, {} glowing textures", jobs_.size(), quad_triangles / 2, total, textures_.used());
    logged_ = true;
  }
  return true;
}

void RayEmitters::Clear() {
  textures_.Clear();
  triangles_ = nullptr;
  powers_ = nullptr;
  no_positions_ = nullptr;
  quads_ = nullptr;
  ground_ = {};
  capacity_ = 0;
  jobs_.clear();
  picked_.clear();
  quad_rows_.clear();
  frame_ = {};
  device_ = nullptr;
}

}  // namespace detip::native::render::raytracing
