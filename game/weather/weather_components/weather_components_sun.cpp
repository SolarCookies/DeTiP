// weather_components_sun, native: the sun and the moon (types 3 and 4), celestial bodies that move between four keys
// over the day and take their colours from hourly tables. The moon steps through its phases, one instance a phase.
//
// weatherCelestialDrawThunk, the render and glow slots' function, is not native: it only forwards an existing instance
// to weatherCelestialDraw, a draw on the Direct3D device (weather_pending.h).

#include <algorithm>
#include <bit>

#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/weather/weather_draw_pending.h"
#include "game/ml/ml_mtx.h"
#include "game/ml/ml_mtx/ml_mtx_stack.h"
#include "game/weather/weather_support.h"
#include "ml/ml_constants.h"
#include "ml/ml_mtx_b2.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

constexpr float kHalfCircle = 180.0f;                                // 0x82161498
constexpr float kFullCircle = 360.0f;                                // 0x82161460
constexpr float kMinusHalfCircle = -180.0f;                          // 0x82161494
constexpr float kOneOver180 = std::bit_cast<float>(0x3BB60B61u);    // 0x82161754
constexpr float kDaysPerHour = std::bit_cast<float>(0x3D2AAAABu);   // 1 / 24, 0x821612BC
constexpr float kNoon = 0.5f;                                        // 0x820CC70C
constexpr uint32_t kAxisX = 'x';
constexpr uint32_t kAxisY = 'y';
constexpr float kSkyDistance = -3500.0f;                             // 0x82161818: how far down the view the body sits

// The key the guest reads when weatherCelestialFindKeys finds no segment holding t and leaves a key pointer at 0 (or,
// in sun_Tick and sun_GetElevation, at whatever the stack held): the words at guest address 0, which are zero.
constexpr sunKey_s kNoKey = {};

// The body's current values from its tables and keys at t (sun_ReInitialise and sun_Tick share the sequence).
void RefreshColoursAndDirection(sunInstance_s* sun, float t) {
  LerpHour(sun->colours[0], t, &sun->colour[0]);
  LerpHour(sun->colours[1], t, &sun->colour[1]);
  weatherCelestialGetDir(sun, t, &sun->direction);
  for (int i = 0; i < 4; ++i) {
    LerpHour(sun->colours[2 + i], t, &sun->colourB[i]);
  }
}

}  // namespace

// sun_GetFunctions(): the function table of the sun and the moon (0x82BDAED4). Its render and glow slots hold the same
// draw.
weatherComponentFunctions_s* sun_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({sun_SizeOf, sun_Constructor, sun_Destructor, sun_ReInitialise, sun_Tick, weatherCelestialDrawThunk, weatherCelestialDrawThunk, nullptr});
  return table;
}
DETIP_NATIVE(sub_822A3898, sun_GetFunctions);

// sun_SizeOf(): the bytes of a sunInstance_s.
uint32_t sun_SizeOf() {
  return sizeof(sunInstance_s);
}
DETIP_NATIVE(sub_822A38A8, sun_SizeOf);

// sun_Constructor(instance, definition, weather, listHead): the base linked in, no texture, the clock taken as last seen
// now and the moon in its first phase, then the settings loaded. Returns 1 on failure.
int32_t sun_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, sun_GetFunctions(), weather, listHead, [&] {
    sunInstance_s* sun = As<sunInstance_s>(instance);
    sun->texture = nullptr;
    sun->lastTime = weather->dailyTimeFrac;
    sun->phase = 0;
    sun->dayCounter = 0;
    return sun_ReInitialise(instance, definition);
  });
}
DETIP_NATIVE(sub_822A38B0, sun_Constructor);

// sun_Destructor(instance): the instance unlinked and its texture closed.
void sun_Destructor(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  base_Destructor(instance);
  sunInstance_s* sun = As<sunInstance_s>(instance);
  if (sun->texture != nullptr) {
    asset::assetManCloseData(sun->texture);
    sun->texture = nullptr;
  }
}
DETIP_NATIVE(sub_822A3940, sun_Destructor);

// sun_ReInitialise(instance, definition): the phases, the texture, the six hourly tables and the four keys (their hours
// turned into days) loaded, and the body's current values worked out for now. Returns 1 without an instance or a
// definition.
int32_t sun_ReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  sunInstance_s* sun = As<sunInstance_s>(instance);
  const sunDefinition_s* source = DefinitionAs<sunDefinition_s>(definition);
  const float t = instance->parent->dailyTimeFrac;
  sun->numPhases = source->numberOfPhases;
  sun->enabledPhase = source->phaseNumber - 1;
  sun->daysPerPhase = source->dailyCyclesPerPhase;
  sun->texture = OpenTexture(source->textureAssetId);
  const char* const colourTextures[3] = {source->shadingTextureAssetId, source->lightingTextureAssetId, source->rainLightingTextureAssetId};
  for (int i = 0; i < 3; ++i) {
    weatherExtractLightColours(colourTextures[i], &sun->colours[2 * i], &sun->colours[2 * i + 1]);
  }
  for (int i = 0; i < 4; ++i) {
    sun->keys[i].time = source->keytime[i].time * kDaysPerHour;
    sun->keys[i].azimuth = source->keytime[i].direction;
    sun->keys[i].elevation = source->keytime[i].elevation;
    sun->keys[i].size = source->keytime[i].scale;
    sun->keys[i].glowScale = source->keytime[i].glowScale;
  }
  sun->azimuth = sun_GetDirection(sun, t);
  sun->elevation = sun_GetElevation(sun, t);
  RefreshColoursAndDirection(sun, t);
  return 0;
}
DETIP_NATIVE(sub_822A3990, sun_ReInitialise);

// sun_Tick(instance): the moon's phase stepped once every daysPerPhase days (a sun's day turns at midnight, a moon's at
// noon), the azimuth and elevation followed, and while this instance's phase shows, its size, colours and direction for
// now.
void sun_Tick(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  sunInstance_s* sun = As<sunInstance_s>(instance);
  const uint32_t type = instance->type;
  const float t = instance->parent->dailyTimeFrac;
  bool newDay = false;
  if (type == kSun && t < sun->lastTime) {
    newDay = true;
  } else if (type == kMoon && !(sun->lastTime >= kNoon) && !(t < kNoon)) {
    newDay = true;
  }
  if (newDay) {
    const int32_t days = sun->dayCounter + 1;
    sun->dayCounter = days;
    if (!(days < sun->daysPerPhase)) {
      const int32_t phase = sun->phase + 1;
      sun->dayCounter = 0;
      sun->phase = phase;
      if (!(phase < sun->numPhases)) {
        sun->phase = 0;
      }
    }
  }

  sun->azimuth = sun_GetDirection(sun, t);
  sun->elevation = sun_GetElevation(sun, t);
  if (sun->phase == sun->enabledPhase) {
    const sunKey_s* from = &kNoKey;
    const sunKey_s* to = &kNoKey;
    const float f = weatherCelestialFindKeys(sun->keys, t, &from, &to);
    const float fromSize = from->size;
    const float toSize = to->size;
    sun->size = fromSize + (toSize - fromSize) * f;
    RefreshColoursAndDirection(sun, t);
  }
  sun->lastTime = t;
}
DETIP_NATIVE(sub_822A3C00, sun_Tick);

// sun_GetDirection(sun, t): the body's azimuth at t in degrees, lerped between its keys the short way round. 0 without
// an instance.
float sun_GetDirection(const sunInstance_s* sun, float t) {
  if (sun == nullptr) {
    return 0.0f;
  }
  const sunKey_s* from = &kNoKey;
  const sunKey_s* to = &kNoKey;
  const float f = weatherCelestialFindKeys(sun->keys, t, &from, &to);
  const float start = from->azimuth;
  float change = to->azimuth - start;
  if (change > kHalfCircle) {
    change -= kFullCircle;
    return start + change * f;
  }
  if (!(change >= kMinusHalfCircle)) {
    change += kFullCircle;
  }
  return start + change * f;
}
DETIP_NATIVE(sub_822A41A8, sun_GetDirection);

// sun_GetElevation(sun, t): the body's elevation at t in degrees, lerped between its keys. 0 without an instance.
float sun_GetElevation(const sunInstance_s* sun, float t) {
  if (sun == nullptr) {
    return 0.0f;
  }
  const sunKey_s* from = &kNoKey;
  const sunKey_s* to = &kNoKey;
  const float f = weatherCelestialFindKeys(sun->keys, t, &from, &to);
  const float fromElevation = from->elevation;
  const float toElevation = to->elevation;
  return fromElevation + (toElevation - fromElevation) * f;
}
DETIP_NATIVE(sub_822A4268, sun_GetElevation);

// weatherCelestialGetDir(sun, t, out): the direction from the body to the viewer, row 2 of
// rotationY(azimuth) * rotationX(elevation).
void weatherCelestialGetDir(const sunInstance_s* sun, float t, ml::mlVec* out) {
  ml::mlMtx44 x;
  ml::mlMtx44 y;
  const float elevation = sun_GetElevation(sun, t);
  ml::mlMtxRotationAxis(&x, kAxisX, elevation * ml::kPi * kOneOver180);
  const float azimuth = sun_GetDirection(sun, t);
  ml::mlMtxRotationAxis(&y, kAxisY, azimuth * ml::kPi * kOneOver180);
  d3dx::D3DXMatrixMultiply(&x, &y, &x);
  *out = {x.m[2][0], x.m[2][1], x.m[2][2]};
}
DETIP_NATIVE(sub_822A42D0, weatherCelestialGetDir);

// weatherCelestialFindKeys(keys, t, from, to): the two keys round t (each key runs to the next, the last back to the
// first; one whose time is past the next's wraps over midnight) and how far t is between them, 0 to 1. With none found
// from and to keep what they held. The guest is handed the instance + 32 and finds the keys 2308 bytes on; natively the
// keys themselves.
float weatherCelestialFindKeys(const sunKey_s* keys, float t, const sunKey_s** from, const sunKey_s** to) {
  float at = t;
  for (int i = 0; i < 4; ++i) {
    const int next = i < 3 ? i + 1 : 0;
    const float start = keys[i].time;
    const float end = keys[next].time;
    bool found;
    if (!(start >= end)) {
      found = !(at < start) && !(at >= end);
    } else {
      found = at >= start || at < end;
    }
    if (found) {
      *to = &keys[next];
      *from = &keys[i];
      break;
    }
  }
  float end = (*to)->time;
  const float start = (*from)->time;
  if (start > end) {
    if (!(at >= end)) {
      at += 1.0f;
    }
    end += 1.0f;
  }
  if (end == start) {
    return 1.0f;
  }
  const float f = (at - start) / (end - start);
  if (f > 1.0f) {
    return 1.0f;
  }
  return std::max(0.0f, f);
}
DETIP_NATIVE(sub_822A4390, weatherCelestialFindKeys);

// weatherComponentsSunGetScreenPosition(sun, out): where the body shows on screen. The matrix stack is set to a point
// 3500 down the view from the last frame's camera, turned by the body's elevation and azimuth, and taken through the
// last frame's view and projection (the live ones on a camera cut); out gets the point's x and y over its depth.
// Returns 1 when the body is in front of the camera.
int32_t weatherComponentsSunGetScreenPosition(const sunInstance_s* sun, ml::mlVec* out) {
  ml::mlVec cameraPos;
  ml::mlMtx44 transform;
  drawcommon::drawCommonGetPrevCamPos(&cameraPos);
  ml::mlMtxStack_s* stack = ml::mlMtxStackGetThread();
  stack->top = &stack->mtx[0];
  ml::mlMtxIdentity(&stack->mtx[0]);
  ml::mlMtxStackTranslate(cameraPos.x, cameraPos.y, cameraPos.z);
  ml::mlMtxStackRotRad(kAxisX, sun->elevation * ml::kPi * kOneOver180);
  ml::mlMtxStackRotRad(kAxisY, sun->azimuth * ml::kPi * kOneOver180);
  ml::mlMtxStackTranslate(0.0f, 0.0f, kSkyDistance);

  const ml::mlMtx44* top = ml::mlMtxStackGetThread()->top;
  const cam::camMainWorkspace_s* camera = cam::camMainGetWorkspace();
  const auto usePrevious = [] { return drawcommon::drawCommonGetPrevCamValid() != 0 && drawcommon::drawCommonGetCameraCut() == 0; };
  d3dx::D3DXMatrixMultiply(&transform, top, usePrevious() ? drawcommon::drawCommonGetPrevCamView() : &camera->viewMtx);
  d3dx::D3DXMatrixMultiply(&transform, &transform, usePrevious() ? drawcommon::drawCommonGetPrevCamProjection() : &camera->projMtx);

  const float depth = transform.m[3][2];
  const float scale = 1.0f / depth;
  out->y = scale * transform.m[3][1];
  out->x = scale * transform.m[3][0];
  return depth > 0.0f ? 1 : 0;
}
DETIP_NATIVE(sub_822A44A8, weatherComponentsSunGetScreenPosition);

// weatherCelestialDrawThunk(instance, device, pass): the celestial body drawn, when there is one.
void weatherCelestialDrawThunk(weatherComponentBaseInstance_s* instance, gpu::D3DDevice* device, uint32_t pass) {
  if (instance == nullptr) {
    return;
  }
  weatherCelestialDraw(instance, device, pass);
}
DETIP_NATIVE(sub_822A4198, weatherCelestialDrawThunk);

}  // namespace detip::native::weather
