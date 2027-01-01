#include "render/raytracing/ray_lighting.h"

#include <algorithm>
#include <cstring>

#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_textures.h"
#include "render/raytracing/ray_scene.h"
#include "render/render_log.h"
#include "render/render_matrix.h"

namespace detip::native::render::raytracing {

namespace {

constexpr uint32_t kRows = deferred::kMaxLightRows;
constexpr uint32_t kRooms = deferred::kMaxRooms;

// shaders/render_ray_light.hlsl's constants.
struct LightConstants {
  float inv_view_projection[4][4];
  float viewport[4];
  float camera[4];
  float soft[4];       // the sun disc's radius, a light's radius over its reach, the occlusion's reach, the offset off a surface per unit of distance
  uint32_t params[4];  // the half resolution's size, kFlag*, the frame
  float row_lights[kRows][4];
  uint32_t row_shadows[kRows][4];
  float row_ranges[kRows][4];
  float row_maps[kRows][4][4];
  float room_lights[kRooms * 2][4];
  float shadow_fade[4];  // RayLightingOptions::shadow_fade
};
static_assert(sizeof(LightConstants) <= 4096);

// shaders/render_ray_accumulate.hlsl's.
struct AccumulateConstants {
  float inv_view_projection[4][4];
  float prev_view_projection[4][4];
  float viewport[4];
  float prev_camera[4];
  uint32_t params[4];  // the half resolution's size, kFlagReversed | kFlagHistory
};

// shaders/render_ray_mask.hlsl's.
struct MaskConstants {
  float inv_view_projection[4][4];
  float viewport[4];
  float camera[4];
  uint32_t params[4];  // the history's size, 1 when the depth is reversed
};

// RayLightConstants::params.z (render_ray_light.hlsl) and RayAccumulateConstants::params.z.
constexpr uint32_t kFlagReversed = 1;
constexpr uint32_t kFlagShadows = 2;
constexpr uint32_t kFlagOcclusion = 4;
constexpr uint32_t kFlagHistory = 2;

constexpr uint32_t kGroup = 8;  // the compute entries' thread groups are 8 by 8

// The stylised look's sizes (docs/native_sdl_raytracing.md 12.2), at the shadows' softness 1: the sun as a disc of this
// radius (its tangent, about 1.1 degrees), a light as a sphere of this share of its reach; the occlusion's reach in
// world units; the rays' offset off the surface per unit of the point's distance from the camera.
constexpr float kSunRadius = 0.02f;
constexpr float kLightRadius = 0.03f;
constexpr float kOcclusionReach = 20.0f;
constexpr float kOffsetPerDistance = 0.0015f;

// The camera's place: the view's inverse's last row.
bool CameraOf(const View& view, float camera[3]) {
  double rows[4][4];
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      rows[r][c] = view.view.m[r][c];
    }
  }
  float inverse[4][4];
  if (!InvertRows(rows, inverse)) {
    return false;
  }
  std::copy_n(inverse[3], 3, camera);
  return true;
}

void ViewportOf(const frame::FrameContext& context, float out[4]) {
  const rhi::Viewport viewport = context.ViewViewport();
  out[0] = viewport.x;
  out[1] = viewport.y;
  out[2] = viewport.width;
  out[3] = viewport.height;
}

// The frame's ray traced lighting kept for what draws after the lighting (FrameRayLightOf).
struct KeptRayLight {
  uint64_t frame = ~uint64_t(0);
  FrameRayLight rays;
};

}  // namespace

const FrameRayLight& FrameRayLightOf(const frame::FrameContext& context) {
  static const FrameRayLight kNone;
  const KeptRayLight& kept = context.cache->Get<KeptRayLight>();
  return kept.frame == context.frame ? kept.rays : kNone;
}

bool RayLighting::EnsureBuffers(rhi::Device* device, uint32_t width, uint32_t height) {
  if (device_ == device && width_ == width && height_ == height && samples_ && history_[0] && history_[1]) {
    return true;
  }
  Clear();
  device_ = device;
  const auto make = [&](uint64_t bytes, const char* name) {
    rhi::BufferDesc desc;
    desc.size = bytes;
    desc.usage = rhi::kUsageStorage | rhi::kUsageComputeWrite;
    desc.name = name;
    return device->CreateBuffer(desc);
  };
  const uint64_t pixels = uint64_t(width) * height;
  samples_ = make(pixels * 8, "ray light samples");
  history_[0] = make(pixels * 16, "ray light history 0");
  history_[1] = make(pixels * 16, "ray light history 1");
  if (!samples_ || !history_[0] || !history_[1]) {
    LogError("raytracing: the ray traced lighting's buffers ({} by {}) could not be made", width, height);
    Clear();
    return false;
  }
  width_ = width;
  height_ = height;
  return true;
}

bool RayLighting::Record(frame::FrameContext& context, const View& view, const deferred::LightTable& lights, const rhi::Buffer* point_lights, const RayScene& scene, const RayLightingOptions& options, deferred::RayLightInputs* inputs) {
  shadows_ = false;
  const rhi::AccelerationStructure* top = scene.top();
  if (top == nullptr || point_lights == nullptr || !options.any() || scene.materials() == nullptr || scene.uvs() == nullptr) {
    return false;
  }
  rhi::Device* device = context.device;
  const rhi::ComputePipeline* trace = device->GetComputePipeline("RayLightCS");
  const rhi::ComputePipeline* gather = device->GetComputePipeline("RayAccumulateCS");
  if (!trace || !gather) {
    return false;
  }
  const uint32_t width = std::max(1u, (context.width + 1) / 2);
  const uint32_t height = std::max(1u, (context.height + 1) / 2);
  if (!EnsureBuffers(device, width, height)) {
    return false;
  }
  float camera[3];
  LightConstants trace_constants{};
  if (!CameraOf(view, camera) || !InverseViewProjection(view, trace_constants.inv_view_projection)) {
    return false;
  }
  const bool reversed = view.depth_range[0] > view.depth_range[1];
  const uint32_t flags = (options.shadows > 0.0f ? kFlagShadows : 0) | (options.occlusion > 0.0f ? kFlagOcclusion : 0);
  // The history is the frame before's when that frame gathered the same results of the same size.
  const bool history = have_history_ && last_frame_ + 1 == context.frame && last_flags_ == flags;

  ViewportOf(context, trace_constants.viewport);
  std::copy_n(camera, 3, trace_constants.camera);
  const float softness = std::max(options.shadows, 0.1f);
  trace_constants.soft[0] = kSunRadius * softness;
  trace_constants.soft[1] = kLightRadius * softness;
  trace_constants.soft[2] = kOcclusionReach;
  trace_constants.soft[3] = kOffsetPerDistance;
  trace_constants.params[0] = width;
  trace_constants.params[1] = height;
  trace_constants.params[2] = flags | (reversed ? kFlagReversed : 0);
  trace_constants.params[3] = seed_++;
  std::copy_n(options.shadow_fade, 4, trace_constants.shadow_fade);
  // Each sun lit row's widest shadow map's depth row (the outer of two cascades), whose near plane ends its sun rays;
  // the ground's rows (which take their shadow from the screen mask, drawn from the same maps) the first such row's; the
  // race's rows their own map's.
  const float* first_range = nullptr;
  const float (*first_map)[4] = nullptr;
  for (uint32_t i = 0; i < lights.count(); ++i) {
    const deferred::LightRow& row = lights.row(i);
    std::copy_n(row.sun_direction, 3, trace_constants.row_lights[i]);
    trace_constants.row_lights[i][3] = float(row.shadow[2]);
    trace_constants.row_shadows[i][0] = row.shadow[0];
    trace_constants.row_shadows[i][1] = row.shadow[3];
    if (row.shadow[2] == uint32_t(deferred::LightKind::kSun) && row.shadow[0] != uint32_t(deferred::SunShadow::kNone)) {
      const bool dual = row.shadow[0] == uint32_t(deferred::SunShadow::kDual);
      const float* range = dual ? row.outer_depth : row.inner_depth;
      const float (*map)[4] = dual ? row.outer_shadow : row.inner_shadow;
      std::copy_n(range, 4, trace_constants.row_ranges[i]);
      std::memcpy(trace_constants.row_maps[i], map, sizeof(trace_constants.row_maps[i]));
      if (first_range == nullptr) {
        first_range = range;
        first_map = map;
      }
    } else if (row.shadow[2] == uint32_t(deferred::LightKind::kRace)) {
      // The race's track: its own map's projection and depth row, as a single map's.
      std::copy_n(row.inner_depth, 4, trace_constants.row_ranges[i]);
      std::memcpy(trace_constants.row_maps[i], row.inner_shadow, sizeof(trace_constants.row_maps[i]));
    }
  }
  for (uint32_t i = 0; i < lights.count() && first_range != nullptr; ++i) {
    if (lights.row(i).shadow[2] == uint32_t(deferred::LightKind::kGround)) {
      std::copy_n(first_range, 4, trace_constants.row_ranges[i]);
      std::memcpy(trace_constants.row_maps[i], first_map, sizeof(trace_constants.row_maps[i]));
    }
  }
  for (uint32_t i = 0; i < lights.room_count(); ++i) {
    const deferred::RoomRow& room = lights.room(i);
    std::copy_n(room.position[0], 4, trace_constants.room_lights[i * 2]);
    std::copy_n(room.position[1], 4, trace_constants.room_lights[i * 2 + 1]);
  }

  rhi::CommandList* commands = context.commands;
  const rhi::TextureBinding depth = context.bindings->Slot(context.textures->Bind(commands, TargetRef(Target::kMainDepth)));
  const rhi::TextureBinding normal = context.bindings->Slot(context.textures->Bind(commands, TargetRef(Target::kGBufferNormal)));

  // 1. The samples.
  {
    const rhi::Buffer* written = samples_.get();
    commands->BeginComputePass(std::span(&written, 1));
    commands->SetComputePipeline(trace);
    const rhi::TextureBinding textures[] = {depth, normal, scene.atlas()};
    commands->SetTextures(rhi::Stage::kCompute, 0, textures);
    const rhi::Buffer* const storage[] = {scene.materials(), scene.uvs(), point_lights};
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, storage);
    commands->SetComputeAccelerationStructures(0, std::span(&top, 1));
    commands->PushUniforms(rhi::Stage::kCompute, 0, trace_constants);
    commands->Dispatch((width + kGroup - 1) / kGroup, (height + kGroup - 1) / kGroup);
    commands->EndComputePass();
  }

  // 2. Gathered with the history.
  const uint32_t previous = current_;
  current_ ^= 1u;
  {
    AccumulateConstants gather_constants{};
    std::memcpy(gather_constants.inv_view_projection, trace_constants.inv_view_projection, sizeof(gather_constants.inv_view_projection));
    std::memcpy(gather_constants.prev_view_projection, prev_view_projection_, sizeof(prev_view_projection_));
    std::copy_n(trace_constants.viewport, 4, gather_constants.viewport);
    std::copy_n(prev_camera_, 3, gather_constants.prev_camera);
    gather_constants.params[0] = width;
    gather_constants.params[1] = height;
    gather_constants.params[2] = (reversed ? kFlagReversed : 0) | (history ? kFlagHistory : 0);
    const rhi::Buffer* written = history_[current_].get();
    commands->BeginComputePass(std::span(&written, 1));
    commands->SetComputePipeline(gather);
    commands->SetTextures(rhi::Stage::kCompute, 0, std::span(&depth, 1));
    const rhi::Buffer* const storage[] = {samples_.get(), history_[previous].get()};
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, storage);
    commands->PushUniforms(rhi::Stage::kCompute, 0, gather_constants);
    commands->Dispatch((width + kGroup - 1) / kGroup, (height + kGroup - 1) / kGroup);
    commands->EndComputePass();
  }

  // This frame's camera for the next one's history.
  double view_projection[4][4];
  MultiplyRows(view.view.m, view.projection.m, view_projection);
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      prev_view_projection_[r][c] = float(view_projection[r][c]);
    }
  }
  std::copy_n(camera, 3, prev_camera_);
  std::copy_n(camera, 3, camera_);
  have_history_ = true;
  last_frame_ = context.frame;
  last_flags_ = flags;
  shadows_ = options.shadows > 0.0f;

  inputs->history = history_[current_].get();
  inputs->width = width;
  inputs->height = height;
  std::copy_n(camera, 3, inputs->camera);
  inputs->shadows = options.shadows > 0.0f;
  inputs->occlusion = options.occlusion;
  KeptRayLight& kept = context.cache->Get<KeptRayLight>();
  kept.frame = context.frame;
  kept.rays = {inputs->history, width, height, {camera[0], camera[1], camera[2]}, inputs->shadows, options.occlusion};
  if (!logged_) {
    LogInfo("raytracing: the first frame with ray traced lighting: shadows {}, occlusion {}, {} by {} samples", options.shadows, options.occlusion, width, height);
    logged_ = true;
  }
  return true;
}

void RayLighting::RecordScreenMask(frame::FrameContext& context, const View& view) {
  if (!shadows_ || !history_[current_] || deferred::RayLightInputs::View()) {
    return;
  }
  rhi::Device* device = context.device;
  rhi::GraphicsPipelineDesc desc;
  context.TargetFormats(desc);
  const rhi::GraphicsPipeline*& pipeline = mask_pipelines_[uint32_t(desc.colour_formats[0])];
  if (!pipeline) {
    desc.vertex = device->GetShader(rhi::Stage::kVertex, "DeferredLightVS");
    desc.fragment = device->GetShader(rhi::Stage::kFragment, "RayScreenMaskPS");
    if (!desc.vertex || !desc.fragment) {
      return;
    }
    desc.raster.cull = rhi::CullMode::kNone;
    desc.blend[0].write_mask = rhi::kWriteRed;
    pipeline = device->GetPipeline(desc);
    if (!pipeline) {
      LogError("raytracing: the screen mask's pipeline could not be made");
      return;
    }
  }
  MaskConstants constants{};
  if (!InverseViewProjection(view, constants.inv_view_projection)) {
    return;
  }
  ViewportOf(context, constants.viewport);
  std::copy_n(camera_, 3, constants.camera);
  constants.params[0] = width_;
  constants.params[1] = height_;
  constants.params[2] = view.depth_range[0] > view.depth_range[1] ? 1 : 0;
  rhi::CommandList* commands = context.commands;
  const rhi::TextureBinding depth = context.bindings->Slot(context.textures->Bind(commands, TargetRef(Target::kMainDepth)));
  context.Resume();
  commands->SetPipeline(pipeline);
  commands->SetViewport(context.FullViewport());
  commands->SetScissor(context.FullScissor());
  commands->SetTextures(rhi::Stage::kFragment, 0, std::span(&depth, 1));
  const rhi::Buffer* history = history_[current_].get();
  commands->SetStorageBuffers(rhi::Stage::kFragment, 0, std::span(&history, 1));
  commands->PushUniforms(rhi::Stage::kFragment, 0, constants);
  commands->Draw(3);
}

void RayLighting::Clear() {
  samples_.reset();
  history_[0].reset();
  history_[1].reset();
  width_ = 0;
  height_ = 0;
  have_history_ = false;
  shadows_ = false;
  mask_pipelines_.clear();
  device_ = nullptr;
}

}  // namespace raytracing
