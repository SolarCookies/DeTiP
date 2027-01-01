#include "render/raytracing/ray_direct.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_textures.h"
#include "render/raytracing/ray_emitters.h"
#include "render/raytracing/ray_scene.h"
#include "render/render_log.h"
#include "render/render_matrix.h"

namespace detip::native::render::raytracing {

namespace {

// A reservoir's, a sample's and the gathered result's bytes a half resolution pixel (shaders/render_ray_direct_common.hlsli,
// render_ray_direct_accumulate.hlsl).
constexpr uint32_t kReservoirBytes = 48;
constexpr uint32_t kSampleBytes = 16;
constexpr uint32_t kResultBytes = 24;

constexpr uint32_t kGroup = 8;  // the compute entries' thread groups are 8 by 8

// The resampling: the candidates a pixel picks each frame, the frame before's candidates a reservoir keeps (in this
// frame's, so a light that moves or goes out is forgotten within a few frames), the neighbours each pixel takes in and how
// far round it they are (in half resolution pixels).
constexpr uint32_t kCandidates = 4;
constexpr float kHistoryCandidates = 8.0f;
constexpr uint32_t kNeighbours = 4;
constexpr float kNeighbourReach = 12.0f;
// The rays' offset off the surface per unit of the point's distance from the camera (render_ray_light.hlsl's).
constexpr float kOffsetPerDistance = 0.0015f;

// shaders/render_ray_direct.hlsl's and render_ray_direct_spatial.hlsl's constants.
struct DirectConstants {
  float inv_view_projection[4][4];
  float prev_view_projection[4][4];
  float viewport[4];
  float camera[4];       // xyz, w the offset off a surface per unit of distance
  float prev_camera[4];
  uint32_t params[4];    // x, y the half resolution's size, z kFlag*, w the frame (the seed)
  float emit[4];         // x the emitters' strength, y kEmitterNearest, z kHistoryCandidates, w kNeighbourReach
  uint32_t counts[4];    // x kCandidates, y kNeighbours
};

// shaders/render_ray_direct_filter.hlsl's: x, y the half resolution's size, z the taps' step.
struct FilterConstants {
  uint32_t params[4];
};
// The filter's passes, their taps this many pixels apart.
constexpr uint32_t kFilterSteps[] = {1, 2};

// shaders/render_ray_direct_accumulate.hlsl's.
struct AccumulateConstants {
  float inv_view_projection[4][4];
  float prev_view_projection[4][4];
  float viewport[4];
  float prev_camera[4];
  uint32_t params[4];  // x, y the half resolution's size, z kFlag*
};

constexpr uint32_t kFlagReversed = 1;
constexpr uint32_t kFlagHistory = 2;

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

// The frame's result kept for the passes after the opaque step.
struct KeptDirect {
  uint64_t frame = ~uint64_t(0);
  FrameRayDirect direct;
};

}  // namespace

bool RayDirectView() {
  static const bool on = [] {
    const char* value = std::getenv("DETIP_RAY_LIGHTS_VIEW");
    return value != nullptr && value[0] == '1';
  }();
  return on;
}

const FrameRayDirect& FrameRayDirectOf(const frame::FrameContext& context) {
  static const FrameRayDirect kNone;
  const KeptDirect& kept = context.cache->Get<KeptDirect>();
  return kept.frame == context.frame ? kept.direct : kNone;
}

bool RayDirect::EnsureBuffers(rhi::Device* device, uint32_t width, uint32_t height) {
  if (device_ == device && width_ == width && height_ == height && temporal_ && kept_ && samples_ && history_[0] && history_[1] && filtered_[0] && filtered_[1]) {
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
  temporal_ = make(pixels * kReservoirBytes, "ray lights reservoirs");
  kept_ = make(pixels * kReservoirBytes, "ray lights reservoirs kept");
  samples_ = make(pixels * kSampleBytes, "ray lights samples");
  history_[0] = make(pixels * kResultBytes, "ray lights history 0");
  history_[1] = make(pixels * kResultBytes, "ray lights history 1");
  filtered_[0] = make(pixels * kResultBytes, "ray lights filtered 0");
  filtered_[1] = make(pixels * kResultBytes, "ray lights filtered 1");
  if (!temporal_ || !kept_ || !samples_ || !history_[0] || !history_[1] || !filtered_[0] || !filtered_[1]) {
    LogError("raytracing: the ray traced lights' buffers ({} by {}) could not be made", width, height);
    Clear();
    return false;
  }
  width_ = width;
  height_ = height;
  return true;
}

bool RayDirect::Record(frame::FrameContext& context, const View& view, const RayScene& scene, const FrameEmitters& emitters, const RayDirectOptions& options, deferred::RayLightInputs* inputs) {
  const rhi::AccelerationStructure* top = scene.top();
  if (top == nullptr || options.strength <= 0.0f || scene.materials() == nullptr || scene.uvs() == nullptr) {
    return false;
  }
  if (emitters.count == 0 || emitters.triangles == nullptr) {
    have_history_ = false;  // nothing glows this frame: the history starts again with the next emitter
    return false;
  }
  rhi::Device* device = context.device;
  const rhi::ComputePipeline* candidates = device->GetComputePipeline("RayDirectCS");
  const rhi::ComputePipeline* spatial = device->GetComputePipeline("RayDirectSpatialCS");
  const rhi::ComputePipeline* gather = device->GetComputePipeline("RayDirectAccumulateCS");
  const rhi::ComputePipeline* filter = device->GetComputePipeline("RayDirectFilterCS");
  if (!candidates || !spatial || !gather || !filter) {
    return false;
  }
  const uint32_t width = std::max(1u, (context.width + 1) / 2);
  const uint32_t height = std::max(1u, (context.height + 1) / 2);
  if (!EnsureBuffers(device, width, height)) {
    return false;
  }
  float camera[3];
  DirectConstants constants{};
  if (!CameraOf(view, camera) || !InverseViewProjection(view, constants.inv_view_projection)) {
    return false;
  }
  const bool reversed = view.depth_range[0] > view.depth_range[1];
  const bool history = have_history_ && last_frame_ + 1 == context.frame;
  const rhi::Viewport viewport = context.ViewViewport();
  std::memcpy(constants.prev_view_projection, prev_view_projection_, sizeof(prev_view_projection_));
  constants.viewport[0] = viewport.x;
  constants.viewport[1] = viewport.y;
  constants.viewport[2] = viewport.width;
  constants.viewport[3] = viewport.height;
  std::copy_n(camera, 3, constants.camera);
  constants.camera[3] = kOffsetPerDistance;
  std::copy_n(prev_camera_, 3, constants.prev_camera);
  constants.params[0] = width;
  constants.params[1] = height;
  constants.params[2] = (reversed ? kFlagReversed : 0) | (history ? kFlagHistory : 0);
  constants.params[3] = seed_++;
  constants.emit[0] = options.strength * kEmitterGain;
  constants.emit[1] = kEmitterNearest;
  constants.emit[2] = kHistoryCandidates;
  constants.emit[3] = kNeighbourReach;
  constants.counts[0] = kCandidates;
  constants.counts[1] = kNeighbours;

  rhi::CommandList* commands = context.commands;
  const rhi::TextureBinding depth = context.bindings->Slot(context.textures->Bind(commands, TargetRef(Target::kMainDepth)));
  const rhi::TextureBinding normal = context.bindings->Slot(context.textures->Bind(commands, TargetRef(Target::kGBufferNormal)));

  // 1. The candidates, their shadow, and the frame before's reservoirs.
  {
    const rhi::Buffer* written = temporal_.get();
    commands->BeginComputePass(std::span(&written, 1));
    commands->SetComputePipeline(candidates);
    const rhi::TextureBinding textures[] = {depth, normal, scene.atlas(), emitters.textures};
    commands->SetTextures(rhi::Stage::kCompute, 0, textures);
    const rhi::Buffer* const storage[] = {scene.materials(), scene.uvs(), emitters.triangles, emitters.powers, kept_.get()};
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, storage);
    commands->SetComputeAccelerationStructures(0, std::span(&top, 1));
    commands->PushUniforms(rhi::Stage::kCompute, 0, constants);
    commands->Dispatch((width + kGroup - 1) / kGroup, (height + kGroup - 1) / kGroup);
    commands->EndComputePass();
  }

  // 2. The neighbours' reservoirs, the kept point's shadow and the pixels' light.
  {
    const rhi::Buffer* const written[] = {kept_.get(), samples_.get()};
    commands->BeginComputePass(written);
    commands->SetComputePipeline(spatial);
    const rhi::TextureBinding textures[] = {depth, normal, scene.atlas()};
    commands->SetTextures(rhi::Stage::kCompute, 0, textures);
    const rhi::Buffer* const storage[] = {scene.materials(), scene.uvs(), temporal_.get()};
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, storage);
    commands->SetComputeAccelerationStructures(0, std::span(&top, 1));
    commands->PushUniforms(rhi::Stage::kCompute, 0, constants);
    commands->Dispatch((width + kGroup - 1) / kGroup, (height + kGroup - 1) / kGroup);
    commands->EndComputePass();
  }

  // 3. Gathered with the history.
  const uint32_t previous = current_;
  current_ ^= 1u;
  {
    AccumulateConstants gather_constants{};
    std::memcpy(gather_constants.inv_view_projection, constants.inv_view_projection, sizeof(gather_constants.inv_view_projection));
    std::memcpy(gather_constants.prev_view_projection, prev_view_projection_, sizeof(prev_view_projection_));
    std::copy_n(constants.viewport, 4, gather_constants.viewport);
    std::copy_n(prev_camera_, 3, gather_constants.prev_camera);
    gather_constants.params[0] = width;
    gather_constants.params[1] = height;
    gather_constants.params[2] = constants.params[2];
    const rhi::Buffer* written = history_[current_].get();
    commands->BeginComputePass(std::span(&written, 1));
    commands->SetComputePipeline(gather);
    const rhi::TextureBinding textures[] = {depth, normal};
    commands->SetTextures(rhi::Stage::kCompute, 0, textures);
    const rhi::Buffer* const storage[] = {samples_.get(), history_[previous].get()};
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, storage);
    commands->PushUniforms(rhi::Stage::kCompute, 0, gather_constants);
    commands->Dispatch((width + kGroup - 1) / kGroup, (height + kGroup - 1) / kGroup);
    commands->EndComputePass();
  }

  // 4. Filtered, from the history into the first buffer and from it into the second.
  const rhi::Buffer* source = history_[current_].get();
  for (uint32_t pass = 0; pass < std::size(kFilterSteps); ++pass) {
    FilterConstants filter_constants{};
    filter_constants.params[0] = width;
    filter_constants.params[1] = height;
    filter_constants.params[2] = kFilterSteps[pass];
    const rhi::Buffer* written = filtered_[pass].get();
    commands->BeginComputePass(std::span(&written, 1));
    commands->SetComputePipeline(filter);
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, std::span(&source, 1));
    commands->PushUniforms(rhi::Stage::kCompute, 0, filter_constants);
    commands->Dispatch((width + kGroup - 1) / kGroup, (height + kGroup - 1) / kGroup);
    commands->EndComputePass();
    source = written;
  }
  const rhi::Buffer* result = source;

  // This frame's camera for the next one's history.
  double view_projection[4][4];
  MultiplyRows(view.view.m, view.projection.m, view_projection);
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      prev_view_projection_[r][c] = float(view_projection[r][c]);
    }
  }
  std::copy_n(camera, 3, prev_camera_);
  have_history_ = true;
  last_frame_ = context.frame;

  KeptDirect& kept = context.cache->Get<KeptDirect>();
  kept.frame = context.frame;
  kept.direct.result = result;
  kept.direct.width = width;
  kept.direct.height = height;
  std::copy_n(camera, 3, kept.direct.camera);
  inputs->direct = result;
  inputs->direct_width = width;
  inputs->direct_height = height;
  std::copy_n(camera, 3, inputs->direct_camera);
  if (!logged_) {
    LogInfo("raytracing: the first frame with ray traced lights: {} emitting triangles, strength {}, {} by {} pixels", emitters.count, options.strength, width, height);
    logged_ = true;
  }
  return true;
}

void RayDirect::Clear() {
  temporal_.reset();
  kept_.reset();
  samples_.reset();
  history_[0].reset();
  history_[1].reset();
  filtered_[0].reset();
  filtered_[1].reset();
  width_ = 0;
  height_ = 0;
  have_history_ = false;
  device_ = nullptr;
}

}  // namespace detip::native::render::raytracing
