#include "render/deferred/deferred_lighting.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <span>
#include <vector>

#include "render/frame/frame_bindings.h"
#include "render/frame/frame_cache.h"
#include "render/frame/frame_context.h"
#include "render/frame/frame_depth_resolve.h"
#include "render/frame/frame_target.h"
#include "render/frame/frame_targets.h"
#include "render/frame/frame_textures.h"
#include "render/render_log.h"
#include "render/render_matrix.h"
#include "render/render_quality.h"

namespace detip::native::render::deferred {

namespace {

// shaders/render_deferred.hlsl's constants, row for row.
struct LightingConstants {
  float inv_view_projection[4][4];  // the game's clip space back to the world (row vectors)
  float viewport[4];                // the fill's viewport in pixels: x, y, width, height
  uint32_t params[4];               // x the rows, y 1 when the scene's depth is reversed, z the improved looks, w the LightingOutput
  float ray_camera[4];              // the ray traced lighting's camera (RayLightInputs)
  uint32_t ray[4];                  // its history's width and height, z kRay* below, w the occlusion's strength (100 the house style's)
  LightRow rows[kMaxLightRows];
};
static_assert(sizeof(LightingConstants) <= 4096, "the lighting pass' constants stay within one 4 KB block");

// The rooms, at fragment uniform slot 1.
struct RoomConstants {
  RoomRow rooms[kMaxRooms];
};

// The fragment slots (shaders/render_deferred.hlsl): the five G-buffer targets, the scene's depth, the two shadow maps,
// each room's two projected textures, the screen mask and the rooms' cube shadow map.
constexpr uint32_t kDepthSlot = 5;
constexpr uint32_t kInnerShadowSlot = 6;
constexpr uint32_t kOuterShadowSlot = 7;
constexpr uint32_t kProjectorSlot = 8;
constexpr uint32_t kScreenMaskSlot = kProjectorSlot + kMaxRooms * 2;  // the ground's shadow, for Soft Shadows
constexpr uint32_t kCubeShadowSlot = kScreenMaskSlot + 1;
constexpr uint32_t kGoboCubeSlot = kCubeShadowSlot + 1;  // each room's mode 5 cube gobo
constexpr uint32_t kSlots = kGoboCubeSlot + kMaxRooms;

// LightingConstants::ray's z (shaders/render_deferred.hlsl kRayTraced*).
constexpr uint32_t kRayTracedShadows = 1;
constexpr uint32_t kRayTracedOcclusion = 2;
constexpr uint32_t kRayView = 4;
constexpr uint32_t kRayBounce = 8;
constexpr uint32_t kRayBounceView = 16;
constexpr uint32_t kRayDirect = 32;  // the ray traced lights' light in the point lights' place
constexpr uint32_t kLightTestWhite = 64;  // the white light test (render/render_quality.h): every surface white


// The point lights' buffer (shaders/render_lighting.hlsli PointLightsAt): a header of four words, kMaxPointLights lights
// of eight words, then a tile's count and its lights' indices, kTileWords words a tile of kTileSize pixels square.
constexpr uint32_t kTileSize = 64;
constexpr uint32_t kTileWords = 32;
constexpr uint32_t kHeaderWords = 4;
constexpr uint32_t kLightWords = 8;
constexpr uint32_t kFirstTileWord = kHeaderWords + kMaxPointLights * kLightWords;

// Whether two texture references name the same texture, frame and sampling.
bool SameTexture(const TextureRef& a, const TextureRef& b) {
  return a.texture == b.texture && a.frame == b.frame && a.sampling == b.sampling;
}

constexpr Target kGBuffer[] = {Target::kGBufferBase, Target::kGBufferNormal, Target::kGBufferSpecular, Target::kGBufferRim, Target::kGBufferEmissive};

// The lighting pass's shaders and pipelines on the frame's device, kept in the frame's cache. Render thread only.
class LightingResources {
 public:
  // The pass's pipeline into the colour target of `context`; when warming (Renderer::WarmDeferred), handed to a pipeline
  // worker instead of waited for: null with *pending set until it is made.
  const rhi::GraphicsPipeline* Pipeline(const frame::FrameContext& context, bool warm = false, bool* pending = nullptr) {
    Use(context.device);
    if (!vs_ || !ps_) {
      return nullptr;
    }
    rhi::GraphicsPipelineDesc desc;
    context.TargetFormats(desc);
    const rhi::GraphicsPipeline*& pipeline = pipelines_[uint32_t(desc.colour_formats[0])];
    if (!pipeline) {
      desc.vertex = vs_;
      desc.fragment = ps_;
      desc.raster.cull = rhi::CullMode::kNone;
      bool waiting = false;
      pipeline = warm ? device_->RequestPipeline(desc, &waiting, true) : device_->GetPipeline(desc);
      if (pending) {
        *pending = waiting;
      }
      if (!pipeline && !waiting) {
        LogError("deferred: the lighting pass' pipeline could not be created");
      }
    }
    return pipeline;
  }

  // The same pass with the ground's glow added, made at the first frame that asks: null until a worker made it, and for
  // good where the device refuses it, when the pass without the glow lights the frame.
  const rhi::GraphicsPipeline* GroundGlowPipeline(const frame::FrameContext& context) {
    Use(context.device);
    if (!glow_ps_asked_) {
      glow_ps_asked_ = true;
      glow_ps_ = device_->GetShader(rhi::Stage::kFragment, "DeferredLightGroundGlowPS");
    }
    if (!vs_ || !glow_ps_) {
      return nullptr;
    }
    rhi::GraphicsPipelineDesc desc;
    context.TargetFormats(desc);
    desc.vertex = vs_;
    desc.fragment = glow_ps_;
    desc.raster.cull = rhi::CullMode::kNone;
    bool pending = false;
    return device_->RequestPipeline(desc, &pending, false);
  }

 private:
  void Use(rhi::Device* device) {
    if (device_ == device) {
      return;
    }
    *this = {};
    device_ = device;
    vs_ = device_->GetShader(rhi::Stage::kVertex, "DeferredLightVS");
    ps_ = device_->GetShader(rhi::Stage::kFragment, "DeferredLightPS");
    if (!vs_ || !ps_) {
      LogError("deferred: the lighting pass' shaders could not be created");
    }
  }

  rhi::Device* device_ = nullptr;
  const rhi::Shader* vs_ = nullptr;
  const rhi::Shader* ps_ = nullptr;
  const rhi::Shader* glow_ps_ = nullptr;
  bool glow_ps_asked_ = false;
  std::map<uint32_t, const rhi::GraphicsPipeline*> pipelines_;
};

// The point lights' storage buffer on the frame's device, grown as a frame needs and written again each frame, kept in
// the frame's cache. Render thread only.
class PointLightResources {
 public:
  const rhi::Buffer* Upload(frame::FrameContext& context, std::span<const uint32_t> words) {
    if (device_ != context.device) {
      *this = {};
      device_ = context.device;
    }
    const uint64_t bytes = words.size_bytes();
    if (!buffer_ || capacity_ < bytes) {
      capacity_ = std::max<uint64_t>(bytes, capacity_ * 2);
      rhi::BufferDesc desc;
      desc.size = capacity_;
      desc.usage = rhi::kUsageStorage;
      desc.name = "point lights";
      buffer_ = device_->CreateBuffer(desc);
      if (!buffer_) {
        LogError("deferred: the point lights' buffer ({} bytes) could not be made", capacity_);
        capacity_ = 0;
        return nullptr;
      }
    }
    context.commands->UploadBuffer(buffer_.get(), 0, std::span(reinterpret_cast<const uint8_t*>(words.data()), bytes));
    return buffer_.get();
  }

 private:
  rhi::Device* device_ = nullptr;
  rhi::BufferPtr buffer_;
  uint64_t capacity_ = 0;
};

// The point lights of the frame that last binned them, kept in the frame's cache for the passes after the opaque step.
struct FramePoints {
  uint64_t frame = ~uint64_t(0);
  std::vector<PointLight> lights;
  bool has_sky = false;
  float sky[3] = {};
};

// The pixels a light's reach can light, as tiles: its bounding box's corners through the view and projection. A corner
// at or behind the camera's plane gives the whole screen; a light wholly off one side of it gives none (false).
bool TilesOf(const double view_projection[4][4], const rhi::Viewport& viewport, const PointLight& light, uint32_t tiles_x, uint32_t tiles_y, uint32_t tiles[4]) {
  double low[2] = {1e30, 1e30};
  double high[2] = {-1e30, -1e30};
  uint32_t outside[4] = {};  // corners beyond each side: x < -w, x > w, y < -w, y > w
  bool whole = false;
  for (uint32_t corner = 0; corner < 8; ++corner) {
    const double p[4] = {light.position[0] + ((corner & 1) ? light.reach : -light.reach), light.position[1] + ((corner & 2) ? light.reach : -light.reach), light.position[2] + ((corner & 4) ? light.reach : -light.reach), 1.0};
    double clip[4];
    for (int c = 0; c < 4; ++c) {
      clip[c] = p[0] * view_projection[0][c] + p[1] * view_projection[1][c] + p[2] * view_projection[2][c] + p[3] * view_projection[3][c];
    }
    if (clip[3] <= 1e-4) {
      whole = true;
      continue;
    }
    outside[0] += clip[0] < -clip[3];
    outside[1] += clip[0] > clip[3];
    outside[2] += clip[1] < -clip[3];
    outside[3] += clip[1] > clip[3];
    for (int axis = 0; axis < 2; ++axis) {
      const double ndc = clip[axis] / clip[3];
      low[axis] = std::min(low[axis], ndc);
      high[axis] = std::max(high[axis], ndc);
    }
  }
  if (!whole && (outside[0] == 8 || outside[1] == 8 || outside[2] == 8 || outside[3] == 8)) {
    return false;
  }
  if (whole) {
    tiles[0] = 0;
    tiles[1] = 0;
    tiles[2] = tiles_x - 1;
    tiles[3] = tiles_y - 1;
    return true;
  }
  // Normalised device x and y to pixels (y down), then to tiles.
  const double left = viewport.x + (std::clamp(low[0], -1.0, 1.0) * 0.5 + 0.5) * viewport.width;
  const double right = viewport.x + (std::clamp(high[0], -1.0, 1.0) * 0.5 + 0.5) * viewport.width;
  const double top = viewport.y + (0.5 - std::clamp(high[1], -1.0, 1.0) * 0.5) * viewport.height;
  const double bottom = viewport.y + (0.5 - std::clamp(low[1], -1.0, 1.0) * 0.5) * viewport.height;
  tiles[0] = std::min(uint32_t(std::max(left, 0.0)) / kTileSize, tiles_x - 1);
  tiles[1] = std::min(uint32_t(std::max(top, 0.0)) / kTileSize, tiles_y - 1);
  tiles[2] = std::min(uint32_t(std::max(right, 0.0)) / kTileSize, tiles_x - 1);
  tiles[3] = std::min(uint32_t(std::max(bottom, 0.0)) / kTileSize, tiles_y - 1);
  return true;
}

}  // namespace

int32_t LightTable::Find(LightRow row) {
  if (quality::WhiteLightTest()) {
    // The white light test (render/render_quality.h): every light of the game off, so only what glows lights the scene.
    std::fill_n(row.sun_colour, 4, 0.0f);
    std::fill_n(row.extra_colour, 4, 0.0f);
    std::fill_n(row.ambient, 4, 0.0f);
  }
  for (uint32_t i = 0; i < count_; ++i) {
    if (std::memcmp(&rows_[i], &row, sizeof(LightRow)) == 0) {
      return int32_t(i);
    }
  }
  if (count_ == kMaxLightRows) {
    return -1;
  }
  rows_[count_] = row;
  return int32_t(count_++);
}

int32_t LightTable::FindRoom(LightRow row, RoomRow room, const std::array<TextureRef, 2>& projectors) {
  if (quality::WhiteLightTest()) {
    std::fill_n(&room.colour[0][0], 8, 0.0f);
  }
  uint32_t index = 0;
  while (index < room_count_ && !(std::memcmp(&rooms_[index].lights, &room, sizeof(RoomRow)) == 0 && SameTexture(rooms_[index].projectors[0], projectors[0]) && SameTexture(rooms_[index].projectors[1], projectors[1]))) {
    ++index;
  }
  if (index == room_count_) {
    if (room_count_ == kMaxRooms) {
      return -1;
    }
    rooms_[room_count_++] = {room, projectors};
  }
  row.shadow[2] = uint32_t(LightKind::kRoom);
  row.shadow[3] = index;
  return Find(row);
}

void LightTable::AddScene(const std::shared_ptr<const SceneLights>& scene, bool authored_only) {
  if (!scene || std::find(scenes_.begin(), scenes_.end(), scene.get()) != scenes_.end()) {
    return;
  }
  scenes_.push_back(scene.get());
  for (const PointLight& light : *scene) {
    if (light.authored || !authored_only) {
      AddPoint(light);
    }
  }
}

void LightTable::AddPoint(const PointLight& light) {
  if (points_.size() >= kMaxPointLights || light.reach <= 0.0f || quality::WhiteLightTest()) {
    return;
  }
  // The same light twice (a model drawn in two passes that both bring it) lights once.
  for (const PointLight& had : points_) {
    const bool same = std::equal(std::begin(had.position), std::end(had.position), std::begin(light.position)) && had.reach == light.reach && std::equal(std::begin(had.colour), std::end(had.colour), std::begin(light.colour)) && had.emissive == light.emissive && had.night_only == light.night_only && had.glows == light.glows && had.tints == light.tints && had.bounce_source == light.bounce_source && had.cone == light.cone;
    if (same) {
      return;
    }
  }
  points_.push_back(light);
}

const rhi::Buffer* BuildPointLights(frame::FrameContext& context, const View& view, const LightTable& lights) {
  std::vector<uint32_t> words(kHeaderWords, 0u);
  const std::vector<PointLight>& points = lights.points();
  double view_projection[4][4];
  MultiplyRows(view.view.m, view.projection.m, view_projection);
  const uint32_t tiles_x = std::max(1u, (context.width + kTileSize - 1) / kTileSize);
  const uint32_t tiles_y = std::max(1u, (context.height + kTileSize - 1) / kTileSize);
  if (!points.empty()) {
    words.resize(kFirstTileWord + size_t(tiles_x) * tiles_y * kTileWords, 0u);
    words[0] = uint32_t(points.size());
    words[1] = tiles_x;
    words[2] = tiles_y;
    words[3] = kTileSize;
    const rhi::Viewport viewport = context.ViewViewport();
    for (uint32_t index = 0; index < points.size(); ++index) {
      const PointLight& light = points[index];
      const float packed[kLightWords] = {light.position[0], light.position[1], light.position[2], light.reach, light.colour[0], light.colour[1], light.colour[2], std::bit_cast<float>(light.cone)};
      std::memcpy(&words[kHeaderWords + index * kLightWords], packed, sizeof(packed));
      uint32_t tiles[4];
      if (light.night_only || !TilesOf(view_projection, viewport, light, tiles_x, tiles_y, tiles)) {
        continue;
      }
      for (uint32_t y = tiles[1]; y <= tiles[3]; ++y) {
        for (uint32_t x = tiles[0]; x <= tiles[2]; ++x) {
          uint32_t* tile = &words[kFirstTileWord + (size_t(y) * tiles_x + x) * kTileWords];
          if (tile[0] < kTileWords - 1) {
            tile[1 + tile[0]++] = index;
          }
        }
      }
    }
  }
  FramePoints& kept = context.cache->Get<FramePoints>();
  kept.frame = context.frame;
  kept.lights = points;
  kept.has_sky = lights.count() != 0;
  if (kept.has_sky) {
    // The first row that is not the race's track (whose ground has a light of its own, uncoloured), or the first.
    uint32_t sky = 0;
    while (sky + 1 < lights.count() && lights.row(sky).shadow[2] == uint32_t(LightKind::kRace)) {
      ++sky;
    }
    const LightRow& first = lights.row(sky);
    for (int c = 0; c < 3; ++c) {
      kept.sky[c] = first.ambient[c] + first.extra_colour[c] + 0.25f * first.sun_colour[c];
    }
  }
  return context.cache->Get<PointLightResources>().Upload(context, words);
}

std::span<const PointLight> FramePointLights(const frame::FrameContext& context) {
  const FramePoints& kept = context.cache->Get<FramePoints>();
  return kept.frame == context.frame ? std::span<const PointLight>(kept.lights) : std::span<const PointLight>();
}

bool FrameDrawnDeferred(const frame::FrameContext& context) {
  return context.cache->Get<FramePoints>().frame == context.frame;
}

namespace {

// The fills' depth of the frame that last kept it (KeepFillDepth).
struct FillDepth {
  uint64_t frame = ~uint64_t(0);
  frame::FrameTarget target;
};

}  // namespace

void KeepFillDepth(frame::FrameContext& context) {
  rhi::Texture* depth = context.targets->Texture(Target::kMainDepth);
  if (depth == nullptr || context.depth_resolve == nullptr) {
    return;
  }
  const uint32_t width = context.targets->Width(Target::kMainDepth);
  const uint32_t height = context.targets->Height(Target::kMainDepth);
  FillDepth& kept = context.cache->Get<FillDepth>();
  frame::FrameTarget* target = frame::EnsureFrameTarget(context, kept.target, width, height, frame::FrameDepthResolve::kFormat);
  if (target == nullptr) {
    return;
  }
  context.depth_resolve->Draw(context.commands, depth, target->texture.get(), 0, 0, int32_t(width), int32_t(height));
  kept.frame = context.frame;
}

bool FrameSkyLight(const frame::FrameContext& context, float (&colour)[3]) {
  const FramePoints& kept = context.cache->Get<FramePoints>();
  if (kept.frame != context.frame || !kept.has_sky) {
    return false;
  }
  std::copy_n(kept.sky, 3, colour);
  return true;
}

const rhi::Texture* FrameFillDepth(const frame::FrameContext& context) {
  const FillDepth& kept = context.cache->Get<FillDepth>();
  return kept.frame == context.frame ? kept.target.texture.get() : nullptr;
}

bool WarmLighting(const frame::FrameContext& context, bool* pending) {
  *pending = false;
  return context.cache->Get<LightingResources>().Pipeline(context, true, pending) != nullptr || *pending;
}

bool RayLightInputs::View() {
  static const bool on = [] {
    const char* value = std::getenv("DETIP_RAY_VIEW");
    return value != nullptr && value[0] == '1';
  }();
  return on;
}

bool RecordLighting(frame::FrameContext& context, const View& view, const LightTable& lights, const rhi::Buffer* point_lights, const RayLightInputs& rays, LightingOutput output) {
  LightingResources& resources = context.cache->Get<LightingResources>();
  const rhi::GraphicsPipeline* pipeline = lights.ground_glows() ? resources.GroundGlowPipeline(context) : nullptr;
  if (!pipeline) {
    pipeline = resources.Pipeline(context);
  }
  if (!pipeline || point_lights == nullptr) {
    return false;
  }
  rhi::CommandList* commands = context.commands;
  LightingConstants constants{};
  if (!InverseViewProjection(view, constants.inv_view_projection)) {
    return false;
  }
  const rhi::Viewport viewport = context.ViewViewport();
  constants.viewport[0] = viewport.x;
  constants.viewport[1] = viewport.y;
  constants.viewport[2] = viewport.width;
  constants.viewport[3] = viewport.height;
  constants.params[0] = lights.count();
  constants.params[1] = view.depth_range[0] > view.depth_range[1] ? 1 : 0;
  // The improved lighting's softer looks (shaders/render_deferred.hlsl Look): each strength a byte, 100 the house style's.
  const auto look = [](float strength, uint32_t shift) { return uint32_t(std::clamp(strength * 100.0f + 0.5f, 0.0f, 255.0f)) << shift; };
  constants.params[2] = look(quality::SoftShadows(), 0) | look(quality::SoftOcclusion(), 8) | look(quality::PaperLight(), 16);
  constants.params[3] = uint32_t(output);
  if (rays.history != nullptr) {
    std::copy_n(rays.camera, 3, constants.ray_camera);
    constants.ray[0] = rays.width;
    constants.ray[1] = rays.height;
    constants.ray[2] = (rays.shadows ? kRayTracedShadows : 0) | (rays.occlusion > 0.0f ? kRayTracedOcclusion : 0) | (RayLightInputs::View() ? kRayView : 0);
    constants.ray[3] = uint32_t(std::clamp(rays.occlusion * 100.0f + 0.5f, 0.0f, 255.0f));
  }
  // The bounce, at the same half resolution as the history (both from the frame's size).
  if (rays.bounce != nullptr && (rays.history == nullptr || (rays.bounce_width == rays.width && rays.bounce_height == rays.height))) {
    std::copy_n(rays.bounce_camera, 3, constants.ray_camera);
    constants.ray[0] = rays.bounce_width;
    constants.ray[1] = rays.bounce_height;
    constants.ray[2] |= kRayBounce | (rays.bounce_view ? kRayBounceView : 0);
  }
  // The ray traced lights, at the same half resolution (docs/native_sdl_raytracing.md 17).
  if (rays.direct != nullptr && ((rays.history == nullptr && rays.bounce == nullptr) || (rays.direct_width == constants.ray[0] && rays.direct_height == constants.ray[1]))) {
    std::copy_n(rays.direct_camera, 3, constants.ray_camera);
    constants.ray[0] = rays.direct_width;
    constants.ray[1] = rays.direct_height;
    constants.ray[2] |= kRayDirect;
  }
  if (quality::WhiteLightTest()) {
    constants.ray[2] |= kLightTestWhite;
  }
  for (uint32_t i = 0; i < lights.count(); ++i) {
    constants.rows[i] = lights.row(i);
  }

  const frame::FrameBindings& bindings = *context.bindings;
  std::array<rhi::TextureBinding, kSlots> slots{};
  for (uint32_t i = 0; i < std::size(kGBuffer); ++i) {
    slots[i] = bindings.Slot(context.textures->Bind(commands, TargetRef(kGBuffer[i])));
  }
  slots[kDepthSlot] = bindings.Slot(context.textures->Bind(commands, TargetRef(Target::kMainDepth)));
  slots[kInnerShadowSlot] = bindings.Slot(context.textures->Bind(commands, TargetRef(Target::kSunShadow0)));
  slots[kOuterShadowSlot] = bindings.Slot(context.textures->Bind(commands, TargetRef(Target::kSunShadow1)));
  slots[kScreenMaskSlot] = bindings.Slot(context.textures->Bind(commands, TargetRef(Target::kScreenMask)));
  slots[kCubeShadowSlot] = bindings.Slot(context.textures->Bind(commands, TargetRef(Target::kCubeShadow)));
  RoomConstants rooms{};
  for (uint32_t i = 0; i < kMaxRooms * 2; ++i) {
    const uint32_t room = i / 2;
    const TextureRef* projector = room < lights.room_count() ? &lights.projectors(room)[i % 2] : nullptr;
    // The second light's cube gobo goes to the room's cube slot (models/model_work.h kModelFlagGoboCube).
    const bool cube = i % 2 == 1 && room < lights.room_count() && (lights.room(room).flags[0] & kRoomGoboCube) != 0;
    slots[kProjectorSlot + i] = projector != nullptr && projector->texture && !cube ? bindings.Slot(context.textures->Bind(commands, *projector)) : bindings.Empty();
  }
  for (uint32_t room = 0; room < kMaxRooms; ++room) {
    const bool cube = room < lights.room_count() && (lights.room(room).flags[0] & kRoomGoboCube) != 0 && lights.projectors(room)[1].texture;
    slots[kGoboCubeSlot + room] = cube ? bindings.Slot(context.textures->Bind(commands, lights.projectors(room)[1]), TextureKind::kCube) : bindings.Empty(TextureKind::kCube);
  }
  for (uint32_t i = 0; i < lights.room_count(); ++i) {
    rooms.rooms[i] = lights.room(i);
  }

  context.Resume();
  commands->SetPipeline(pipeline);
  commands->SetViewport(context.FullViewport());
  commands->SetScissor(context.FullScissor());
  commands->SetTextures(rhi::Stage::kFragment, 0, slots);
  // The point lights, then the ray traced lighting's history and the bounce's result (the point lights again for one
  // there is none of: the pass reads them only when LightingConstants::ray says so).
  const rhi::Buffer* const storage[] = {point_lights, rays.history != nullptr ? rays.history : point_lights, rays.bounce != nullptr ? rays.bounce : point_lights, rays.direct != nullptr ? rays.direct : point_lights};
  commands->SetStorageBuffers(rhi::Stage::kFragment, 0, storage);
  commands->PushUniforms(rhi::Stage::kFragment, 0, constants);
  commands->PushUniforms(rhi::Stage::kFragment, 1, rooms);
  commands->Draw(3);
  return true;
}

}  // namespace detip::native::render::deferred
