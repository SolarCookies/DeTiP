#include "render/raytracing/ray_scene.h"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <format>
#include <iterator>
#include <string>

#include "core/profile.h"
#include "render/frame/frame_bindings.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_textures.h"
#include "render/models/model_buffers.h"
#include "render/models/model_vertex.h"
#include "render/render_log.h"
#include "render/render_matrix.h"
#include "render/render_quality.h"
#include "render/terrain/ground_emitters.h"
#include "render/terrain/terrain_work.h"

namespace detip::native::render::raytracing {

namespace {

// FNV-1a over bytes.
uint64_t HashBytes(const void* data, size_t bytes, uint64_t hash = 1469598103934665603ull) {
  const uint8_t* p = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < bytes; ++i) {
    hash = (hash ^ p[i]) * 1099511628211ull;
  }
  return hash;
}

// A surface's colour for the bounce's material row, RGBA8: its albedo texture's average times its vertex colours' (`tint`),
// the vertex colours' alone without a texture, a mid grey without either (or before the texture has uploaded).
uint32_t PackedAlbedo(const frame::FrameTextures& textures, const TextureRef& ref, const float tint[3], uint32_t fallback) {
  const bool tinted = tint[0] != 1.0f || tint[1] != 1.0f || tint[2] != 1.0f;
  float colour[3] = {1.0f, 1.0f, 1.0f};
  if (ref.texture ? !textures.Average(ref, colour) : !tinted) {
    return fallback;
  }
  for (int c = 0; c < 3; ++c) {
    colour[c] *= tint[c];
  }
  uint32_t packed = 0xFF000000u;
  for (int c = 0; c < 3; ++c) {
    packed |= uint32_t(std::clamp(colour[c], 0.0f, 1.0f) * 255.0f + 0.5f) << (8 * c);
  }
  return packed;
}

// The garden's ground for the bounce: a lawn's green (its layers' colours are blended by the ground's own fields).
constexpr uint32_t kGroundAlbedo = 0xFF29614Du;  // (77, 97, 41)
constexpr uint32_t kRayMaterialGround = 2;       // render_ray_common.hlsli
constexpr uint32_t kRayMaterialGlows = 4;        // a glowing mesh's surface, which the bounce does not light by the emitters
// The white light test's colours (render/render_quality.h LightTest): every surface white, its emitter black.
constexpr uint32_t kWhiteAlbedo = 0xFFFFFFFFu;
constexpr uint32_t kBlackAlbedo = 0xFF000000u;

}  // namespace

void RayGather::Add(const RayMesh& mesh) {
  const uint64_t place = HashBytes(mesh.transform, sizeof(mesh.transform));
  if (!casters_) {
    opaque_places_.emplace(place, uint32_t(meshes_.size()));
    meshes_.push_back(mesh);
    meshes_.back().mask = kRayMaskView;
    return;
  }
  // A caster the opaque step drew: the opaque draw of the same triangles at the same place is marked as casting. Only
  // that one: a shop's walls, its slot machine's board and its props share a place (one model, or several at the
  // origin), and marking every draw there made the walls and the board cast where the game's shadow pass draws only
  // the props and the reels' frames, shading the whole shop.
  const auto [first, last] = opaque_places_.equal_range(place);
  bool marked = false;
  for (auto it = first; it != last; ++it) {
    RayMesh& drawn = meshes_[it->second];
    if (drawn.indices == mesh.indices && drawn.index_count == mesh.index_count) {
      drawn.mask |= kRayMaskCaster;
      marked = true;
    }
  }
  if (marked) {
    return;
  }
  // One the view does not draw (out of view, or at another level of detail): its own mesh casts.
  const uint32_t ids[3] = {mesh.vertices.value, mesh.indices.value, mesh.index_count};
  if (!caster_draws_.insert(HashBytes(ids, sizeof(ids), place)).second) {
    return;
  }
  meshes_.push_back(mesh);
  meshes_.back().mask = kRayMaskCaster;
}

void RayGather::BeginCasters() {
  casters_ = true;
}

namespace {

// The most bottom levels built in one frame: a garden's first frame names a hundred meshes or more, and building them all
// at once makes that frame long (SDL GPU makes each build's scratch memory as it goes, a committed resource on Direct3D
// 12). The rest wait for the frames after, their instances left out of the top level until then.
constexpr uint32_t kBuildsPerFrame = 32;
// The most compactions in one frame.
constexpr uint32_t kCompactionsPerFrame = 16;
// A bottom level's compacted size is read this many frames after its build, when the frame that built it is surely done
// (two frames in flight, frame/frame_core.h).
constexpr uint64_t kCompactAfter = 3;
// A bottom level no instance has named for this many frames is let go (built again if its mesh is drawn again).
constexpr uint64_t kEvictAfter = 600;
// A frame whose building takes the render thread this long is logged, with what it built.
constexpr double kLongBuildMs = 20.0;
// The smallest top level structure made, in instances; a frame with more makes one twice as large as needed.
constexpr uint32_t kMinInstances = 256;

// A posed mesh's bottom level is built whole again after this many refits (a refit keeps the first build's tree, which
// grows loose as the mesh moves away from the pose it was built in).
constexpr uint32_t kRefitsPerBuild = 30;
// The most posed bottom levels built whole in one frame (first builds and the rebuilds after kRefitsPerBuild refits); a
// rebuild past it is a refit, a first build waits for a later frame, its instance left out until then.
constexpr uint32_t kPosedBuildsPerFrame = 48;
// The texture array of the alpha tested surfaces' small copies: layers of this side, and how many.
constexpr uint32_t kAtlasSide = 64;
constexpr uint32_t kAtlasLayers = 256;
// The new texture layers and UV extractions one frame takes on; the rest wait (built opaque until then).
constexpr uint32_t kAlphaSetupsPerFrame = 16;
// The UV buffer's first size, in triangles; it doubles (its live ranges taken again) when full.
constexpr uint32_t kFirstUvTriangles = 64 * 1024;
// render_ray_skin.hlsl's thread groups.
constexpr uint32_t kSkinThreads = 64;
constexpr uint32_t kMaxBonesPosed = 80;

// render_ray_skin.hlsl's constants and palette, row for row.
struct RaySkinConstants {
  uint32_t skin[4];   // x ModelSkinning, y the bone influences, z the palette's first register, w the vertices
  uint32_t blend[4];  // x the blend targets, y RaySkinCS: the first vertex's place in the positions; RayUvCS: the first triangle's in the UV buffer, z the UV set, w the triangles
  float blend_weights[2][4];
};
struct RaySkinBones {
  float rows[kMaxBonesPosed * 3][4];
};

// The check's grid over the frame, and its shader's results (render_ray_check.hlsl).
constexpr uint32_t kCheckColumns = 64;
constexpr uint32_t kCheckRows = 36;
constexpr uint32_t kCheckSamples = kCheckColumns * kCheckRows;
constexpr uint32_t kCheckThreads = 64;
enum CheckKind : uint32_t { kSky = 0, kMatch = 1, kNearer = 2, kNotInScene = 3 };

// render_ray_check.hlsl's constants, row for row.
struct CheckConstants {
  float inv_view_projection[4][4];
  float viewport[4];
  uint32_t params[4];  // x the grid's columns, y its rows, z 1 when the depth is reversed
};

// One result of the check (render_ray_check.hlsl): what the sample found, the instance the ray hit, the distance to the
// rasterised point and to the hit.
struct CheckSample {
  uint32_t kind;
  uint32_t instance;
  float distance;
  float hit;
};
static_assert(sizeof(CheckSample) == 16);

// How often the check runs: every DETIP_RAY_CHECK frames, never when it is unset or 0.
uint64_t CheckInterval() {
  static const uint64_t interval = [] {
    const char* text = std::getenv("DETIP_RAY_CHECK");
    return text ? std::strtoull(text, nullptr, 10) : 0ull;
  }();
  return interval;
}

double Megabytes(uint64_t bytes) {
  return double(bytes) / (1024.0 * 1024.0);
}

}  // namespace

size_t RayScene::MeshKeyHash::operator()(const MeshKey& key) const {
  uint64_t h = (uint64_t(key.vertices) << 32 | key.indices) * 0x9E3779B97F4A7C15ull;
  h ^= uint64_t(key.index_count) * 0xC2B2AE3D27D4EB4Full;
  return size_t(h ^ (h >> 29));
}

size_t RayScene::PosedKeyHash::operator()(const PosedKey& key) const {
  return MeshKeyHash()(key.mesh) ^ (size_t(key.occurrence) * 0x85EBCA77C2B2AE63ull);
}

size_t RayScene::UvKeyHash::operator()(const UvKey& key) const {
  return MeshKeyHash()(key.mesh) ^ (size_t(key.uv_set) * 0x27D4EB2F165667C5ull);
}

rhi::TextureBinding RayScene::atlas() const {
  return atlas_.binding();
}

bool RayScene::Build(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, frame::FrameTextures& textures, const RayGather& gather, uint64_t frame) {
  DETIP_ZONE("ray scene build");
  top_ = nullptr;
  if (device == nullptr || !device->features().ray_queries) {
    return false;
  }
  const auto began = std::chrono::steady_clock::now();
  const uint64_t bottoms_before = counts_.bottoms_built;
  const uint64_t compacted_before = counts_.compacted;
  const bool built = BuildStructures(commands, device, buffers, textures, gather, frame);
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count();
  counts_.build_ms += ms;
  counts_.most_build_ms = std::max(counts_.most_build_ms, ms);
  if (ms >= kLongBuildMs) {
    LogInfo("raytracing: frame {} took the render thread {:.1f} ms building: {} bottom levels, {} compactions, {} instances", frame, ms, counts_.bottoms_built - bottoms_before, counts_.compacted - compacted_before, instances_.size());
  }
  return built;
}

bool RayScene::BuildStructures(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, frame::FrameTextures& textures, const RayGather& gather, uint64_t frame) {
  if (device_ != device) {
    Clear();
    device_ = device;
  }

  // First the work outside the build pass: texture layers blitted, the posed meshes' positions and the alpha tested
  // meshes' UVs written in compute passes. The builds then read what they wrote.
  instances_.clear();
  instance_meshes_.clear();
  instance_traits_.clear();
  rows_.clear();
  sources_.assign(gather.meshes().size(), RaySource{});
  uv_jobs_.clear();
  struct Pending {
    rhi::RayInstance instance;
    MeshKey key;
    const RayMesh* mesh = nullptr;
    size_t index = 0;             // the mesh's in the gather
    Posed* posed = nullptr;       // a posed mesh's, else null
    MaterialRow row;              // its uvs resolved once every range has its final place (ReserveUvs may move them)
  };
  if (!MakeTables(commands, device)) {
    return false;
  }
  std::vector<Pending> pending;
  pending.reserve(gather.meshes().size());
  std::unordered_map<MeshKey, uint32_t, MeshKeyHash> occurrences;
  uint32_t posed_count = 0;
  for (size_t index = 0; index < gather.meshes().size(); ++index) {
    const RayMesh& mesh = gather.meshes()[index];
    rhi::Buffer* vertices = buffers.Get(mesh.vertices);
    rhi::Buffer* indices = buffers.Get(mesh.indices);
    const uint32_t vertex_count = vertices ? uint32_t(vertices->desc.size / sizeof(models::NativeVertex)) : 0;
    if (!vertices || !indices || vertex_count == 0 || mesh.index_count < 3 || !(vertices->desc.usage & rhi::kUsageRayInput)) {
      continue;
    }
    const MeshKey key{mesh.vertices.value, mesh.indices.value, mesh.index_count};
    Pending entry;
    entry.key = key;
    entry.mesh = &mesh;
    entry.index = index;
    std::memcpy(entry.instance.transform, mesh.transform, sizeof(entry.instance.transform));
    entry.instance.mask = mesh.mask;
    if ((mesh.traits & (kRayTraitAlphaTexture | kRayTraitAlphaToMask)) != 0) {
      entry.row = AlphaRow(commands, device, buffers, textures, mesh, key, frame);
    }
    if (quality::WhiteLightTest()) {
      entry.row.albedo = mesh.emits_albedo ? kBlackAlbedo : kWhiteAlbedo;
    } else {
      entry.row.albedo = PackedAlbedo(textures, mesh.albedo_texture, mesh.albedo_tint, kGreyAlbedo);
    }
    if (mesh.glows()) {
      entry.row.flags |= kRayMaterialGlows;
    }
    // A posed mesh, or a membrane the CPU gives new vertices: positions of its own each frame.
    if ((mesh.traits & kRayTraitPosed) != 0 || buffers.Updated(mesh.vertices)) {
      const PosedKey posed_key{key, occurrences[key]++};
      Posed& posed = posed_[posed_key];
      posed.vertex_count = vertex_count;
      posed.triangles = mesh.index_count / 3;
      posed.traits = mesh.traits | kRayTraitPosed;
      posed.last_used = frame;
      // Its pose (palette and blend shapes) as last frame's: the structure already holds it, nothing is posed or refitted.
      std::vector<float>& pose = scratch_pose_;
      pose.clear();
      if (mesh.bone_count != 0 && size_t(mesh.bones_at + mesh.bone_count) * 12 <= gather.bones().size()) {
        const float* rows = gather.bones().data() + size_t(mesh.bones_at) * 12;
        pose.insert(pose.end(), rows, rows + size_t(mesh.bone_count) * 12);
      }
      for (uint32_t k = 0; k < mesh.blend_count; ++k) {
        pose.push_back(mesh.blend_weights[k]);
        pose.push_back(std::bit_cast<float>(mesh.blend_targets[k].value));
      }
      const bool opaque = (entry.row.flags & 1u) == 0;
      // A glowing mesh is posed every frame: its emitting triangles are read from this frame's positions (RaySource).
      const bool glows = mesh.glows();
      const bool still = posed.built && posed.opaque == opaque && !buffers.Updated(mesh.vertices) && pose == posed.last_pose && !glows;
      if (!still) {
        posed.last_pose = pose;
        if (!QueuePose(buffers, mesh, posed)) {
          continue;
        }
      }
      posed.still = still;
      entry.posed = &posed;
      ++posed_count;
    }
    pending.push_back(entry);
  }
  RunUvExtractions(commands, device, buffers);
  if (!RunPoses(commands, device, buffers, gather, frame)) {
    std::erase_if(pending, [](const Pending& entry) { return entry.posed != nullptr; });
  }

  // The builds.
  Compact(commands, device, frame);
  uint32_t built = 0;
  uint32_t posed_built = 0;
  for (Pending& entry : pending) {
    const RayMesh& mesh = *entry.mesh;
    const bool alpha_tested = (entry.row.flags & 1u) != 0;
    rhi::Buffer* indices = buffers.Get(mesh.indices);
    rhi::RayGeometry geometry;
    geometry.indices = indices;
    geometry.index_format = rhi::IndexFormat::k16;
    geometry.index_count = mesh.index_count - mesh.index_count % 3;
    geometry.opaque = !alpha_tested;
    if (entry.posed != nullptr && entry.posed->still) {
      entry.instance.bottom = entry.posed->structure.get();
      ++counts_.still;
    } else if (entry.posed != nullptr) {
      Posed& posed = *entry.posed;
      geometry.vertices = positions_[positions_slot_].get();
      geometry.vertex_offset = posed.first_vertex * 12;
      geometry.vertex_stride = 12;
      geometry.vertex_count = posed.vertex_count;
      // Built whole the first time, when its alpha test changed, and every kRefitsPerBuild refits (as the frame's
      // budget allows); refitted otherwise.
      const bool must = !posed.built || posed.opaque != geometry.opaque;
      if (must && posed_built == kPosedBuildsPerFrame) {
        ++counts_.deferred_builds;
        continue;
      }
      const bool rebuild = must || (posed.refits >= kRefitsPerBuild && posed_built < kPosedBuildsPerFrame);
      if (rebuild) {
        ++posed_built;
      }
      if (rebuild && !posed.structure) {
        rhi::AccelerationDesc desc;
        desc.type = rhi::AccelerationType::kBottom;
        desc.max_triangles = {posed.triangles};
        desc.updatable = true;
        desc.name = std::format("posed {}:{}", mesh.vertices.value, mesh.indices.value);
        posed.structure = device->CreateAccelerationStructure(desc);
        if (!posed.structure) {
          continue;
        }
      }
      commands->BuildBottomLevel(posed.structure.get(), std::span(&geometry, 1), !rebuild);
      if (rebuild) {
        posed.built = true;
        posed.refits = 0;
        posed.opaque = geometry.opaque;
        ++counts_.posed_builds;
      } else {
        ++posed.refits;
        ++counts_.refits;
      }
      entry.instance.bottom = posed.structure.get();
    } else {
      rhi::Buffer* vertices = buffers.Get(mesh.vertices);
      auto it = bottoms_.find(entry.key);
      if (it != bottoms_.end() && it->second.opaque != geometry.opaque) {
        bottoms_.erase(it);  // its alpha test came: built again, non opaque
        it = bottoms_.end();
      }
      if (it == bottoms_.end()) {
        if (built == kBuildsPerFrame) {
          ++counts_.deferred_builds;
          continue;
        }
        rhi::AccelerationDesc desc;
        desc.type = rhi::AccelerationType::kBottom;
        desc.max_triangles = {mesh.index_count / 3};
        desc.compactable = true;
        desc.name = std::format("mesh {}:{}", mesh.vertices.value, mesh.indices.value);
        rhi::AccelerationPtr structure = device->CreateAccelerationStructure(desc);
        if (!structure) {
          continue;
        }
        geometry.vertices = vertices;
        geometry.vertex_stride = uint32_t(sizeof(models::NativeVertex));
        geometry.vertex_count = uint32_t(vertices->desc.size / sizeof(models::NativeVertex));
        commands->BuildBottomLevel(structure.get(), std::span(&geometry, 1));
        Bottom bottom;
        bottom.structure = std::move(structure);
        bottom.built = frame;
        bottom.triangles = mesh.index_count / 3;
        bottom.traits = mesh.traits;
        bottom.opaque = geometry.opaque;
        bottom.input_bytes = uint64_t(geometry.vertex_count) * 3 * sizeof(float) + uint64_t(mesh.index_count) * sizeof(uint16_t);
        it = bottoms_.emplace(entry.key, std::move(bottom)).first;
        ++built;
        ++counts_.bottoms_built;
        counts_.triangles_built += mesh.index_count / 3;
      }
      it->second.last_used = frame;
      entry.instance.bottom = it->second.structure.get();
    }
    entry.instance.id = uint32_t(instances_.size());
    instances_.push_back(entry.instance);
    instance_meshes_.push_back(entry.key);
    instance_traits_.push_back(entry.posed != nullptr ? entry.posed->traits : mesh.traits);
    if (alpha_tested) {
      entry.row.uvs = uv_ranges_.at(UvKey{entry.key, mesh.alpha_uv_set}).at;
    }
    rows_.push_back(entry.row);
    if (entry.posed != nullptr) {
      sources_[entry.index] = {positions_[positions_slot_].get(), entry.posed->first_vertex, true};
    } else {
      sources_[entry.index] = {buffers.Get(mesh.vertices), 0, false};
    }
  }
  if (const rhi::AccelerationStructure* ground = BuildGround(commands, device, gather.ground())) {
    rhi::RayInstance instance;
    instance.id = uint32_t(instances_.size());
    instance.bottom = ground;
    instance.mask = kRayMaskGround;
    instances_.push_back(instance);
    instance_meshes_.push_back({});
    instance_traits_.push_back(kRayTraitGround);
    MaterialRow row;
    row.flags = kRayMaterialGround;
    row.albedo = quality::WhiteLightTest() ? kWhiteAlbedo : kGroundAlbedo;
    rows_.push_back(row);
  }
  Evict(frame);
  if (instances_.empty()) {
    return false;
  }

  // The frame's material rows, in the buffer of its frame in flight.
  material_slot_ = uint32_t(frame % materials_.size());
  rhi::BufferPtr& materials = materials_[material_slot_];
  const uint64_t row_bytes = uint64_t(rows_.size()) * sizeof(MaterialRow);
  if (!materials || materials->desc.size < row_bytes) {
    rhi::BufferDesc desc;
    desc.size = std::max<uint64_t>(uint64_t(kMinInstances) * sizeof(MaterialRow), std::bit_ceil(row_bytes));
    desc.usage = rhi::kUsageStorage;
    desc.name = "ray materials";
    materials = device->CreateBuffer(desc);
    if (!materials) {
      return false;
    }
  }
  commands->UploadBuffer(materials.get(), 0, std::span(reinterpret_cast<const uint8_t*>(rows_.data()), row_bytes));

  // This frame's top level, in the slot of its frame in flight, made larger when the frame has more instances.
  rhi::AccelerationPtr& top = tops_[frame % tops_.size()];
  if (!top || top->desc.max_instances < instances_.size()) {
    rhi::AccelerationDesc desc;
    desc.type = rhi::AccelerationType::kTop;
    desc.max_instances = std::max(kMinInstances, std::bit_ceil(uint32_t(instances_.size())));
    desc.name = std::format("scene {}", frame % tops_.size());
    top = device->CreateAccelerationStructure(desc);
    if (!top) {
      return false;
    }
  }
  commands->BuildTopLevel(top.get(), instances_);
  top_ = top.get();
  ++counts_.frames;
  counts_.most_instances = std::max(counts_.most_instances, uint32_t(instances_.size()));
  counts_.most_bottoms = std::max(counts_.most_bottoms, uint32_t(bottoms_.size()));
  counts_.most_posed = std::max(counts_.most_posed, posed_count);
  if (!first_logged_) {
    LogInfo("raytracing: the first frame's structures: {} instances of {} meshes ({} posed{}), {} bottom levels built ({} triangles), {} left for later frames", instances_.size(), bottoms_.size(), posed_count, ground_.structure ? ", the ground" : "", built, counts_.triangles_built, counts_.deferred_builds);
    first_logged_ = true;
  }
  return true;
}

RayScene::MaterialRow RayScene::AlphaRow(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, frame::FrameTextures& textures, const RayMesh& mesh, const MeshKey& key, uint64_t frame) {
  MaterialRow row;
  if (!mesh.alpha_texture.texture) {
    return row;
  }
  // Its texture's layer and its triangles' UVs, made at most kAlphaSetupsPerFrame a frame between them.
  const auto setups = [this] { return uint32_t(uv_jobs_.size()) + new_layers_; };
  uint32_t layer = 0;
  if (!atlas_.Find(commands, textures, mesh.alpha_texture, &layer)) {
    if (setups() >= kAlphaSetupsPerFrame || !atlas_.Layer(commands, textures, mesh.alpha_texture, &layer)) {
      return row;
    }
    ++new_layers_;
    ++counts_.layers;
  }
  const UvKey uv_key{key, mesh.alpha_uv_set};
  auto range = uv_ranges_.find(uv_key);
  if (range == uv_ranges_.end()) {
    uint32_t at = 0;
    const uint32_t triangles = mesh.index_count / 3;
    if (setups() >= kAlphaSetupsPerFrame || !ReserveUvs(commands, device, buffers, triangles, &at)) {
      return row;
    }
    range = uv_ranges_.emplace(uv_key, UvRange{at, triangles, frame}).first;
    uv_jobs_.push_back({mesh.vertices, mesh.indices, at, triangles, mesh.alpha_uv_set});
    ++counts_.alpha_meshes;
  }
  range->second.last_used = frame;
  row.flags = 1;
  row.layer = layer;
  row.channel = mesh.alpha_channel;
  row.reference = mesh.alpha_reference;
  return row;
}

bool RayScene::MakeTables(rhi::CommandList* commands, rhi::Device* device) {
  if (!atlas_.made()) {
    // The pipelines the scene uses, made now rather than in the first frame that has meshes: the compute entries, and
    // SDL's blit into an array layer (RayTextureArray::Make).
    device->GetComputePipeline("RaySkinCS");
    device->GetComputePipeline("RayUvCS");
    for (rhi::BufferPtr& none : no_deltas_) {
      rhi::BufferDesc desc;
      desc.size = 16;
      desc.usage = rhi::kUsageStorage;
      desc.name = "ray no deltas";
      none = device->CreateBuffer(desc);
    }
    atlas_.Make(commands, device, kAtlasSide, kAtlasLayers, 1, "ray texture array");
  }
  if (!uvs_) {
    rhi::BufferDesc desc;
    desc.size = uint64_t(kFirstUvTriangles) * 3 * 8;
    desc.usage = rhi::kUsageStorage | rhi::kUsageComputeWrite;
    desc.name = "ray uvs";
    uvs_ = device->CreateBuffer(desc);
    uv_capacity_ = kFirstUvTriangles;
    uv_used_ = 0;
  }
  return atlas_.made() && uvs_ && std::ranges::all_of(no_deltas_, [](const rhi::BufferPtr& none) { return none != nullptr; });
}

bool RayScene::ReserveUvs(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, uint32_t triangles, uint32_t* at) {
  if (uv_used_ + triangles > uv_capacity_) {
    // A larger buffer, the live ranges written into it again from their meshes (this frame's compute pass).
    uint32_t live = 0;
    for (const auto& [key, range] : uv_ranges_) {
      live += range.triangles;
    }
    const uint32_t capacity = std::max(kFirstUvTriangles, std::bit_ceil(live + triangles) * 2);
    rhi::BufferDesc desc;
    desc.size = uint64_t(capacity) * 3 * 8;
    desc.usage = rhi::kUsageStorage | rhi::kUsageComputeWrite;
    desc.name = "ray uvs";
    rhi::BufferPtr grown = device->CreateBuffer(desc);
    if (!grown) {
      return false;
    }
    uvs_ = std::move(grown);
    uv_capacity_ = capacity;
    uv_used_ = 0;
    uv_jobs_.clear();
    for (auto& [key, range] : uv_ranges_) {
      range.at = uv_used_;
      uv_used_ += range.triangles;
      uv_jobs_.push_back({BufferId{key.mesh.vertices}, BufferId{key.mesh.indices}, range.at, range.triangles, key.uv_set});
    }
  }
  static_cast<void>(commands);
  static_cast<void>(buffers);
  *at = uv_used_;
  uv_used_ += triangles;
  return true;
}

void RayScene::RunUvExtractions(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers) {
  new_layers_ = 0;
  if (uv_jobs_.empty() || !uvs_) {
    return;
  }
  const rhi::ComputePipeline* pipeline = device->GetComputePipeline("RayUvCS");
  if (!pipeline) {
    return;
  }
  const rhi::Buffer* const written[] = {uvs_.get()};
  commands->BeginComputePass(written);
  commands->SetComputePipeline(pipeline);
  for (const UvJob& job : uv_jobs_) {
    const rhi::Buffer* vertices = buffers.Get(job.vertices);
    const rhi::Buffer* indices = buffers.Get(job.indices);
    if (!vertices || !indices) {
      continue;
    }
    RaySkinConstants constants{};
    constants.blend[1] = job.at;
    constants.blend[2] = job.uv_set;
    constants.blend[3] = job.triangles;
    const rhi::Buffer* const inputs[] = {vertices, indices};
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, inputs);
    commands->PushUniforms(rhi::Stage::kCompute, 0, constants);
    commands->Dispatch((job.triangles + kSkinThreads - 1) / kSkinThreads);
  }
  commands->EndComputePass();
  uv_jobs_.clear();
}

bool RayScene::QueuePose(const models::ModelBuffers& buffers, const RayMesh& mesh, Posed& posed) {
  if (!buffers.Get(mesh.vertices)) {
    return false;
  }
  posed.first_vertex = pose_vertices_;
  pose_vertices_ += posed.vertex_count;
  pose_jobs_.push_back({&mesh, &posed});
  return true;
}

bool RayScene::RunPoses(rhi::CommandList* commands, rhi::Device* device, const models::ModelBuffers& buffers, const RayGather& gather, uint64_t frame) {
  const uint32_t vertices_total = pose_vertices_;
  pose_vertices_ = 0;
  if (pose_jobs_.empty()) {
    return true;
  }
  const auto clear = [this] {
    pose_jobs_.clear();
    return false;
  };
  const rhi::ComputePipeline* pipeline = device->GetComputePipeline("RaySkinCS");
  if (!pipeline) {
    return clear();
  }
  // Every posed mesh's positions in one buffer, one a frame in flight, made larger when a frame needs more.
  positions_slot_ = uint32_t(frame % positions_.size());
  rhi::BufferPtr& positions = positions_[positions_slot_];
  const uint64_t bytes = uint64_t(vertices_total) * 12;
  if (!positions || positions->desc.size < bytes) {
    rhi::BufferDesc desc;
    desc.size = std::bit_ceil(std::max<uint64_t>(bytes, 1u << 20));
    desc.usage = rhi::kUsageComputeWrite | rhi::kUsageRayInput | rhi::kUsageStorage;  // read by the emitters' build (ray_emitters.h)
    desc.name = "ray posed positions";
    positions = device->CreateBuffer(desc);
    if (!positions) {
      return clear();
    }
  }
  const rhi::Buffer* const written[] = {positions.get()};
  commands->BeginComputePass(written);
  commands->SetComputePipeline(pipeline);
  RaySkinBones palette{};
  for (const PoseJob& job : pose_jobs_) {
    const RayMesh& mesh = *job.mesh;
    const Posed& posed = *job.posed;
    rhi::Buffer* vertices = buffers.Get(mesh.vertices);
    RaySkinConstants constants{};
    const uint32_t bone_count = std::min(mesh.bone_count, kMaxBonesPosed);
    const bool skinned = mesh.skinning != 0 && bone_count != 0 && size_t(mesh.bones_at + bone_count) * 12 <= gather.bones().size();
    constants.skin[0] = skinned ? mesh.skinning : 0;
    constants.skin[1] = mesh.influences;
    constants.skin[2] = mesh.palette_base;
    constants.skin[3] = posed.vertex_count;
    constants.blend[1] = posed.first_vertex;
    // A slot the mesh has no target for holds a small buffer of its own, weighted 0 and never read: a compute pass moves
    // each bound buffer into its read state, so no buffer may be bound twice (the Direct3D 12 debug layer reports it).
    const rhi::Buffer* inputs[1 + kRayBlendTargets] = {vertices};
    uint32_t blend = 0;
    for (uint32_t k = 0; k < kRayBlendTargets; ++k) {
      const rhi::Buffer* deltas = k < mesh.blend_count ? buffers.Get(mesh.blend_targets[k]) : nullptr;
      const bool bound = std::find(std::begin(inputs), std::begin(inputs) + 1 + k, deltas) != std::begin(inputs) + 1 + k;
      if (deltas != nullptr && !bound && deltas->desc.size >= uint64_t(posed.vertex_count) * 12) {
        inputs[1 + k] = deltas;
        constants.blend_weights[k / 4][k % 4] = mesh.blend_weights[k];
        blend = k + 1;
      } else {
        inputs[1 + k] = no_deltas_[k].get();
      }
    }
    constants.blend[0] = blend;
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, inputs);
    commands->PushUniforms(rhi::Stage::kCompute, 0, constants);
    if (skinned) {
      std::memcpy(palette.rows, gather.bones().data() + size_t(mesh.bones_at) * 12, size_t(bone_count) * 12 * sizeof(float));
      commands->PushUniforms(rhi::Stage::kCompute, 1, palette);
    } else {
      commands->PushUniforms(rhi::Stage::kCompute, 1, palette);
    }
    commands->Dispatch((posed.vertex_count + kSkinThreads - 1) / kSkinThreads);
  }
  commands->EndComputePass();
  pose_jobs_.clear();
  return true;
}

const rhi::AccelerationStructure* RayScene::BuildGround(rhi::CommandList* commands, rhi::Device* device, const RayGround& ground) {
  if (!ground.fields || ground.width <= 0.0f) {
    return nullptr;
  }
  const bool same = ground_.structure && ground_.serial == ground.fields->serial && ground_.width == ground.width && std::memcmp(ground_.height_decode, ground.height_decode, sizeof(ground_.height_decode)) == 0;
  if (same) {
    return ground_.structure.get();
  }
  using terrain::kGridCells;
  using terrain::kGridVertices;
  const std::vector<float> positions = terrain::GroundPositions(*ground.fields, ground.height_decode, ground.width);
  const uint64_t position_bytes = positions.size() * sizeof(float);
  if (!ground_.positions) {
    rhi::BufferDesc desc;
    desc.size = position_bytes;
    desc.usage = rhi::kUsageStorage | rhi::kUsageRayInput;
    desc.name = "ray ground positions";
    ground_.positions = device->CreateBuffer(desc);
    std::vector<uint32_t> list;
    list.reserve(size_t(kGridCells) * kGridCells * 6);
    for (uint32_t z = 0; z < kGridCells; ++z) {
      for (uint32_t x = 0; x < kGridCells; ++x) {
        const uint32_t v = z * kGridVertices + x;
        list.insert(list.end(), {v, v + kGridVertices, v + 1, v + 1, v + kGridVertices, v + kGridVertices + 1});
      }
    }
    desc.size = list.size() * sizeof(uint32_t);
    desc.name = "ray ground indices";
    ground_.indices = device->CreateBuffer(desc);
    if (!ground_.positions || !ground_.indices) {
      ground_ = {};
      return nullptr;
    }
    commands->UploadBuffer(ground_.indices.get(), 0, std::span(reinterpret_cast<const uint8_t*>(list.data()), desc.size));
    rhi::AccelerationDesc structure;
    structure.type = rhi::AccelerationType::kBottom;
    structure.max_triangles = {kGridCells * kGridCells * 2};
    structure.name = "ground";
    ground_.structure = device->CreateAccelerationStructure(structure);
    if (!ground_.structure) {
      ground_ = {};
      return nullptr;
    }
  }
  commands->UploadBuffer(ground_.positions.get(), 0, std::span(reinterpret_cast<const uint8_t*>(positions.data()), position_bytes));
  rhi::RayGeometry geometry;
  geometry.vertices = ground_.positions.get();
  geometry.vertex_stride = 12;
  geometry.vertex_count = kGridVertices * kGridVertices;
  geometry.indices = ground_.indices.get();
  geometry.index_format = rhi::IndexFormat::k32;
  geometry.index_count = kGridCells * kGridCells * 6;
  commands->BuildBottomLevel(ground_.structure.get(), std::span(&geometry, 1));
  ground_.serial = ground.fields->serial;
  ground_.width = ground.width;
  std::memcpy(ground_.height_decode, ground.height_decode, sizeof(ground_.height_decode));
  ++counts_.ground_builds;
  return ground_.structure.get();
}

void RayScene::Compact(rhi::CommandList* commands, rhi::Device* device, uint64_t frame) {
  uint32_t compacted = 0;
  for (auto& [key, bottom] : bottoms_) {
    if (compacted == kCompactionsPerFrame) {
      break;
    }
    if (bottom.compacted_bytes != 0 || frame < bottom.built + kCompactAfter) {
      continue;
    }
    const std::optional<uint64_t> size = device->CompactedSize(bottom.structure.get());
    if (!size) {
      continue;  // not read yet; tried again next frame
    }
    rhi::AccelerationDesc desc = bottom.structure->desc;
    desc.size = *size;
    rhi::AccelerationPtr destination = device->CreateAccelerationStructure(desc);
    if (!destination) {
      bottom.compacted_bytes = ~0ull;  // kept as built, not tried again
      continue;
    }
    commands->Compact(bottom.structure.get(), destination.get());
    bottom.structure = std::move(destination);  // the built one is let go once the frames in flight are done with it
    bottom.compacted_bytes = *size;
    ++compacted;
    ++counts_.compacted;
    counts_.compacted_to += *size;
    counts_.compacted_from += bottom.input_bytes;
  }
}

void RayScene::Evict(uint64_t frame) {
  std::erase_if(bottoms_, [frame](const auto& entry) { return entry.second.last_used + kEvictAfter < frame; });
  // A posed instance not drawn this frame is let go at once: its positions are this frame's, and the next frame that
  // draws it poses and builds it again.
  std::erase_if(posed_, [frame](const auto& entry) { return entry.second.last_used != frame; });
  std::erase_if(uv_ranges_, [frame](const auto& entry) { return entry.second.last_used + kEvictAfter < frame; });
}

void RayScene::RecordCheck(frame::FrameContext& context, const View& view, uint64_t frame) {
  const uint64_t interval = CheckInterval();
  if (interval == 0 || frame % interval != 0 || top_ == nullptr || check_pending_) {
    return;
  }
  rhi::Device* device = context.device;
  const rhi::ComputePipeline* pipeline = device->GetComputePipeline("RayCheckCS");
  if (!pipeline) {
    return;
  }
  if (!check_results_) {
    rhi::BufferDesc desc;
    desc.size = kCheckSamples * sizeof(CheckSample);
    desc.usage = rhi::kUsageComputeWrite;
    desc.name = "ray check";
    check_results_ = device->CreateBuffer(desc);
    if (!check_results_) {
      return;
    }
  }
  CheckConstants constants{};
  if (!InverseViewProjection(view, constants.inv_view_projection)) {
    return;
  }
  const rhi::Viewport viewport = context.ViewViewport();
  constants.viewport[0] = viewport.x;
  constants.viewport[1] = viewport.y;
  constants.viewport[2] = viewport.width;
  constants.viewport[3] = viewport.height;
  constants.params[0] = kCheckColumns;
  constants.params[1] = kCheckRows;
  constants.params[2] = view.depth_range[0] > view.depth_range[1] ? 1 : 0;

  rhi::CommandList* commands = context.commands;
  const rhi::TextureBinding inputs[] = {context.bindings->Slot(context.textures->Bind(commands, TargetRef(Target::kMainDepth))), atlas()};
  const rhi::Buffer* written = check_results_.get();
  commands->BeginComputePass(std::span(&written, 1));
  commands->SetComputePipeline(pipeline);
  commands->SetTextures(rhi::Stage::kCompute, 0, inputs);
  const rhi::Buffer* const tables[] = {materials(), uvs()};
  commands->SetStorageBuffers(rhi::Stage::kCompute, 0, tables);
  const rhi::AccelerationStructure* top = top_;
  commands->SetComputeAccelerationStructures(0, std::span(&top, 1));
  commands->PushUniforms(rhi::Stage::kCompute, 0, constants);
  commands->Dispatch((kCheckSamples + kCheckThreads - 1) / kCheckThreads);
  commands->EndComputePass();
  pending_check_ = {frame, kCheckSamples, instance_meshes_, instance_traits_};
  check_pending_ = true;
}

void RayScene::ReadCheck(rhi::Device* device) {
  if (!check_pending_) {
    return;
  }
  check_pending_ = false;
  const std::optional<std::vector<uint8_t>> bytes = device->ReadBuffer(check_results_.get(), 0, uint64_t(pending_check_.samples) * sizeof(CheckSample));
  if (!bytes) {
    LogWarn("raytracing: the check of frame {} could not be read back", pending_check_.frame);
    return;
  }
  std::vector<CheckSample> samples(pending_check_.samples);
  std::memcpy(samples.data(), bytes->data(), samples.size() * sizeof(CheckSample));
  const uint32_t instances = uint32_t(pending_check_.meshes.size());
  uint32_t kinds[4] = {};
  uint32_t sky_hits = 0;
  uint32_t bad_instances = 0;
  uint32_t close[3] = {};  // matches within 0.01%, 0.1% and 1% of the distance
  uint32_t posed_hits[2] = {};   // hits on posed instances: where the raster drew, and nearer
  uint32_t posed_close = 0;      // of the first, within 0.1%
  uint32_t ground_hits[2] = {};  // the same for the ground
  std::unordered_map<uint32_t, uint32_t> stray;  // instances hit nearer than the raster drew, or where it drew sky
  for (const CheckSample& sample : samples) {
    kinds[std::min(sample.kind, 3u)] += 1;
    if (sample.instance != ~0u && sample.instance >= instances) {
      ++bad_instances;
      continue;
    }
    if (sample.kind == kSky && sample.instance != ~0u) {
      ++sky_hits;
    }
    if (sample.kind == kNearer || (sample.kind == kSky && sample.instance != ~0u)) {
      ++stray[sample.instance];
    }
    if (sample.kind == kMatch && sample.distance > 0.0f) {
      const double off = double(std::abs(sample.hit - sample.distance)) / sample.distance;
      ++close[off <= 1e-4 ? 0 : off <= 1e-3 ? 1 : 2];
      if (sample.instance < instances && (pending_check_.traits[sample.instance] & kRayTraitPosed) != 0 && off <= 1e-3) {
        ++posed_close;
      }
    }
    if ((sample.kind == kMatch || sample.kind == kNearer) && sample.instance < instances) {
      const uint8_t traits = pending_check_.traits[sample.instance];
      if (traits == kRayTraitGround) {
        ++ground_hits[sample.kind == kMatch ? 0 : 1];
      } else if ((traits & kRayTraitPosed) != 0) {
        ++posed_hits[sample.kind == kMatch ? 0 : 1];
      }
    }
  }
  const uint32_t drawn = pending_check_.samples - kinds[kSky];
  LogInfo("raytracing: check of frame {}: {} samples, {} drawn: {} hit where the raster drew ({} within 0.01%, {} within 0.1%, {} within 1%), {} hit nearer, {} not in the structures; {} sky ({} hit); {} instances, {} hits with an id out of range", pending_check_.frame, pending_check_.samples, drawn, kinds[kMatch], close[0], close[1], close[2], kinds[kNearer], kinds[kNotInScene], kinds[kSky], sky_hits, instances, bad_instances);
  LogInfo("raytracing: check of frame {}: posed pinatas {} hit where the raster drew ({} within 0.1%), {} nearer; the ground {} where the raster drew, {} nearer", pending_check_.frame, posed_hits[0], posed_close, posed_hits[1], ground_hits[0], ground_hits[1]);
  // The meshes most of the stray hits are on: what the structures hold that the raster did not draw there.
  std::vector<std::pair<uint32_t, uint32_t>> most(stray.begin(), stray.end());
  std::sort(most.begin(), most.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
  std::string meshes;
  for (size_t i = 0; i < std::min<size_t>(most.size(), 4); ++i) {
    const MeshKey& key = pending_check_.meshes[most[i].first];
    const auto bottom = bottoms_.find(key);
    const uint8_t own = most[i].first < pending_check_.traits.size() ? pending_check_.traits[most[i].first] : 0;
    const std::string drawn = own == kRayTraitGround ? std::string(", the ground") : std::format("{}{}{}{}", own & kRayTraitAlphaTexture ? ", alpha tested" : "", own & kRayTraitAlphaToMask ? ", alpha to mask" : "", own & kRayTraitRigid ? ", rigid bone" : "", own & kRayTraitPosed ? ", posed" : "");
    meshes += std::format("{}mesh {}:{} ({} triangles{}) {}", i == 0 ? "" : ", ", key.vertices, key.indices, bottom != bottoms_.end() ? bottom->second.triangles : 0u, drawn, most[i].second);
  }
  if (!meshes.empty()) {
    LogInfo("raytracing: check of frame {}: stray hits on {}", pending_check_.frame, meshes);
  }
}

void RayScene::Clear() {
  if (counts_.frames != 0) {
    LogInfo("raytracing: {} frames with structures, {} bottom levels built ({} triangles), {} compacted to {:.1f} MB (their positions and indices take {:.1f} MB), {} builds left for a later frame; at most {} instances and {} bottom levels; building them took the render thread {:.3f} ms a frame, {:.1f} ms at most", counts_.frames, counts_.bottoms_built, counts_.triangles_built, counts_.compacted, Megabytes(counts_.compacted_to), Megabytes(counts_.compacted_from), counts_.deferred_builds, counts_.most_instances, counts_.most_bottoms, counts_.build_ms / double(counts_.frames), counts_.most_build_ms);
    LogInfo("raytracing: posed meshes: {} builds, {} refits and {} kept as they were (the same pose), at most {} in a frame; the ground built {} times; {} alpha tested meshes' UVs taken, {} texture layers filled", counts_.posed_builds, counts_.refits, counts_.still, counts_.most_posed, counts_.ground_builds, counts_.alpha_meshes, counts_.layers);
  }
  bottoms_.clear();
  posed_.clear();
  pose_jobs_.clear();
  pose_vertices_ = 0;
  positions_ = {};
  ground_ = {};
  rows_.clear();
  sources_.clear();
  materials_ = {};
  uvs_ = nullptr;
  uv_capacity_ = 0;
  uv_used_ = 0;
  uv_ranges_.clear();
  uv_jobs_.clear();
  atlas_.Clear();
  no_deltas_ = {};
  new_layers_ = 0;
  instance_traits_.clear();
  tops_ = {};
  top_ = nullptr;
  instances_.clear();
  check_results_ = nullptr;
  check_pending_ = false;
  counts_ = {};
  first_logged_ = false;
  device_ = nullptr;
}

}  // namespace raytracing
