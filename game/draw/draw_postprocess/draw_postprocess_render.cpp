// draw_postprocess_render, native: the post process passes' draws, built from the settings draw_postprocess_depthoffield.cpp
// keeps and the render state a job captured: the depth of field with the fog, the haze, the darkness tint and the light
// pools (postLightVolumes, 0x82207B18, and postDofFogComposite, 0x82205940, one record natively), and the exposure,
// bloom and colour curve (postExposureBloomComposite, 0x82206AC0). What the passes compute is docs/re/post.md 4 and 7;
// the records are the renderer's (render/post), as the old game's native renderer built them (native/post).

#include <algorithm>
#include <bit>
#include <array>
#include <cmath>
#include <cstring>
#include <memory>
#include <vector>

#include "core/native.h"
#include "game/asset/asset.h"
#include "game/db/db.h"
#include "game/db/db_types.h"
#include "game/draw/draw.h"
#include "game/draw/draw_postprocess/draw_postprocess_render.h"
#include "game/game/game.h"
#include "game/light/light.h"
#include "game/light/light_types.h"
#include "game/render/render_command_buffer.h"
#include "game/render/render_device.h"
#include "game/rendermanager/rendermanager.h"
#include "game/rendermanager/rendermanager_cursor_light.h"
#include "game/video/video.h"
#include "game/video/video_types.h"
#include "game/weather/weather_types.h"
#include "ml/ml_constants.h"
#include "ml/ml_d3dx.h"
#include "render/post/dof_work.h"
#include "render/post/post_work.h"
#include "render/render_quality.h"

namespace detip::native {

namespace {

namespace rpost = render::post;

// A pool light's falloff starts at this share of its radius.
constexpr float kPoolInnerRadius = 0.5f;

// The pools brighten at night: |sin(4 pi t)| of the day's first and last quarter, scaled and raised.
constexpr float kNightScale = 0.4f;
constexpr float kNightBase = 0.3f;

// The cloud shadows of the fog (the turbulence) turn this fast, in radians a second, and fade as the camera climbs from
// the second height down to the first.
constexpr float kFogTurn = 0.008f;
constexpr float kCubeFogTop = 500.0f;
constexpr float kCubeFogRange = 380.0f;
constexpr float kCubeFogLeast = 0.2f;

// The haze's noise: 32 by 32 texels of two signed bytes.
constexpr uint32_t kNoiseBytes = rpost::kNoiseSize * rpost::kNoiseSize * 2;

void Set4(float (&out)[4], float x, float y, float z, float w) {
  out[0] = x;
  out[1] = y;
  out[2] = z;
  out[3] = w;
}

// The constant rows of a matrix (its transpose), the first three.
void StoreRows3(float (&out)[3][4], const ml::mlMtx44& m) {
  for (int r = 0; r < 3; ++r) {
    for (int c = 0; c < 4; ++c) {
      out[r][c] = m.m[c][r];
    }
  }
}

// D3DXMatrixRotationY.
ml::mlMtx44 RotationY(float angle) {
  ml::mlMtx44 out{};
  const float c = std::cos(angle);
  const float s = std::sin(angle);
  out.m[0][0] = c;
  out.m[0][2] = -s;
  out.m[1][1] = 1.0f;
  out.m[2][0] = s;
  out.m[2][2] = c;
  out.m[3][3] = 1.0f;
  return out;
}

// The camera a pool light's rectangle is worked out with: the screen in the game's pixels, the near plane and the
// tangents of half the field of view.
struct ScreenCamera {
  const ml::mlMtx44& view;
  float nearDist;
  float tanX;
  float tanY;
  float width;
  float height;
};

// A screen rectangle that covers a sphere the camera sees: the projected centre plus the radius as seen at the sphere's
// nearest depth, or the whole screen when the sphere reaches the near plane. False when it is wholly off the screen or
// behind the camera. The falloff is 0 outside the sphere, so any covering rectangle draws what the game's sphere did.
bool SphereRect(const ScreenCamera& camera, const float (&position)[4], float radius, float (&out)[4]) {
  float v[3];
  for (int c = 0; c < 3; ++c) {
    v[c] = position[0] * camera.view.m[0][c] + position[1] * camera.view.m[1][c] + position[2] * camera.view.m[2][c] + camera.view.m[3][c];
  }
  const float depth = -v[2];  // the camera looks down -z
  if (depth + radius <= camera.nearDist) {
    return false;
  }
  if (depth - radius <= camera.nearDist) {
    Set4(out, 0.0f, 0.0f, camera.width, camera.height);
    return true;
  }
  const float x = (v[0] / depth / camera.tanX * 0.5f + 0.5f) * camera.width;
  const float y = (0.5f - v[1] / depth / camera.tanY * 0.5f) * camera.height;
  const float reach = radius / (depth - radius) * (camera.height * 0.5f) / camera.tanY + 2.0f;
  Set4(out, std::max(x - reach, 0.0f), std::max(y - reach, 0.0f), std::min(x + reach, camera.width), std::min(y + reach, camera.height));
  return out[0] < out[2] && out[1] < out[3];
}

// The pool lights of the captured state that reach the screen; with Cursor Light off (an improved lighting option) not
// the cursor's.
std::vector<rpost::PoolLight> PoolLights(const rendermanager::rendermanagerGlobalState_s& state, const ScreenCamera& camera) {
  std::vector<rpost::PoolLight> pools;
  const rendermanager::rendermanagerPointLights_s& lights = state.pointLights;
  for (int32_t i = 0; i < std::min<int32_t>(state.numPointLights, rendermanager::kGlobalStatePointLights); ++i) {
    if (lights.enabled[i] == 0 || (lights.type[i] != light::kLightTypePool && lights.type[i] != light::kLightTypeOfModWithPool)) {
      continue;
    }
    if (!render::quality::CursorLight() && rendermanager::rendermanagerIsCursorLight(lights.type[i], lights.colour[i])) {
      continue;
    }
    const float radius = lights.radius[i];
    const float fade = radius - radius * kPoolInnerRadius;
    const ml::mlVec4& position = lights.positionAndReach[i];
    rpost::PoolLight pool;
    Set4(pool.falloff, -1.0f / fade, radius / fade, 0.0f, 0.0f);
    Set4(pool.centre, position.x, position.y, position.z, 0.0f);
    pool.cone = light::IsLightOfMod(lights.type[i]) ? std::bit_cast<uint32_t>(lights.colour[i].w) : 0;
    if (SphereRect(camera, pool.centre, radius, pool.rect)) {
      pools.push_back(pool);
    }
  }
  return pools;
}

// The haze's noise, made once: random bytes, as the game filled its texture with for every scene.
const std::shared_ptr<const std::vector<uint8_t>>& HazeNoise() {
  static const std::shared_ptr<const std::vector<uint8_t>> noise = [] {
    auto texels = std::make_shared<std::vector<uint8_t>>(kNoiseBytes);
    uint32_t seed = 0;
    for (uint8_t& texel : *texels) {
      seed = 1664525u * seed + 1013904223u;
      texel = static_cast<uint8_t>(static_cast<float>(seed & 0x7FFFFFu) / static_cast<float>(0x800000u) * 255.0f);
    }
    return texels;
  }();
  return noise;
}

// An asset of the game's asset references opened; null when the game has no such reference.
void* OpenReferenced(const char* label) {
  char aid[128] = {};
  return game::gameAssetRefGetAidString(label, aid) != 0 ? asset::assetManOpen(aid) : nullptr;
}

}  // namespace

namespace draw {

// drawPostProcessDepthOfFieldInit(): the textures of the depth of field's fog for one more scene: at the first, the
// turbulence and the cube map opened. (The noise of the heat haze is HazeNoise; the console made it here too.)
void drawPostProcessDepthOfFieldInit() {
  post::postSettings_s& settings = *post::postGetSettings();
  if (settings.textureUsers == 0) {
    settings.unitDataA = OpenReferenced("fogTurbulence");
    settings.unitDataB = OpenReferenced("fogCubemap");
  }
  ++settings.textureUsers;
}
DETIP_NATIVE(sub_82205668, drawPostProcessDepthOfFieldInit);

}  // namespace draw

namespace post {

bool postDepthOfFieldIsOn() {
  const postSettings_s& settings = *postGetSettings();
  return settings.dof[2] != 0.0f && settings.dof[3] != 0.0f;
}

// postDofFogComposite(device, state) with postLightVolumes before it, which the job runs one after the other: the light
// pools, the far field's downsample and the composite into the post surface as one record.
void postDofFogComposite(gpu::D3DDevice* device, const rendermanager::rendermanagerGlobalState_s* state) {
  const postSettings_s& settings = *postGetSettings();
  const weather::weatherPostHeatHaze_s& haze = *postGetHeatHazeParams();
  const video::videoParams_s& screen = *video::videoMainGetParams();
  auto work = std::make_shared<rpost::DofWork>();
  rpost::DofConstants& c = work->constants;
  work->game_width = screen.width;
  work->game_height = screen.height;

  const float n = state->nearDist;
  const float f = state->farDist;
  const float tanY = std::tan(state->fovY * ml::kPi / 180.0f * 0.5f);
  const float tanX = tanY * state->aspect;
  const float fogDepth = state->fogFar - state->fogNear;
  // In focus from p0 and p3 outward: the far field blurs from p0 to p2, the near one from p3 back to p1.
  const auto& [p0, p1, p2, p3] = settings.dof;
  const ml::mlMtx44& view = state->matrices[rendermanager::kGlobalStateView];
  ml::mlMtx44 inverseView;
  d3dx::D3DXMatrixInverse(&inverseView, nullptr, &view);

  Set4(c.screen_size, static_cast<float>(screen.width), static_cast<float>(screen.height), 0.0f, 0.0f);
  Set4(c.light_depth, f * n, (f - n) / (f * n), 1.0f / f, 1.0f - n / f);
  Set4(c.light_ray_bias, -1.0f, -1.0f, 0.0f, 0.0f);
  Set4(c.light_ray, tanX, -tanY, 1.0f, 2.0f);
  StoreRows3(c.light_view_to_world, inverseView);
  Set4(c.dof_depth, f, f - n, n, 1.0f - n / f);
  Set4(c.dof_far_range, p0 - n, 1.0f / (p2 - p0), p3 - n, 1.0f / (p1 - p3));
  Set4(c.haze_strength, haze.amount, 0.0f, 0.0f, 0.0f);
  Set4(c.haze_noise, haze.scrollX, haze.scrollY, haze.noiseTileX, haze.noiseTileY);
  Set4(c.fog_colour, state->fogColour.x, state->fogColour.y, state->fogColour.z, state->fogOpacity);
  Set4(c.fog_range, 1.0f / (f - n), 1.0f / fogDepth, state->fogNear / fogDepth, f * n);
  // w: the most of the blur a pixel takes, 0.7; none with the Depth of Field option off, which keeps the fog, the haze,
  // the darkness and the light pools this pass also draws.
  Set4(c.dof_blend, 1.0f / (p1 - p3), p3 / (p1 - p3), 0.0f, render::quality::DepthOfField() ? 0.7f : 0.0f);
  std::memcpy(c.darkness_tint, &state->darknessTint[0], sizeof(c.darkness_tint));
  const float darkness = state->darknessTint[1].x;
  const float day = state->dayFraction;
  const bool night = (day >= 0.0f && day <= 0.25f) || (day >= 0.75f && day <= 1.0f);
  // y: native, Moonlit Nights' strength (0 off: the game's own night, render/render_quality.h), which the composite
  // lights the night by in place of the game's grey tint (docs/native_deferred.md 11.10).
  Set4(c.darkness, darkness, render::quality::MoonlitNights(), 0.0f, night ? darkness * (std::fabs(std::sin(day * 4.0f * ml::kPi)) * kNightScale + kNightBase) : 0.0f);
  Set4(c.fog_ray_bias, 0.0f, 0.0f, 0.0f, 0.0f);
  Set4(c.fog_ray, tanX, tanY, 1.0f, 2.0f);
  // The slow turn is in world space: the inverse view first.
  const ml::mlMtx44 turn = RotationY(state->sceneSecs * kFogTurn);
  ml::mlMtx44 fogView;
  d3dx::D3DXMatrixMultiply(&fogView, &inverseView, &turn);
  StoreRows3(c.fog_view_to_world, fogView);
  Set4(c.fog_camera, state->cameraPosition.x, state->cameraPosition.y, state->cameraPosition.z, 1.5f);
  const bool cubeFog = light::lightMainGetWorkspace()->cubeFogEnabled != 0;
  Set4(c.cube_fog, cubeFog ? std::clamp((kCubeFogTop - state->cameraPosition.y) / kCubeFogRange, kCubeFogLeast, 1.0f) : 0.0f, 0.0f, 0.0f, 0.0f);

  work->haze = haze.amount > 0.0f;
  work->noise = HazeNoise();
  if (const auto* const turbulence = static_cast<const db::dbTexture_s*>(settings.unitDataA.get()); turbulence != nullptr) {
    work->turbulence = {turbulence->renderTexture, db::dbTextureGetFrameAtTime(turbulence, state->sceneSecs), {render::Address::kWrap, render::Address::kClampToBorder}};
  }
  // postLightVolumes: the pools, while the darkness is on now.
  if (draw::drawGetDesaturation()->desaturate > 0.0f) {
    work->lights = PoolLights(*state, {view, n, tanX, tanY, static_cast<float>(screen.width), static_cast<float>(screen.height)});
  }
  render::renderCommandBufferAdd(device, std::move(work));
}
DETIP_NATIVE(sub_82205940, postDofFogComposite);

// postExposureBloomComposite(params): the exposure, bloom and colour curve over the post surface, from the scene's post
// parameters; nothing with both the exposure and the bloom off.
void postExposureBloomComposite(const draw::postParamsCopy_s* params) {
  if (params->mode == 0 && params->b == 0) {
    return;
  }
  const video::videoParams_s& screen = *video::videoMainGetParams();
  auto work = std::make_shared<rpost::PostWork>();
  work->game_width = screen.width;
  work->game_height = screen.height;
  rpost::PostParams& out = work->params;
  out.auto_exposure = params->mode != 0;
  out.bloom = params->b != 0 && render::quality::Bloom();
  out.curve = params->e != 0;
  out.key = params->a[0];
  out.exposure_base = params->a[1];
  out.exposure_scale = params->a[2];
  out.adaptation_rate = params->a[3];
  out.luminance_power = params->a[4];
  out.level = static_cast<uint32_t>(std::clamp<int32_t>(static_cast<int32_t>(params->c), 0, static_cast<int32_t>(rpost::kLevels) - 1));
  out.blur_radius = params->d[0];
  out.bloom_strength = params->d[1];
  // The curve adds its nine weights up (postFinalComposite): from 0 to 1 over their sum, then 1 again past the end.
  constexpr uint32_t kWeights = 9;
  const float* const weights = params->f + 1;
  float sum = 0.0f;
  for (uint32_t i = 0; i < kWeights; ++i) {
    sum += weights[i];
  }
  out.curve_table[0] = 0.0f;
  for (uint32_t i = 0; i < kWeights; ++i) {
    out.curve_table[i + 1] = out.curve_table[i] + weights[i] / sum;
  }
  out.curve_table[kWeights] = 1.0f;
  out.curve_table[kWeights + 1] = 1.0f;
  render::renderDeviceAddToFrame(render::PassId::kExposureBloom, {}, {std::move(work)});
}
DETIP_NATIVE(sub_82206AC0, postExposureBloomComposite);

}  // namespace post

}  // namespace detip::native
