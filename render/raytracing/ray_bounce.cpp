#include "render/raytracing/ray_bounce.h"

#include <algorithm>
#include <cmath>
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

// The grid (docs/native_sdl_raytracing.md 13.1): kGridX by kGridY by kGridZ probes kSpacing world units apart, y up,
// centred kAhead of the grid's width in front of the camera, its lowest level kBelow cells under that point.
constexpr uint32_t kGridX = 32;
constexpr uint32_t kGridY = 8;
constexpr uint32_t kGridZ = 32;
constexpr uint32_t kProbes = kGridX * kGridY * kGridZ;
constexpr float kSpacing = 14.0f;
constexpr float kAhead = 0.3f;
constexpr int32_t kBelow = 3;
// A probe's words (render_ray_bounce.hlsl kProbeWords): the bounce's and the glow's ambient cubes (6 directions, RGB),
// how much of what its rays hit they hit from the front, how many frames it has gathered, and its cell.
constexpr uint32_t kProbeWords = 40;
constexpr uint32_t kGroup = 8;  // the apply's thread groups are 8 by 8

// shaders/render_ray_bounce.hlsl's constants.
struct TraceConstants {
  int32_t grid_cell[4];        // xyz the grid's first cell, w unused
  float grid[4];               // x the spacing, y how far a bounce ray goes, z the least share a sample is blended in at, w the offset off a hit
  uint32_t params[4];          // x, y, z the grid's size, w the frame (which half of the probes it updates, and the seed)
  float sun_direction[4];      // xyz the way the sun's light travels, w 1 when the frame has a sun
  float sun_colour[4];         // its colour (times the scene's), w unused
  float room_lights[deferred::kMaxRooms * 2][4];   // room r's two lights at 2r and 2r + 1: xyz where, w the scale of their fall off
  float room_colours[deferred::kMaxRooms * 2][4];  // their colour times the intensity, w the intensity (0 for none)
  float rotation[3][4];        // the frame's turn of the rays' directions (rows)
  float room_maps[deferred::kMaxRooms * 2][4][4];  // the room's row's world to each spot's projective space
  float room_orientation[deferred::kMaxRooms * 3][4];  // mode 5: the second light's orientation rows, its gobo's lookup
  float room_unit[deferred::kMaxRooms][4];             // mode 5: where that lookup measures from
  uint32_t room_flags[4];      // x, y each room's flags (deferred::RoomRow::flags), z the rooms
  float emit[4];               // x the emitters' gain (ray_emitters.h), y the nearest their light is measured from, z 1 when the glow is traced
};

// The trace's texture slots (shaders/render_ray_bounce.hlsl): the ray scene's array, each room's two projected textures,
// then each room's second light's cube gobo, then the glowing textures.
constexpr uint32_t kTraceProjectorSlot = 1;
constexpr uint32_t kTraceGoboSlot = kTraceProjectorSlot + deferred::kMaxRooms * 2;
constexpr uint32_t kTraceEmitterSlot = kTraceGoboSlot + deferred::kMaxRooms;
constexpr uint32_t kTraceTextures = kTraceEmitterSlot + 1;

struct ApplyConstants {
  float inv_view_projection[4][4];
  float viewport[4];
  float camera[4];
  int32_t grid_cell[4];
  float grid[4];        // x the spacing, y the normal's offset in cells, z the bounce's strength, w the glow's
  uint32_t params[4];   // x, y the half resolution's size, z 1 when the depth is reversed, w the grid's x size
  uint32_t grid_size[4];
};

// The stylised look (docs/native_sdl_raytracing.md 13.2): how far a bounce ray looks, the least share a probe's new sample
// takes (so it follows moving lights within about a second and holds steady against the rays' noise), and the strengths
// of the bounce and the glow at the option's 1 (Normal).
constexpr float kBounceReach = 160.0f;
constexpr float kLeastBlend = 0.05f;
constexpr float kHitOffset = 0.05f;
constexpr float kNormalOffset = 0.3f;
constexpr float kBounceGain = 1.0f;
// The nearest the emitters' light is measured from in the bounce (world units): what a bounce ray hits right by a glowing
// triangle is lit as if this far from it, as the probes, kSpacing apart, hold nothing finer; nearer, the few points
// that landed beside a glowing thing lit their probes far past their neighbours, a blotch that came and went.
constexpr float kBounceEmitterNearest = 4.0f;

// The camera's place and the way it looks, from the view's inverse (its last row, and its third row's opposite).
bool CameraOf(const View& view, float camera[3], float forward[3]) {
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
  const float length = std::sqrt(inverse[2][0] * inverse[2][0] + inverse[2][1] * inverse[2][1] + inverse[2][2] * inverse[2][2]);
  for (int i = 0; i < 3; ++i) {
    forward[i] = length > 0.0f ? -inverse[2][i] / length : 0.0f;
  }
  return true;
}

// A random turn (a unit quaternion's matrix, rows), so each frame's rays leave in new directions.
void RandomRotation(uint32_t seed, float out[3][4]) {
  auto next = [&seed]() {
    seed = seed * 747796405u + 2891336453u;
    uint32_t word = ((seed >> ((seed >> 28u) + 4u)) ^ seed) * 277803737u;
    word = (word >> 22u) ^ word;
    return float(word >> 8) * (1.0f / 16777216.0f);
  };
  const float u1 = next(), u2 = next() * 6.2831853f, u3 = next() * 6.2831853f;
  const float a = std::sqrt(1.0f - u1), b = std::sqrt(u1);
  const float x = a * std::sin(u2), y = a * std::cos(u2), z = b * std::sin(u3), w = b * std::cos(u3);
  const float m[3][3] = {{1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)},
                         {2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)},
                         {2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)}};
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 3; ++c) {
      out[r][c] = m[r][c];
    }
    out[r][3] = 0.0f;
  }
}

// The frame's bounce result kept for the passes after the opaque step.
struct KeptBounce {
  uint64_t frame = ~uint64_t(0);
  FrameBounce bounce;
};

}  // namespace

bool BounceView() {
  static const bool on = [] {
    const char* value = std::getenv("DETIP_BOUNCE_VIEW");
    return value != nullptr && value[0] == '1';
  }();
  return on;
}

const FrameBounce& FrameBounceOf(const frame::FrameContext& context) {
  static const FrameBounce kNone;
  const KeptBounce& kept = context.cache->Get<KeptBounce>();
  return kept.frame == context.frame ? kept.bounce : kNone;
}

bool RayBounce::EnsureBuffers(rhi::Device* device, uint32_t width, uint32_t height) {
  if (device_ == device && width_ == width && height_ == height && result_ && probes_[0] && probes_[1]) {
    return true;
  }
  const bool same_device = device_ == device && probes_[0] && probes_[1];
  device_ = device;
  const auto make = [&](uint64_t bytes, const char* name) {
    rhi::BufferDesc desc;
    desc.size = bytes;
    desc.usage = rhi::kUsageStorage | rhi::kUsageComputeWrite;
    desc.name = name;
    return device->CreateBuffer(desc);
  };
  if (!same_device) {
    probes_[0] = make(uint64_t(kProbes) * kProbeWords * 4, "ray bounce probes 0");
    probes_[1] = make(uint64_t(kProbes) * kProbeWords * 4, "ray bounce probes 1");
    have_probes_ = false;
  }
  result_ = make(uint64_t(width) * height * 16, "ray bounce result");
  if (!probes_[0] || !probes_[1] || !result_) {
    LogError("raytracing: the bounce's buffers ({} by {}) could not be made", width, height);
    Clear();
    return false;
  }
  width_ = width;
  height_ = height;
  return true;
}

bool RayBounce::Record(frame::FrameContext& context, const View& view, const deferred::LightTable& lights, const RayScene& scene, const FrameEmitters& emitters, const RayBounceOptions& options, deferred::RayLightInputs* inputs) {
  const rhi::AccelerationStructure* top = scene.top();
  if (top == nullptr || emitters.triangles == nullptr || options.strength <= 0.0f || scene.materials() == nullptr || scene.uvs() == nullptr) {
    return false;
  }
  // One view a frame: a second deferred step in the same frame (a picture in picture view) takes none, so the probes
  // and the result stay the first's, which its lighting and the night's glow read.
  if (have_probes_ && last_frame_ == context.frame) {
    return false;
  }
  rhi::Device* device = context.device;
  const rhi::ComputePipeline* trace = device->GetComputePipeline("RayBounceTraceCS");
  const rhi::ComputePipeline* apply = device->GetComputePipeline("RayBounceApplyCS");
  if (!trace || !apply) {
    return false;
  }
  const uint32_t width = std::max(1u, (context.width + 1) / 2);
  const uint32_t height = std::max(1u, (context.height + 1) / 2);
  if (!EnsureBuffers(device, width, height)) {
    return false;
  }
  float camera[3], forward[3];
  ApplyConstants apply_constants{};
  if (!CameraOf(view, camera, forward) || !InverseViewProjection(view, apply_constants.inv_view_projection)) {
    return false;
  }

  // The grid's first cell: centred ahead of the camera, in whole cells so the probes stay where they are as it moves.
  const float ahead = float(kGridX) * kSpacing * kAhead;
  int32_t cell[3];
  const int32_t size[3] = {int32_t(kGridX), int32_t(kGridY), int32_t(kGridZ)};
  for (int i = 0; i < 3; ++i) {
    const float focus = camera[i] + forward[i] * ahead;
    cell[i] = int32_t(std::floor(focus / kSpacing)) - (i == 1 ? kBelow : size[i] / 2);
  }

  TraceConstants trace_constants{};
  std::copy_n(cell, 3, trace_constants.grid_cell);
  trace_constants.grid[0] = kSpacing;
  trace_constants.grid[1] = kBounceReach;
  trace_constants.grid[2] = kLeastBlend;
  trace_constants.grid[3] = kHitOffset;
  trace_constants.params[0] = kGridX;
  trace_constants.params[1] = kGridY;
  trace_constants.params[2] = kGridZ;
  trace_constants.params[3] = seed_++;
  // The scene's sun: the first sun lit row's (the garden's); the rooms' lights, each room's two (Look Inside's bedroom,
  // the mate room, the rooms of a house seen together).
  for (uint32_t i = 0; i < lights.count(); ++i) {
    const deferred::LightRow& row = lights.row(i);
    if (row.shadow[2] == uint32_t(deferred::LightKind::kSun)) {
      std::copy_n(row.sun_direction, 3, trace_constants.sun_direction);
      trace_constants.sun_direction[3] = 1.0f;
      std::copy_n(row.sun_colour, 3, trace_constants.sun_colour);
      break;
    }
  }
  const uint32_t rooms = std::min(lights.room_count(), deferred::kMaxRooms);
  trace_constants.room_flags[2] = rooms;
  for (uint32_t r = 0; r < rooms; ++r) {
    const deferred::RoomRow& room = lights.room(r);
    for (uint32_t k = 0; k < 2; ++k) {
      std::copy_n(room.position[k], 4, trace_constants.room_lights[r * 2 + k]);
      std::copy_n(room.colour[k], 4, trace_constants.room_colours[r * 2 + k]);
    }
    for (uint32_t k = 0; k < 3; ++k) {
      std::copy_n(room.orientation[k], 4, trace_constants.room_orientation[r * 3 + k]);
    }
    std::copy_n(room.unit_position, 4, trace_constants.room_unit[r]);
    trace_constants.room_flags[r] = room.flags[0];
    // The spots' maps: the room's row's projections (the first row lit by the room).
    for (uint32_t i = 0; i < lights.count(); ++i) {
      const deferred::LightRow& row = lights.row(i);
      if (row.shadow[2] == uint32_t(deferred::LightKind::kRoom) && row.shadow[3] == r) {
        std::memcpy(trace_constants.room_maps[r * 2], row.inner_shadow, sizeof(trace_constants.room_maps[0]));
        std::memcpy(trace_constants.room_maps[r * 2 + 1], row.outer_shadow, sizeof(trace_constants.room_maps[0]));
        break;
      }
    }
  }
  RandomRotation(seed_ * 2654435761u + 17u, trace_constants.rotation);
  // The emitters: the light they give what the bounce rays hit, and the glow at the probes unless the ray traced lights
  // light it at each pixel.
  const bool direct = options.lights > 0.0f;
  trace_constants.emit[0] = kEmitterGain * (direct ? options.lights : 1.0f);
  trace_constants.emit[1] = kBounceEmitterNearest;
  trace_constants.emit[2] = direct ? 0.0f : 1.0f;

  // The probes of the frame before, when it had them; else every probe starts again.
  const bool history = have_probes_ && last_frame_ + 1 == context.frame;
  const uint32_t previous = current_;
  current_ ^= 1u;
  if (!history) {
    trace_constants.grid_cell[3] = 1;  // no history: every slot starts again
  }

  rhi::CommandList* commands = context.commands;
  // 1. The probes.
  {
    const rhi::Buffer* written = probes_[current_].get();
    // The rooms' projected textures and cube gobos, bound before the pass (as the lighting pass binds them,
    // deferred_lighting.cpp RecordLighting).
    const frame::FrameBindings& bindings = *context.bindings;
    std::array<rhi::TextureBinding, kTraceTextures> textures{};
    textures[0] = scene.atlas();
    for (uint32_t r = 0; r < deferred::kMaxRooms; ++r) {
      const bool held = r < rooms;
      const bool cube = held && (lights.room(r).flags[0] & deferred::kRoomGoboCube) != 0 && lights.projectors(r)[1].texture;
      for (uint32_t k = 0; k < 2; ++k) {
        const TextureRef* projector = held ? &lights.projectors(r)[k] : nullptr;
        const bool flat = projector != nullptr && projector->texture && !(k == 1 && cube);
        textures[kTraceProjectorSlot + r * 2 + k] = flat ? bindings.Slot(context.textures->Bind(commands, *projector)) : bindings.Empty();
      }
      textures[kTraceGoboSlot + r] = cube ? bindings.Slot(context.textures->Bind(commands, lights.projectors(r)[1]), TextureKind::kCube) : bindings.Empty(TextureKind::kCube);
    }
    textures[kTraceEmitterSlot] = emitters.textures;
    commands->BeginComputePass(std::span(&written, 1));
    commands->SetComputePipeline(trace);
    commands->SetTextures(rhi::Stage::kCompute, 0, textures);
    const rhi::Buffer* const storage[] = {scene.materials(), scene.uvs(), emitters.triangles, emitters.powers, probes_[previous].get()};
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, storage);
    commands->SetComputeAccelerationStructures(0, std::span(&top, 1));
    commands->PushUniforms(rhi::Stage::kCompute, 0, trace_constants);
    commands->Dispatch(kProbes);
    commands->EndComputePass();
  }

  // 2. The frame's pixels.
  const rhi::Viewport viewport = context.ViewViewport();
  apply_constants.viewport[0] = viewport.x;
  apply_constants.viewport[1] = viewport.y;
  apply_constants.viewport[2] = viewport.width;
  apply_constants.viewport[3] = viewport.height;
  std::copy_n(camera, 3, apply_constants.camera);
  std::copy_n(cell, 3, apply_constants.grid_cell);
  apply_constants.grid[0] = kSpacing;
  apply_constants.grid[1] = kNormalOffset;
  apply_constants.grid[2] = kBounceGain * options.strength;
  apply_constants.grid[3] = options.lights > 0.0f ? 0.0f : kEmitterGain * options.strength;
  apply_constants.params[0] = width;
  apply_constants.params[1] = height;
  apply_constants.params[2] = view.depth_range[0] > view.depth_range[1] ? 1 : 0;
  apply_constants.params[3] = BounceView() ? 1 : 0;
  apply_constants.grid_size[0] = kGridX;
  apply_constants.grid_size[1] = kGridY;
  apply_constants.grid_size[2] = kGridZ;
  {
    const rhi::TextureBinding depth = context.bindings->Slot(context.textures->Bind(commands, TargetRef(Target::kMainDepth)));
    const rhi::TextureBinding normal = context.bindings->Slot(context.textures->Bind(commands, TargetRef(Target::kGBufferNormal)));
    const rhi::Buffer* written = result_.get();
    commands->BeginComputePass(std::span(&written, 1));
    commands->SetComputePipeline(apply);
    const rhi::TextureBinding textures[] = {depth, normal};
    commands->SetTextures(rhi::Stage::kCompute, 0, textures);
    const rhi::Buffer* probes = probes_[current_].get();
    commands->SetStorageBuffers(rhi::Stage::kCompute, 0, std::span(&probes, 1));
    commands->PushUniforms(rhi::Stage::kCompute, 0, apply_constants);
    commands->Dispatch((width + kGroup - 1) / kGroup, (height + kGroup - 1) / kGroup);
    commands->EndComputePass();
  }

  have_probes_ = true;
  last_frame_ = context.frame;
  KeptBounce& kept = context.cache->Get<KeptBounce>();
  kept.frame = context.frame;
  kept.bounce = {result_.get(), width, height, probes_[current_].get(), {}};
  BounceGrid& grid = kept.bounce.grid;
  std::copy_n(cell, 3, grid.cell);
  grid.size[0] = kGridX;
  grid.size[1] = kGridY;
  grid.size[2] = kGridZ;
  std::copy_n(apply_constants.grid, 4, grid.params);
  std::copy_n(camera, 3, grid.camera);
  grid.result[0] = width;
  grid.result[1] = height;

  inputs->bounce = result_.get();
  inputs->bounce_width = width;
  inputs->bounce_height = height;
  std::copy_n(camera, 3, inputs->bounce_camera);
  inputs->bounce_view = BounceView();
  if (!logged_) {
    LogInfo("raytracing: the first frame with the ray traced bounce: strength {}, {} probes from cell ({}, {}, {}), {} by {} pixels", options.strength, kProbes, cell[0], cell[1], cell[2], width, height);
    logged_ = true;
  }
  return true;
}

void RayBounce::Clear() {
  probes_[0].reset();
  probes_[1].reset();
  result_.reset();
  width_ = 0;
  height_ = 0;
  have_probes_ = false;
  device_ = nullptr;
}

}  // namespace raytracing
