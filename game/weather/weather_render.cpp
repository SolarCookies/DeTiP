// weather_render, native: the weather drawn (docs/native_renderer.md 3.10, docs/re/weather_draw.md). On the console the
// main thread drew the weather on its device in two passes around the scene's copy, every component of a type through
// its render slot; natively the slots build weather records (render/weather/weather_work.h) into the command buffer of
// the device they are given, and the passes run that buffer into the frame. The components' meshes are the GPU layer's
// host buffers (game/render/render_resources.h), made into the renderer's buffers once per version.
//
// Every type that draws in those two passes is native. Not native: the sky glow's draw (skyGlow_RenderGlow, which has
// no caller on the console; its vertices are native) and the building of a lightning bolt (meCreateLightning), so no
// bolt shows yet.

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <span>
#include <utility>
#include <vector>

#include "core/native.h"
#include "game/app/app_frame_rate.h"
#include "game/app/app_ticker.h"
#include "game/cam/cam.h"
#include "game/cam/cam_types.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/draw/draw.h"
#include "game/draw/draw_device_pending.h"
#include "game/light/light.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/render/render_resources.h"
#include "game/scene/scene_types.h"
#include "game/weather/weather.h"
#include "game/weather/weather_draw_pending.h"
#include "game/weather/weather_pending.h"
#include "game/weather/weather_support.h"
#include "game/weather/weather_types.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"
#include "render/models/model_buffers.h"
#include "render/renderer.h"
#include "render/weather/weather_work.h"

namespace detip::native::weather {

namespace {

namespace rw = render::weather;

constexpr uint32_t kAxisY = 'y';
constexpr float kFlashShare = 0.4f;

// The sky ring's corners (g_weatherSkyRingCorners, 0x82BF7978): ten (position, uv) vertices of a triangle strip, a box
// tube around the local x axis (back, bottom, front, top faces), open at x = +-1. The positions are scaled by the
// definition's width, height and distance.
struct SkyVertex {
  float position[3];
  float uv[2];
};
constexpr SkyVertex kSkyRing[] = {
    {{-1.0f, 1.0f, -1.0f}, {0.0f, 0.0f}}, {{1.0f, 1.0f, -1.0f}, {0.0f, 0.0f}}, {{-1.0f, -1.0f, -1.0f}, {0.0f, 1.0f}}, {{1.0f, -1.0f, -1.0f}, {0.0f, 1.0f}}, {{-1.0f, -1.0f, 1.0f}, {0.0f, 1.0f}},
    {{1.0f, -1.0f, 1.0f}, {0.0f, 1.0f}},  {{-1.0f, 1.0f, 1.0f}, {0.0f, 0.0f}},  {{1.0f, 1.0f, 1.0f}, {0.0f, 0.0f}},   {{-1.0f, 1.0f, -1.0f}, {0.0f, 0.0f}}, {{1.0f, 1.0f, -1.0f}, {0.0f, 0.0f}},
};
constexpr uint32_t kSkyRingVertices = 10;
static_assert(std::size(kSkyRing) == kSkyRingVertices && sizeof(SkyVertex) == 20);

// The types the pass before the scene's copy draws, in order (g_weatherDrawBeforeCopyTypes, 0x82BF7AB0): the skies, the
// star fields, the suns, the moons, the cloud domes, the horizon bands, the cloud sprites and the lightning.
constexpr weatherComponentType kBeforeCopyTypes[] = {kSkyRamp, kStars, kSun, kMoon, kCloudTextured, kHorizonCloud, kSingleClouds, kLightning};

// The types the pass after it draws: the rain and the snow.
constexpr weatherComponentType kAfterCopyTypes[] = {kPrecipitation, kSnow};

// A component's mesh in the renderer's buffers, made again when the game's buffer changes. One version a buffer is kept;
// the one before is let go.
class MeshBuffers {
 public:
  render::BufferId Get(const gpu::D3DVertexBuffer* buffer) {
    render::Renderer* const renderer = render::renderDeviceRenderer();
    if (buffer == nullptr || buffer->serial == 0 || renderer == nullptr) {
      return {};
    }
    const std::lock_guard lock(mutex_);
    Entry& entry = entries_[buffer];
    if (entry.serial != buffer->serial) {
      renderer->buffers().Release(entry.id);
      entry.id = renderer->buffers().Create(buffer->bytes, render::models::BufferUse::kVertex, "weather mesh");
      entry.serial = buffer->serial;
    }
    return entry.id;
  }

 private:
  struct Entry {
    uint64_t serial = 0;
    render::BufferId id;
  };
  std::mutex mutex_;
  std::map<const gpu::D3DVertexBuffer*, Entry> entries_;
};

MeshBuffers& Meshes() {
  static MeshBuffers* const meshes = new MeshBuffers();
  return *meshes;
}

// The constant rows the game writes for a matrix (its transpose).
void StoreRows(float (&out)[4][4], const ml::mlMtx44& m) {
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      out[r][c] = m.m[c][r];
    }
  }
}

ml::mlMtx44 Multiply(const ml::mlMtx44& a, const ml::mlMtx44& b) {
  ml::mlMtx44 out{};
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      out.m[r][c] = a.m[r][0] * b.m[0][c] + a.m[r][1] * b.m[1][c] + a.m[r][2] * b.m[2][c] + a.m[r][3] * b.m[3][c];
    }
  }
  return out;
}

// weatherSetVertexShaderTransform's matrix: world * view * projection of the thread's slot, through the water plane
// when the weather is being reflected (a point (x, y, z) lands at (x, 2h - y, z)).
ml::mlMtx44 WorldViewProjection(const weatherObject_s* weather, const ml::mlMtx44& world) {
  const uint32_t slot = ml::mlThreadId();
  ml::mlMtx44 placed = world;
  if (weather->isBeingReflectedXZ[slot] != 0) {
    ml::mlMtx44 mirror{};
    mirror.m[0][0] = 1.0f;
    mirror.m[1][1] = -1.0f;
    mirror.m[2][2] = 1.0f;
    mirror.m[3][1] = 2.0f * weather->reflectionY[slot];
    mirror.m[3][3] = 1.0f;
    placed = Multiply(world, mirror);
  }
  return Multiply(Multiply(placed, weather->viewMtx[slot]), weather->projectionMtx[slot]);
}

void Lerp(const mlFloatColour_s& a, const mlFloatColour_s& b, float f, float out[4]) {
  out[0] = a.r + (b.r - a.r) * f;
  out[1] = a.g + (b.g - a.g) * f;
  out[2] = a.b + (b.b - a.b) * f;
  out[3] = a.a + (b.a - a.a) * f;
}

// The scene's tone curve (PS b132, which the weather never writes: the models' value, the first word of the scene's post
// settings, as the render manager's capture takes it).
uint32_t ToneMapFlag(const weatherObject_s* weather) {
  uint32_t on = 0;
  if (weather->scene != nullptr) {
    std::memcpy(&on, weather->scene->postParams, sizeof(on));
  }
  return on != 0 ? rw::kFlagToneMap : 0;
}

// The alpha tests (GREATER) of the weather's draws, of a thick cloud's sprite and of the band's stencil mask.
constexpr float kAlphaReference = 5.0f / 255.0f;
constexpr float kThickCloudAlphaReference = 40.0f / 255.0f;
constexpr float kBandMaskAlphaReference = 100.0f / 255.0f;

constexpr uint8_t kWriteColour = render::kWriteRed | render::kWriteGreen | render::kWriteBlue;

// The meshes' shapes: the dome's grid, the band's sides, where the cloud sprites, the sun and the moon stand, how far
// the band sits below the camera, and the random distance past which the stars thin out.
constexpr int32_t kDomeRows = 16;
constexpr uint32_t kDomeVertices = kDomeRows * (kDomeRows + 1) * 2;
constexpr int32_t kBandSides = 16;
constexpr uint32_t kBandVertices = (kBandSides + 1) * 2;
constexpr float kCloudDistance = -3700.0f;
constexpr float kCelestialDistance = 3500.0f;
constexpr float kBandDrop = 300.0f;
constexpr float kStarsDense = 0.25f;

// The least share of its width a streak of light rain keeps, and the seconds of a snow's frame.
constexpr float kRainLeastWidth = 0.1f;
constexpr float kSnowFrame = 0.016666668f;

// A vertex of every weather mesh but the sky's and the stars', and a star's (its colour as Direct3D packs it).
struct UvVertex {
  float position[3];
  float uv[2];
};
struct StarVertex {
  float position[3];
  uint32_t colour;
};
static_assert(sizeof(UvVertex) == 20 && sizeof(StarVertex) == 16);

void Set4(float (&out)[4], float x, float y, float z, float w) {
  out[0] = x;
  out[1] = y;
  out[2] = z;
  out[3] = w;
}

void SetScaled(float (&out)[4], const ml::mlVec& v, float scale) {
  Set4(out, v.x * scale, v.y * scale, v.z * scale, 1.0f);
}

ml::mlVec Normalized(const ml::mlVec& v) {
  const float length = Length(v);
  return length > 0.0f ? v / length : v;
}

// Degrees as radians, in the game's two steps.
float Radians(float degrees) {
  return degrees * ml::kPi * 0.0055555557f;
}

// The matrices of weather_draw.md 1.3 (D3DX style, row vectors).
ml::mlMtx44 Scaling(float x, float y, float z) {
  ml::mlMtx44 out{};
  out.m[0][0] = x;
  out.m[1][1] = y;
  out.m[2][2] = z;
  out.m[3][3] = 1.0f;
  return out;
}

ml::mlMtx44 Identity() {
  return Scaling(1.0f, 1.0f, 1.0f);
}

ml::mlMtx44 RotationX(float angle) {
  ml::mlMtx44 out = Identity();
  out.m[1][1] = out.m[2][2] = std::cos(angle);
  out.m[1][2] = std::sin(angle);
  out.m[2][1] = -out.m[1][2];
  return out;
}

ml::mlMtx44 RotationY(float angle) {
  ml::mlMtx44 out = Identity();
  out.m[0][0] = out.m[2][2] = std::cos(angle);
  out.m[2][0] = std::sin(angle);
  out.m[0][2] = -out.m[2][0];
  return out;
}

// To the camera the last frame was drawn with, which the weather stands around.
ml::mlMtx44 CameraTranslation() {
  ml::mlVec position;
  drawcommon::drawCommonGetPrevCamPos(&position);
  ml::mlMtx44 out = Identity();
  out.m[3][0] = position.x;
  out.m[3][1] = position.y;
  out.m[3][2] = position.z;
  return out;
}

// SRCALPHA / INVSRCALPHA with the alpha channel's own blend.
render::BlendState AlphaBlend(render::Blend source, render::BlendOp op, render::Blend destination) {
  render::BlendState out = render::kAlphaBlend;
  out.separate_alpha = true;
  out.src_alpha = source;
  out.op_alpha = op;
  out.dst_alpha = destination;
  return out;
}

// A draw with the state every type but the sky has: the pass' depth test without writes, and the alpha test.
rw::WeatherDraw NewDraw(rw::WeatherProgram program, rw::WeatherTopology topology, const render::BlendState& blend) {
  rw::WeatherDraw draw;
  draw.program = program;
  draw.topology = topology;
  draw.blend = blend;
  draw.depth = render::DepthState{true, false, render::Compare::kGreaterEqual};
  draw.constants.alpha_reference[0] = kAlphaReference;
  return draw;
}

void Submit(gpu::D3DDevice* device, std::vector<rw::WeatherDraw> draws) {
  if (!draws.empty()) {
    auto work = std::make_shared<rw::WeatherWork>();
    work->draws = std::move(draws);
    render::renderCommandBufferAdd(device, std::move(work));
  }
}

// A texture at the game's clock (dbTextureSetTextureNow).
render::TextureRef TextureNow(const db::dbTexture_s* texture, const render::Sampling& sampling) {
  return texture != nullptr ? render::TextureRef{texture->renderTexture, db::dbTextureGetFrameAtTime(texture, app::appGetGameSeconds()), sampling} : render::TextureRef{};
}

// How overcast it is, from half the cloud and rain up.
float Overcast(const weatherObject_s* weather) {
  return std::clamp((weather->cloudCover.value + weather->precipitationLevel.value - 0.5f) * 2.0f, 0.0f, 1.0f);
}

// How high the sun stands now, 0.2 to 1.
float SunHeight() {
  return std::clamp(-light::lightMainGetWorkspace()->dirLightDir.y, 0.2f, 1.0f);
}

// A colour brightened by a lightning flash.
void AddFlash(const weatherObject_s* weather, mlFloatColour_s* colour) {
  float flash = 0.0f;
  if (weatherGetLightningFlash(weather, &flash) != 0) {
    colour->r += flash * kFlashShare;
    colour->g += flash * kFlashShare;
    colour->b += flash * kFlashShare;
  }
}

// The halo the clouds take near the sun's place on the screen, weaker as it clouds over.
void SetHalo(const weatherObject_s* weather, rw::WeatherConstants& c) {
  ml::mlVec sun;
  weatherGetSunScreenPos(weather, &sun);
  Set4(c.cloud_halo, sun.x, sun.y, 1.0f - Overcast(weather), 0.0f);
}

// The sun's and the moon's quad, one for all.
const gpu::D3DVertexBuffer* CelestialQuad() {
  static gpu::D3DVertexBuffer* const quad = [] {
    constexpr UvVertex kQuad[] = {{{-1.0f, 1.0f, 0.0f}, {0.0f, 0.0f}}, {{1.0f, 1.0f, 0.0f}, {1.0f, 0.0f}}, {{1.0f, -1.0f, 0.0f}, {1.0f, 1.0f}}, {{-1.0f, -1.0f, 0.0f}, {0.0f, 1.0f}}};
    gpu::D3DVertexBuffer* const buffer = gpu::D3DDevice_CreateVertexBuffer(sizeof(kQuad), 8, 0);
    std::memcpy(render::renderLockVertexBuffer(buffer), kQuad, sizeof(kQuad));
    render::renderUnlockVertexBuffer(buffer);
    return buffer;
  }();
  return quad;
}

// The quads of `count` particles, each at a random point of the unit cube; null for none.
gpu::D3DVertexBuffer* CreateParticles(int32_t count) {
  if (count <= 0) {
    return nullptr;
  }
  constexpr float kCorners[][2] = {{0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
  gpu::D3DVertexBuffer* const buffer = gpu::D3DDevice_CreateVertexBuffer(static_cast<uint32_t>(count) * 4 * sizeof(UvVertex), 8, 0);
  auto* out = reinterpret_cast<UvVertex*>(render::renderLockVertexBuffer(buffer));
  for (int32_t i = 0; i < count; ++i) {
    const float x = RandomUnit();
    const float y = RandomUnit();
    const float z = RandomUnit();
    for (const float (&corner)[2] : kCorners) {
      *out++ = {{x, y, z}, {corner[0], corner[1]}};
    }
  }
  render::renderUnlockVertexBuffer(buffer);
  return buffer;
}

// A draw of rain or snow: its box around the camera and how far the camera and its fall have moved in it, in boxes less
// the whole ones. The alpha channel's blend is the transparent job's, which the console left set.
rw::WeatherDraw NewPrecipitation(const weatherObject_s* weather, rw::WeatherProgram program, const gpu::D3DVertexBuffer* vertices, int32_t quads, const ml::mlVec4& boxMin, const ml::mlVec4& boxSize, const ml::mlVec4& scroll) {
  rw::WeatherDraw draw = NewDraw(program, rw::WeatherTopology::kQuadList, AlphaBlend(render::Blend::kOne, render::BlendOp::kAdd, render::Blend::kOne));
  draw.vertices = Meshes().Get(vertices);
  draw.vertex_count = static_cast<uint32_t>(quads) * 4;
  const ml::mlMtx44 camera = CameraTranslation();
  const auto offset = [](float at, float from, float size, float moved) {
    const float boxes = moved + (at - from) / size;
    return boxes - std::nearbyint(boxes - 0.49999999f);
  };
  rw::WeatherConstants& c = draw.constants;
  StoreRows(c.world_view_projection, WorldViewProjection(weather, camera));
  Set4(c.precipitation_box_min, boxMin.x, boxMin.y, boxMin.z, boxMin.w);
  Set4(c.precipitation_box_size, boxSize.x, boxSize.y, boxSize.z, boxSize.w);
  Set4(c.precipitation_scroll, offset(camera.m[3][0], boxMin.x, boxSize.x, scroll.x), offset(camera.m[3][1], boxMin.y, boxSize.y, scroll.y), offset(camera.m[3][2], boxMin.z, boxSize.z, scroll.z), 0.0f);
  return draw;
}

// One of the weather's two passes: the thread's view and projection set from the camera the last frame drew with, then
// every component of the types in list order through its render slot. Natively the slots record into a command buffer of
// the pass, which is run into the frame at once.
void DrawTypes(weatherObject_s* weather, uint32_t buffer, render::PassId pass, std::span<const weatherComponentType> types) {
  const cam::camMainWorkspace_s& camera = *cam::camMainGetWorkspace();
  const bool last = drawcommon::drawCommonGetPrevCamValid() != 0;
  weatherSetViewMatrix(weather, last ? drawcommon::drawCommonGetPrevCamView() : &camera.viewMtx);
  weatherSetProjectionMatrix(weather, last ? drawcommon::drawCommonGetPrevCamProjection() : &camera.projMtx);

  static gpu::D3DDevice device;  // the main device's draws of these passes
  render::View view;
  view.view = weather->viewMtx[ml::mlThreadId()];
  view.projection = weather->projectionMtx[ml::mlThreadId()];
  view.viewport = {static_cast<float>(camera.outputViewport.x), static_cast<float>(camera.outputViewport.y), static_cast<float>(camera.outputViewport.w), static_cast<float>(camera.outputViewport.h)};
  render::renderCommandBufferBegin(&device, buffer, pass, view);
  for (const weatherComponentType type : types) {
    if (weather->componentListSize[type] <= 0) {
      continue;
    }
    for (weatherComponentBaseInstance_s* instance = weather->componentList[type]; instance != nullptr; instance = instance->next) {
      const weatherComponentFunctions_s* const functions = instance->functions;
      if (functions != nullptr && functions->render != nullptr) {
        functions->render(instance, &device, 0);
      }
    }
  }
  render::renderCommandBufferEnd(&device);
  render::renderCommandBufferRun(buffer);
}

}  // namespace

// skyRamp_CreateVertices(sky, definition): the sky ring's ten vertices, the corners scaled by the definition's width,
// height and distance, into a new vertex buffer (200 bytes).
void skyRamp_CreateVertices(skyRampInstance_s* sky, const skyRampDefinition_s* definition) {
  gpu::D3DVertexBuffer* const buffer = gpu::D3DDevice_CreateVertexBuffer(sizeof(kSkyRing), 8, 0);
  sky->vertices = buffer;
  auto* out = reinterpret_cast<SkyVertex*>(render::renderLockVertexBuffer(buffer));
  const float scale[3] = {definition->width, definition->height, definition->distance};
  for (uint32_t v = 0; v < kSkyRingVertices; ++v) {
    for (int k = 0; k < 3; ++k) {
      out[v].position[k] = kSkyRing[v].position[k] * scale[k];
    }
    out[v].uv[0] = kSkyRing[v].uv[0];
    out[v].uv[1] = kSkyRing[v].uv[1];
  }
  render::renderUnlockVertexBuffer(buffer);
}
DETIP_NATIVE(sub_822A2140, skyRamp_CreateVertices);

// skyGlow_CreateVertices(glow, definition): the glow's band, a strip of nine columns along an arc of the definition's
// width at its distance, centred on the way it faces before its direction turns it, each column a vertex at the base
// height (v 1) and one its height above it (v 0), u across the arc in eighths, into a new vertex buffer (360 bytes).
// The glow is never drawn (skyGlow_RenderGlow has no caller on the console, docs/re/effects.md 5.2), but without its
// vertices the component's reinitialise reports a failure.
void skyGlow_CreateVertices(skyGlowInstance_s* glow, const skyGlowDefinition_s* definition) {
  constexpr int32_t kColumns = 9;
  constexpr float kColumnStep = 0.125f;
  const float arc = definition->width / definition->distance;
  const float start = arc * -0.5f;
  gpu::D3DVertexBuffer* const buffer = gpu::D3DDevice_CreateVertexBuffer(kColumns * 2 * sizeof(UvVertex), 8, 0);
  glow->vertices = buffer;
  auto* out = reinterpret_cast<UvVertex*>(render::renderLockVertexBuffer(buffer));
  for (int32_t column = 0; column < kColumns; ++column) {
    const float u = static_cast<float>(column) * kColumnStep;
    const float angle = u * arc + start;
    const float sine = math::mathSin(angle);
    const float cosine = math::mathCos(angle);
    for (int32_t top = 0; top < 2; ++top) {
      UvVertex& vertex = *out++;
      vertex.position[0] = sine * definition->distance;
      vertex.position[1] = top != 0 ? definition->height + definition->baseY : definition->baseY;
      vertex.position[2] = -(cosine * definition->distance);
      vertex.uv[0] = u;
      vertex.uv[1] = top != 0 ? 0.0f : 1.0f;
    }
  }
  render::renderUnlockVertexBuffer(buffer);
}
DETIP_NATIVE(sub_822A18F8, skyGlow_CreateVertices);

// skyRamp_Render(instance, device, pass): the sky ring around the camera, turned to its heading: an analytic gradient
// from the hourly high colour to the hourly low one (both toward the cloud colour, brightened by lightning, as clouds
// and rain build up), brightest toward the brightest sun or moon. Blending off, colour writes RGB, the pass' depth test
// without writes. The texture the console bound and the uv it fed the vertex shader are never read by the pixel shader.
void skyRamp_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, [[maybe_unused]] uint32_t pass) {
  if (instance == nullptr) {
    return;
  }
  const skyRampInstance_s* const sky = As<skyRampInstance_s>(instance);
  const weatherObject_s* const weather = instance->parent;
  rw::WeatherDraw draw;
  draw.program = rw::WeatherProgram::kSky;
  draw.topology = rw::WeatherTopology::kTriangleStrip;
  draw.vertices = Meshes().Get(sky->vertices);
  draw.vertex_count = kSkyRingVertices;
  draw.blend.write_mask = render::kWriteRed | render::kWriteGreen | render::kWriteBlue;
  draw.depth = render::DepthState{true, false, render::Compare::kGreaterEqual};
  rw::WeatherConstants& c = draw.constants;

  // The ring turns with the camera's heading and sits on the camera.
  ml::mlVec direction;
  ml::mlVec position;
  drawcommon::drawCommonGetPrevCamViewVec(&direction);
  drawcommon::drawCommonGetPrevCamPos(&position);
  ml::mlMtx44 world;
  ml::mlMtxRotationAxis(&world, kAxisY, std::atan2(direction.x, direction.z) + ml::kPi);
  world.m[3][0] = position.x;
  world.m[3][1] = position.y;
  world.m[3][2] = position.z;
  StoreRows(c.world_view_projection, WorldViewProjection(weather, world));
  StoreRows(c.world, world);

  mlFloatColour_s cloud;
  weatherGetCloudAmbientColour(weather, 0.0f, &cloud);
  AddFlash(weather, &cloud);
  const float overcast = Overcast(weather);

  // Toward the brightest sun or moon, and the scale that normalises the gradient at the zenith.
  ml::mlVec light;
  weatherGetBrightestLightDirection(weather, &light, weather->dailyTimeFrac);
  light = -light;
  const float length = Length(light);
  if (length > 0.0f) {
    light /= length;
  }
  const float glow = std::exp(std::acos(light.y) * -3.0f);
  const float scale = 0.3f / ((1.0f - std::exp(-0.32f)) * (light.y * light.y * 0.45f + glow * 10.0f + 0.91f));

  mlFloatColour_s high;
  mlFloatColour_s low;
  LerpHour(sky->highColours, weather->dailyTimeFrac, &high);
  LerpHour(sky->lowColours, weather->dailyTimeFrac, &low);
  Lerp(high, cloud, overcast, c.sky_colour_a);
  Lerp(low, cloud, overcast, c.sky_colour_b);
  c.sky_light[0] = light.x;
  c.sky_light[1] = light.y;
  c.sky_light[2] = light.z;
  c.sky_light[3] = scale;
  c.flags[0] = ToneMapFlag(weather);

  Submit(device, {draw});
}
DETIP_NATIVE(sub_822A1BE0, skyRamp_Render);

// ---------------------------------------------------------------------------------------------------------------------
// The meshes the components build in their vertex buffers, from their definitions.
// ---------------------------------------------------------------------------------------------------------------------

// stars_CreateVertices(stars, definition): the star points: each a random way and distance from the middle of a disc of
// the definition's radius at its greatest height (the distance squared past a quarter, so they thin out) and a random
// colour between its two.
void stars_CreateVertices(starsInstance_s* stars, const starsDefinition_s* definition) {
  stars->numberOfStars = definition->numberOfStars;
  if (stars->numberOfStars <= 0) {
    return;
  }
  stars->vertices = gpu::D3DDevice_CreateVertexBuffer(static_cast<uint32_t>(stars->numberOfStars) * sizeof(StarVertex), 8, 0);
  auto* out = reinterpret_cast<StarVertex*>(render::renderLockVertexBuffer(stars->vertices));
  const mlFloatColour_s& low = definition->minRGBA;
  const mlFloatColour_s& high = definition->maxRGBA;
  const auto channel = [](float value) { return static_cast<uint32_t>(static_cast<int32_t>(value * 255.0f)) & 0xFFu; };
  for (int32_t i = 0; i < stars->numberOfStars; ++i) {
    float distance = RandomUnit();
    const float angle = RandomUnit() * ml::kTwoPi;
    const uint32_t red = channel((high.r - low.r) * RandomUnit() + low.r);
    const uint32_t green = channel((high.g - low.g) * RandomUnit() + low.g);
    const uint32_t blue = channel((high.b - low.b) * RandomUnit() + low.b);
    const uint32_t alpha = channel((high.a - low.a) * RandomUnit() + low.a);
    if (distance > kStarsDense) {
      distance *= distance;
    }
    out[i] = {{std::sin(angle) * distance * definition->planeRadius, definition->planeMaxHeight, -(std::cos(angle) * distance * definition->planeRadius)}, alpha << 24 | red << 16 | green << 8 | blue};
  }
  render::renderUnlockVertexBuffer(stars->vertices);
}
DETIP_NATIVE(sub_822A3590, stars_CreateVertices);

// weatherComponentsCloudTextured_meGenerateMeshVertices(dome, definition): the cloud dome: one strip back and forth
// over a 16 by 16 grid, a cone as high as the definition's plane above the middle and as deep below it at the edges.
void weatherComponentsCloudTextured_meGenerateMeshVertices(cloudTexturedInstance* dome, const cloudTexturedDefinition_s* definition) {
  dome->meshVertices = gpu::D3DDevice_CreateVertexBuffer(kDomeVertices * sizeof(UvVertex), 8, 0);
  auto* out = reinterpret_cast<UvVertex*>(render::renderLockVertexBuffer(dome->meshVertices));
  const float size = definition->planeRadius * 2.0f;
  for (int32_t row = 0; row < kDomeRows; ++row) {
    for (int32_t step = 0; step <= kDomeRows; ++step) {
      const float v = static_cast<float>((row & 1) != 0 ? kDomeRows - step : step) / static_cast<float>(kDomeRows);
      for (int32_t side = 0; side < 2; ++side) {
        const float u = static_cast<float>(row + side) / static_cast<float>(kDomeRows);
        const float distance = std::sqrt((u - 0.5f) * (u - 0.5f) + (v - 0.5f) * (v - 0.5f));
        *out++ = {{size * (u - 0.5f), -(distance * 2.0f - 1.0f) * definition->planeHeight, size * (v - 0.5f)}, {u, v}};
      }
    }
  }
  render::renderUnlockVertexBuffer(dome->meshVertices);
}
DETIP_NATIVE(sub_8229C678, weatherComponentsCloudTextured_meGenerateMeshVertices);

// weatherComponentsHorizonCloud_meGenerateMeshVertices(band, definition): the horizon band: a cylinder of 16 sides, the
// texture tiled round it.
void weatherComponentsHorizonCloud_meGenerateMeshVertices(horizonCloudInstance* band, const horizonCloudDefinition_s* definition) {
  band->meshVertices = gpu::D3DDevice_CreateVertexBuffer(kBandVertices * sizeof(UvVertex), 8, 0);
  auto* out = reinterpret_cast<UvVertex*>(render::renderLockVertexBuffer(band->meshVertices));
  for (int32_t i = 0; i <= kBandSides; ++i) {
    const float angle = static_cast<float>(i) * ml::kTwoPi / static_cast<float>(kBandSides);
    const float x = definition->distance * std::sin(angle);
    const float z = definition->distance * std::cos(angle);
    const float u = static_cast<float>(definition->tileX * i) / static_cast<float>(kBandSides);
    *out++ = {{x, 0.0f, z}, {u, 1.0f}};
    *out++ = {{x, definition->height, z}, {u, 0.0f}};
  }
  render::renderUnlockVertexBuffer(band->meshVertices);
}
DETIP_NATIVE(sub_8229D8B0, weatherComponentsHorizonCloud_meGenerateMeshVertices);

// weatherComponentsSingleClouds_meGenerateMeshVertices(clouds, definition): the cloud sprites' quad, 3700 units out.
void weatherComponentsSingleClouds_meGenerateMeshVertices(singleCloudsInstance* clouds, [[maybe_unused]] const singleCloudsDefinition_s* definition) {
  constexpr UvVertex kQuad[] = {{{-1.0f, -1.0f, kCloudDistance}, {0.0f, 1.0f}}, {{-1.0f, 1.0f, kCloudDistance}, {0.0f, 0.0f}}, {{1.0f, -1.0f, kCloudDistance}, {1.0f, 1.0f}}, {{1.0f, 1.0f, kCloudDistance}, {1.0f, 0.0f}}};
  clouds->meshVertices = gpu::D3DDevice_CreateVertexBuffer(sizeof(kQuad), 8, 0);
  std::memcpy(render::renderLockVertexBuffer(clouds->meshVertices), kQuad, sizeof(kQuad));
  render::renderUnlockVertexBuffer(clouds->meshVertices);
}
DETIP_NATIVE(sub_822A0F30, weatherComponentsSingleClouds_meGenerateMeshVertices);

// precipitation_CreateParticles(rain, definition) and weatherSnowBuildVB(snow, definition): the rain's streaks and the
// snow's flakes: a quad each, its four corners at one random point of the unit cube.
void precipitation_CreateParticles(precipitationInstance_s* rain, const precipitationDefinition_s* definition) {
  if (rain != nullptr) {
    rain->numberOfParticles = definition->numberOfParticles;
    rain->vertices = CreateParticles(definition->numberOfParticles);
  }
}
DETIP_NATIVE(sub_8229FB38, precipitation_CreateParticles);

void weatherSnowBuildVB(snowInstance_s* snow, const snowDefinition_s* definition) {
  if (snow != nullptr) {
    snow->numberOfParticles = definition->numberOfParticles;
    snow->vertices = CreateParticles(definition->numberOfParticles);
  }
}
DETIP_NATIVE(sub_822A2F28, weatherSnowBuildVB);

// ---------------------------------------------------------------------------------------------------------------------
// The components' render slots (docs/re/weather_draw.md 4), after the old game's native_weather.cpp.
// ---------------------------------------------------------------------------------------------------------------------

// stars_Render(instance, device, pass): the stars on the camera, fading at dawn and dusk and under the clouds.
void stars_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, [[maybe_unused]] uint32_t pass) {
  const starsInstance_s* const stars = As<starsInstance_s>(instance);
  const weatherObject_s* const weather = instance->parent;
  const float t = weather->dailyTimeFrac;
  const float night = t < stars->onAM ? 1.0f : t < stars->offAM ? (t - stars->offAM) / (stars->onAM - stars->offAM) : t < stars->offPM ? 0.0f : t < stars->onPM ? (t - stars->offPM) / (stars->onPM - stars->offPM) : 1.0f;
  const float alpha = ml::mlMap(weather->cloudCover.value, 0.5f, 0.9f, 1.0f, 0.0f) * night;
  if (!(alpha > 0.0f)) {
    return;
  }
  rw::WeatherDraw draw = NewDraw(rw::WeatherProgram::kStars, rw::WeatherTopology::kPointList, AlphaBlend(render::Blend::kZero, render::BlendOp::kAdd, render::Blend::kZero));
  draw.vertices = Meshes().Get(stars->vertices);
  draw.vertex_count = static_cast<uint32_t>(stars->numberOfStars);
  StoreRows(draw.constants.world_view_projection, WorldViewProjection(weather, CameraTranslation()));
  Set4(draw.constants.colour, 1.0f, 1.0f, 1.0f, alpha);
  Submit(device, {draw});
}
DETIP_NATIVE(sub_822A32A8, stars_Render);

// weatherCelestialDraw(instance, device, pass): the sun or the moon: a quad 3500 units out along its way, in its colour
// now, faded by clouds and rain; nothing outside the instance's own phase.
void weatherCelestialDraw(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, [[maybe_unused]] uint32_t pass) {
  const sunInstance_s* const sun = As<sunInstance_s>(instance);
  const weatherObject_s* const weather = instance->parent;
  const float alpha = sun->phase == sun->enabledPhase ? ml::mlMap(weather->cloudCover.value + weather->precipitationLevel.value, 0.5f, 1.0f, 1.0f, 0.0f) : 0.0f;
  if (alpha == 0.0f) {
    return;
  }
  rw::WeatherDraw draw = NewDraw(rw::WeatherProgram::kTexColour, rw::WeatherTopology::kQuadList, AlphaBlend(render::Blend::kOne, render::BlendOp::kRevSubtract, render::Blend::kOne));
  draw.vertices = Meshes().Get(CelestialQuad());
  draw.vertex_count = 4;
  ml::mlMtx44 world = Scaling(sun->size, sun->size, sun->size);
  world.m[3][2] = -kCelestialDistance;
  world = Multiply(Multiply(world, RotationY(Radians(sun->azimuth))), Multiply(RotationX(Radians(sun->elevation)), CameraTranslation()));
  StoreRows(draw.constants.world_view_projection, WorldViewProjection(weather, world));
  Set4(draw.constants.colour, sun->colour[0].r, sun->colour[0].g, sun->colour[0].b, alpha);
  draw.textures[0] = TextureNow(sun->texture, render::kLinearClamp);
  Submit(device, {draw});
}
DETIP_NATIVE(sub_822A3DF8, weatherCelestialDraw);

// weatherComponentsCloudTextured_Render(instance, device, pass): the cloud dome on the camera in the first horizon
// band's colour, without its alpha. The console read an uninitialised colour without a band; it is left out then.
void weatherComponentsCloudTextured_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, [[maybe_unused]] uint32_t pass) {
  const cloudTexturedInstance* const dome = As<cloudTexturedInstance>(instance);
  const weatherObject_s* const weather = instance->parent;
  const weatherComponentBaseInstance_s* const band = weather->componentList[kHorizonCloud];
  if (band == nullptr) {
    return;
  }
  rw::WeatherDraw draw = NewDraw(rw::WeatherProgram::kTexColour, rw::WeatherTopology::kTriangleStrip, AlphaBlend(render::Blend::kOne, render::BlendOp::kAdd, render::Blend::kOne));
  draw.blend.write_mask = kWriteColour;
  draw.vertices = Meshes().Get(dome->meshVertices);
  draw.vertex_count = kDomeVertices;
  StoreRows(draw.constants.world_view_projection, WorldViewProjection(weather, CameraTranslation()));
  mlFloatColour_s colour;
  weatherHorizonGetColour(As<horizonCloudInstance>(band), &colour, ml::mlMap(weather->cloudCover.value, 0.4f, 1.0f, 1.0f, 0.0f));
  Set4(draw.constants.colour, colour.r, colour.g, colour.b, colour.a);
  draw.textures[0] = TextureNow(dome->texture, render::kLinearWrap);
  Submit(device, {draw});
}
DETIP_NATIVE(sub_8229C3C0, weatherComponentsCloudTextured_Render);

// weatherComponentsHorizonCloud_Render(instance, device, pass): the horizon band, a cylinder 300 units below the camera
// with the sun's halo, then the same cylinder marking the stencil where it is thick, which the cloud sprites test.
void weatherComponentsHorizonCloud_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, [[maybe_unused]] uint32_t pass) {
  const horizonCloudInstance* const band = As<horizonCloudInstance>(instance);
  const weatherObject_s* const weather = instance->parent;
  rw::WeatherDraw draw = NewDraw(rw::WeatherProgram::kCloudHalo, rw::WeatherTopology::kTriangleStrip, render::kAlphaBlend);
  draw.vertices = Meshes().Get(band->meshVertices);
  draw.vertex_count = kBandVertices;
  ml::mlMtx44 world = CameraTranslation();
  world.m[3][1] -= kBandDrop;
  rw::WeatherConstants& c = draw.constants;
  StoreRows(c.world_view_projection, WorldViewProjection(weather, world));
  mlFloatColour_s colour;
  weatherHorizonGetColour(band, &colour, ml::mlMap(weather->cloudCover.value, 0.0f, 1.0f, 1.0f, 0.1f) * SunHeight());
  AddFlash(weather, &colour);
  Set4(c.cloud_colour, colour.r, colour.g, colour.b, band->alpha);
  SetHalo(weather, c);
  draw.textures[0] = TextureNow(band->texture, {render::Address::kWrap, render::Address::kClampToEdge});

  rw::WeatherDraw mask = draw;
  mask.blend.write_mask = 0;
  mask.stencil = {.enable = true, .func = render::Compare::kAlways, .pass = render::StencilOp::kReplace, .ref = 1};
  mask.constants.alpha_reference[0] = kBandMaskAlphaReference;
  Submit(device, {draw, mask});
}
DETIP_NATIVE(sub_8229D3A8, weatherComponentsHorizonCloud_Render);

// weatherComponentsSingleClouds_Render(instance, device, pass): the cloud sprites, a texture set at a time: each a quad
// turned to its place in the sky, drawn twice under the stencil: dimmed where the band or an earlier cloud is (1), and
// with the sun's halo where the sky is open (0, counted up so no pixel takes two). With a normal map the sprites are lit
// by the sun, else they take the clouds' colour.
void weatherComponentsSingleClouds_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, [[maybe_unused]] uint32_t pass) {
  const singleCloudsInstance* const clouds = As<singleCloudsInstance>(instance);
  const weatherObject_s* const weather = instance->parent;
  if (clouds->numDisabled >= clouds->numClouds || clouds->cloudData == nullptr) {
    return;
  }
  const bool lit = clouds->textures[0].normal != nullptr;
  const float cover = ml::mlMap(weather->cloudCover.value, 0.0f, 1.0f, 1.0f, 0.15f);
  mlFloatColour_s ambient;
  mlFloatColour_s directional;
  LerpHour(clouds->ambientColours, weather->dailyTimeFrac, &ambient);
  LerpHour(clouds->directionalColours, weather->dailyTimeFrac, &directional);
  const float share = lit ? cover : cover * SunHeight();
  directional = {directional.r * share, directional.g * share, directional.b * share, directional.a};
  AddFlash(weather, &ambient);
  if (lit) {
    AddFlash(weather, &directional);
  } else {
    ambient = {ambient.r + directional.r, ambient.g + directional.g, ambient.b + directional.b, ambient.a};
  }

  rw::WeatherDraw behind = NewDraw(lit ? rw::WeatherProgram::kCloudLit : rw::WeatherProgram::kCloudHaloDim, rw::WeatherTopology::kTriangleStrip, AlphaBlend(render::Blend::kOne, render::BlendOp::kMax, render::Blend::kOne));
  behind.vertices = Meshes().Get(clouds->meshVertices);
  behind.vertex_count = 4;
  behind.stencil = {.enable = true, .func = render::Compare::kEqual, .ref = 1};
  SetHalo(weather, behind.constants);
  const ml::mlVec& sun = light::lightMainGetWorkspace()->dirLightDir;
  std::vector<rw::WeatherDraw> draws;
  draws.reserve(static_cast<size_t>(clouds->numClouds) * 2);
  for (int32_t set = 0; set < std::min<int32_t>(clouds->numTextures, std::size(clouds->textures)); ++set) {
    behind.textures[0] = TextureNow(clouds->textures[set].texture, render::kLinearClamp);
    behind.textures[1] = lit ? TextureNow(clouds->textures[set].normal, render::kLinearClamp) : render::TextureRef{};
    for (int32_t i = 0; i < clouds->numClouds; ++i) {
      const CloudData& cloud = clouds->cloudData[i];
      if (cloud.textureIdx != set || !(cloud.alpha > 0.0f)) {
        continue;
      }
      rw::WeatherConstants& c = behind.constants;
      const ml::mlMtx44 world = Multiply(Multiply(Scaling(2.0f * cloud.scale, cloud.scale, 1.0f), RotationX(cloud.pitch)), Multiply(RotationY(cloud.yaw), CameraTranslation()));
      StoreRows(c.world_view_projection, WorldViewProjection(weather, world));
      c.alpha_reference[0] = cloud.alpha > 0.5f ? kThickCloudAlphaReference : kAlphaReference;
      if (lit) {
        // The sun in the sprite's space: turned back by the yaw only.
        const ml::mlMtx44 back = RotationY(-cloud.yaw);
        for (int k = 0; k < 3; ++k) {
          c.cloud_light_direction[k] = sun.x * back.m[0][k] + sun.y * back.m[1][k] + sun.z * back.m[2][k];
        }
        Set4(c.cloud_lit_colour, directional.r, directional.g, directional.b, cloud.alpha);
        Set4(c.cloud_ambient, ambient.r, ambient.g, ambient.b, ambient.a);
      } else {
        Set4(c.cloud_colour, ambient.r, ambient.g, ambient.b, cloud.alpha);
      }
      draws.push_back(behind);
      rw::WeatherDraw open = behind;
      open.program = lit ? rw::WeatherProgram::kCloudLitHalo : rw::WeatherProgram::kCloudHalo;
      open.blend = render::kAlphaBlend;
      open.stencil = {.enable = true, .func = render::Compare::kEqual, .pass = render::StencilOp::kIncr, .ref = 0};
      draws.push_back(open);
    }
  }
  Submit(device, std::move(draws));
}
DETIP_NATIVE(sub_822A0528, weatherComponentsSingleClouds_Render);

// weatherComponentsLightning_Render(instance, device, pass): the bolt the tick built, in world space, added by its
// flicker; the frames it went without showing start again. A bolt that does not show counts them.
void weatherComponentsLightning_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, [[maybe_unused]] uint32_t pass) {
  lightningInstance* const bolt = As<lightningInstance>(instance);
  if (bolt->created == 0 || !(bolt->showTime > 0.0f)) {
    // Frame rate fix: the original counts every frame here, and the tick strikes again after more than four of them.
    if (frame_rate::ConsoleFrameDue()) {
      ++bolt->noShowFrames;
    }
    return;
  }
  bolt->noShowFrames = 0;
  render::BlendState blend = AlphaBlend(render::Blend::kZero, render::BlendOp::kAdd, render::Blend::kZero);
  blend.dst = render::Blend::kOne;
  rw::WeatherDraw draw = NewDraw(rw::WeatherProgram::kTexColour, rw::WeatherTopology::kTriangleStrip, blend);
  draw.vertices = Meshes().Get(bolt->vertexBuffer);
  draw.vertex_count = static_cast<uint32_t>(std::max(bolt->numVertsToDraw, 0));
  StoreRows(draw.constants.world_view_projection, WorldViewProjection(instance->parent, Identity()));
  Set4(draw.constants.colour, 1.0f, 1.0f, 1.0f, bolt->alpha);
  draw.textures[0] = TextureNow(bolt->texture, {render::Address::kWrap, render::Address::kClampToEdge});
  Submit(device, {draw});
}
DETIP_NATIVE(sub_8229E068, weatherComponentsLightning_Render);

// precipitation_Render(instance, device, pass): the rain: streaks along the way it fell last frame, as many as it rains,
// wrapped in a box around the camera.
void precipitation_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, [[maybe_unused]] uint32_t pass) {
  const precipitationInstance_s* const rain = As<precipitationInstance_s>(instance);
  const int32_t streaks = std::clamp<int32_t>(static_cast<int32_t>(static_cast<float>(rain->numberOfParticles) * rain->intensity), 0, std::max(rain->numberOfParticles, 0));
  if (streaks == 0) {
    return;
  }
  rw::WeatherDraw draw = NewPrecipitation(instance->parent, rw::WeatherProgram::kRain, rain->vertices, streaks, rain->aabbBase, rain->aabbScale, rain->offsetInBox);
  const ml::mlVec fall = {rain->movementLastFrame.x, rain->movementLastFrame.y, rain->movementLastFrame.z};
  const ml::mlVec side = Normalized(Cross(cam::camMainGetWorkspace()->dirVec, Normalized(fall)));
  const float width = std::max(rain->intensity, kRainLeastWidth) * rain->dropletWidth;
  SetScaled(draw.constants.precipitation_side_base, side, width * -0.5f);
  SetScaled(draw.constants.precipitation_side, side, width);
  SetScaled(draw.constants.precipitation_fall_base, fall, -1.0f);
  SetScaled(draw.constants.precipitation_fall, fall, 2.0f);
  draw.textures[0] = TextureNow(rain->texture, render::kLinearClamp);
  Submit(device, {draw});
}
DETIP_NATIVE(sub_8229F668, precipitation_Render);

// snow_Render(instance, device, pass): the snow: flakes facing the camera, rolling about its direction and swaying, one
// slice of a volume texture each, faded by distance and height.
void snow_Render(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, [[maybe_unused]] uint32_t pass) {
  const snowInstance_s* const snow = As<snowInstance_s>(instance);
  const int32_t flakes = std::clamp<int32_t>(static_cast<int32_t>(snow->intensity * static_cast<float>(snow->numberOfParticles)), 0, std::max(snow->numberOfParticles, 0));
  if (flakes == 0) {
    return;
  }
  rw::WeatherDraw draw = NewPrecipitation(instance->parent, rw::WeatherProgram::kSnow, snow->vertices, flakes, snow->aabbBase, snow->aabbScale, snow->offsetInBox);
  rw::WeatherConstants& c = draw.constants;
  // The counter counts console frames (weatherSnowTick); the phase carries the flakes on evenly between them.
  const float seconds = (static_cast<float>(static_cast<int32_t>(snow->frameCounter)) + frame_rate::ConsoleFramePhase()) * kSnowFrame;
  const auto& [rollSpeed, swayRadius, fadeStart, fadeEnd, heightLow, heightHigh] = snow->settings;

  // Up turned about the camera's direction by the roll (the second row of D3DXMatrixRotationAxis).
  const ml::mlVec& direction = cam::camMainGetWorkspace()->dirVec;
  const ml::mlVec axis = Normalized(direction);
  const float roll = std::remainder(rollSpeed * seconds, ml::kTwoPi);
  const float cosine = std::cos(roll);
  const float sine = std::sin(roll);
  const float rest = 1.0f - cosine;
  const ml::mlVec turned = {rest * axis.x * axis.y - sine * axis.z, rest * axis.y * axis.y + cosine, rest * axis.y * axis.z + sine * axis.x};
  const ml::mlVec across = Cross(direction, turned);
  const ml::mlVec right = Normalized(across);
  const ml::mlVec up = Normalized(Cross(direction, across));
  SetScaled(c.precipitation_side_base, right, -0.5f);
  SetScaled(c.precipitation_side, right, 1.0f);
  SetScaled(c.precipitation_fall_base, up, -0.5f);
  SetScaled(c.precipitation_fall, up, 1.0f);
  Set4(c.snow_sway, std::remainder(seconds, ml::kTwoPi), swayRadius, fadeStart, fadeEnd);
  Set4(c.snow_height, heightLow, heightHigh, CameraTranslation().m[3][1], 0.0f);
  // The snowflake is the install's one array texture, its two slices frames of the renderer's (the shader picks one).
  if (snow->texture != nullptr) {
    draw.textures[0] = render::TextureRef{snow->texture->renderTexture, 0, render::kLinearClamp};
    draw.textures[1] = render::TextureRef{snow->texture->renderTexture, 1, render::kLinearClamp};
  }
  Submit(device, {draw});
}
DETIP_NATIVE(sub_822A2878, snow_Render);

// weatherDrawBeforeSceneCopy(weather) (0x822A6D28): the weather drawn before the scene's colour and depth are copied
// (frame.md pass 10), and weatherDrawAfterSceneCopy(weather) (0x822A6F98): the rain and the snow, after the transparent
// models (pass 12).
void weatherDrawBeforeSceneCopy(weatherObject_s* weather) {
  static const uint32_t buffer = render::renderCommandBufferCreate();
  DrawTypes(weather, buffer, render::PassId::kParticlesBeforeCopy, kBeforeCopyTypes);
}
DETIP_NATIVE(sub_822A6D28, weatherDrawBeforeSceneCopy);

void weatherDrawAfterSceneCopy(weatherObject_s* weather) {
  static const uint32_t buffer = render::renderCommandBufferCreate();
  DrawTypes(weather, buffer, render::PassId::kParticlesAfterCopy, kAfterCopyTypes);
}
DETIP_NATIVE(sub_822A6F98, weatherDrawAfterSceneCopy);

}  // namespace detip::native::weather
