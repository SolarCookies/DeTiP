// weather_main, native: the weather object: its blends (cloud cover, rain, snow, wind), its clock and wind gusts, the
// per type component lists it creates and ticks, the rain sound, and the light the sky casts (the brightest body, the
// blended light direction and colours) for the rest of the game to read.
//
// Not native: weatherSetVertexShaderTransform (it only picks the calling thread's matrices and hands them to the GPU
// layer's vertex shader transform).

#include <algorithm>
#include <bit>

#include "game/audio/audio.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/ml/ml_serialise.h"
#include "game/serialise/serialise.h"
#include "game/weather/weather_draw_pending.h"
#include "game/weather/weather_support.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "ml/ml_rsqrt.h"
#include "ml/ml_scalar.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::weather {

namespace {

namespace fpu = ml::fpu;

constexpr float kDaysPerHour = std::bit_cast<float>(0x3D2AAAABu);              // 1 / 24, 0x821612BC
constexpr float kOneOver180 = std::bit_cast<float>(0x3BB60B61u);               // 0x82161754
constexpr double kAlmostHalf = std::bit_cast<double>(0x3FDFFFFFF543388Full);   // 0.49999999, 0x821611A0
constexpr float kLumR = std::bit_cast<float>(0x3E99999Au);                     // 0.3, 0x8210AA10
constexpr float kLumG = std::bit_cast<float>(0x3F170A3Du);                     // 0.59, 0x82161290
constexpr float kLumB = std::bit_cast<float>(0x3DE147AEu);                     // 0.11, 0x8216128C
constexpr float kMoonWeight = 1.5f;                                             // 0x820F5AA8
constexpr float kDown = -1.0f;                                                  // 0x820F5ABC
constexpr float kLowLightY = std::bit_cast<float>(0xBE6147AEu);                // -0.22, 0x82161814
constexpr float kLowLightTiltSquared = std::bit_cast<float>(0x3CA0902Eu);      // 0.0196, 0x82161810
constexpr float kLowLightBlend = 12.5f;                                         // 0x8216149C
constexpr float kLowLightTilt = std::bit_cast<float>(0xBE0F5C29u);             // -0.14, 0x8216180C
constexpr float kOffScreen = 10000.0f;                                          // 0x82161140
constexpr float kFlashScale = std::bit_cast<float>(0x3E99999Au);               // 0.3, 0x8210AA10
constexpr float kGustXRange = 0.75f;                                            // 0x8212BF74
constexpr float kGustXMin = 0.25f;                                              // 0x8212F904

// g_weatherEffectClassTable (0x82BDAE90): the getter of each type's function table. The sun and the moon share one.
constexpr weatherGetFunctionsFunc kClassTable[kComponentTypes] = {
    skyRamp_GetFunctions, skyGlow_GetFunctions, stars_GetFunctions, sun_GetFunctions, sun_GetFunctions, overcastCloud_GetFunctions,
    precipitation_GetFunctions, desaturation_GetFunctions, fog_GetFunctions, heatHaze_GetFunctions, mist_GetFunctions, cloudTextured_GetFunctions,
    horizonCloud_GetFunctions, weatherStubComponent_GetFunctions, singleClouds_GetFunctions, lightning_GetFunctions, snow_GetFunctions,
};

// The inlined mlInterpInit(blend, 0, 0, max, wrap): at 0 and staying there, in 0..max.
void InitBlend(mlFloatBlend_s* blend, float max, bool wrap) {
  blend->blendTime = 0.0f;
  blend->elapsedTime = 0.0f;
  blend->wrap = wrap;
  blend->min = 0.0f;
  blend->max = max;
  const float value = ml::mlInterpKeepInRange(blend, 0.0f);
  blend->value = value;
  blend->to = value;
  blend->from = value;
}

// A blend made to jump to value now (the inlined mlFloatBlendSetInstantly).
void SetBlendNow(mlFloatBlend_s* blend, float value) {
  const float kept = ml::mlInterpKeepInRange(blend, value);
  const float from = blend->value;
  blend->to = kept;
  blend->from = from;
  blend->blendTime = 0.0f;
  blend->elapsedTime = 0.0f;
  blend->value = kept;
}

// A sun or moon that draws now: its phase is the one it shows in.
bool IsShowing(const sunInstance_s* body) {
  return body->phase == body->enabledPhase;
}

// The first sun or moon of a type's list, and the one after a body.
const sunInstance_s* FirstBody(const weatherObject_s* weather, uint32_t type) {
  return As<sunInstance_s>(weather->componentList[type].get());
}

const sunInstance_s* NextBody(const sunInstance_s* body) {
  return As<sunInstance_s>(body->base.next.get());
}

// A component whose constructor failed, taken out of its type's list wherever base_Constructor put it (weatherNewComponent).
void UnlinkFailedComponent(Ptr<weatherComponentBaseInstance_s>* listHead, const weatherComponentBaseInstance_s* instance) {
  for (Ptr<weatherComponentBaseInstance_s>* link = listHead; *link != nullptr; link = &(*link)->next) {
    if (link->get() == instance) {
      *link = instance->next;
      return;
    }
  }
}

}  // namespace

// weatherConstructor(weather, scene): every blend at 0 (cloud, rain and snow in 0..1, the wind speed in 0..1000, its
// direction in 0..360 wrapping), the clock at midnight on day 0 of a 365 day year of 86400 second days, no components,
// the gusts set up, no reflections, and the rain sound unit cleared.
void weatherConstructor(weatherObject_s* weather, app::appScene_s* scene) {
  weather->scene = scene;
  weather->active = 0;
  weather->precipitationInstant = 0;
  InitBlend(&weather->cloudCover, 1.0f, false);
  InitBlend(&weather->precipitationLevel, 1.0f, false);
  InitBlend(&weather->precipitationRenderLevel, 1.0f, false);
  InitBlend(&weather->windSpeed, 1000.0f, false);
  InitBlend(&weather->windDirection, 360.0f, true);
  InitBlend(&weather->snowLevel, 1.0f, false);
  InitBlend(&weather->snowRenderLevel, 1.0f, false);

  weather->windVector = {0.0f, 0.0f, 0.0f};
  weather->dailyTimeFrac = 0.0f;
  weather->annualTimeDays = 0.0f;
  weather->lengthOfDayInRealtimeSecs = 86400.0f;  // 0x821611B0
  weather->lengthOfYearInGametimeDays = 365.0f;   // 0x82161750
  weather->annualTimeFrac = 0.0f;
  weather->dailyTimeDelta = 0.0f;
  for (uint32_t type = 0; type < kComponentTypes; ++type) {
    weather->componentListSize[type] = 0;
    weather->componentList[type] = nullptr;
  }
  weather->gustZOffsetDelta = 1.0f;
  weather->gustXOffset = 0.0f;
  weather->gustZOffset = 0.0f;
  weather->setInstantlyApplied = 0;
  weather->isMistOverrideActive = 0;
  weather->mistOverrideChanged = 0;
  weather->gustXWavelength = 200.0f;  // 0x8212D02C
  weather->gustXOffsetDelta = 0.5f;
  weather->gustXAmplitude = kGustXRange;
  weather->gustZWavelength = 100.0f;  // 0x8215C72C
  weather->gustZAmplitude = kGustXMin;
  for (int slot = 0; slot < 6; ++slot) {
    weather->reflectionY[slot] = 0.0f;
    weather->isBeingReflectedXZ[slot] = 0;
  }
  weather->setInstantly = 0;
  gl::glMemClear1(&weather->rainSfxUnit, 0, sizeof(weatherSfxUnit_s));
  weather->rainSfxUnit.sfxRef = 0;
  weather->rainSfxUnit.isFirstFrame = 1;
  weather->rainSfxUnit.rpc.variable[0] = 0;
  weather->rainSfxUnit.rpc.value = kDown;
}
DETIP_NATIVE(sub_822A4620, weatherConstructor);

// weatherDestructor(weather): every component destroyed (through its type's table) and freed, then the rain sound unit
// reset if it was in use. As in the original, a type whose count is above 0 with an empty list never finishes.
void weatherDestructor(weatherObject_s* weather) {
  for (uint32_t type = 0; type < kComponentTypes; ++type) {
    while (weather->componentListSize[type] > 0) {
      weatherComponentBaseInstance_s* instance = weather->componentList[type];
      if (instance == nullptr) {
        continue;
      }
      const weatherComponentFunctions_s* functions = kClassTable[instance->type]();
      functions->destructor(instance);
      --weather->componentListSize[instance->type];
      gl::glMemFree(instance);
    }
  }
  weatherSfxUnit_s* unit = &weather->rainSfxUnit;
  scene::sceneSfx_s* sfx = app::appSceneGetSfx(weather->scene);
  if (unit->listNode.nextPtr == nullptr && unit->listNode.prevPtr == nullptr) {
    return;
  }
  thread::threadSpinLockNestedLock(scene::sceneSfxGetLock(sfx));
  scene::meUnitReset(sfx, unit);
  thread::threadSpinLockNestedUnlock(scene::sceneSfxGetLock(sfx));
}
DETIP_NATIVE(sub_822A48B0, weatherDestructor);

// weatherNewComponent(weather, definition): a component of the definition's type made (its table's sizeOf bytes,
// cleared) and constructed into the weather object's list for the type, which counts it. Null for an unknown type, a
// type without a size or a constructor, or a failure. As in the original the type is only tested signed against the
// count; a negative one indexes before the class table.
//
// Native only: a constructor that fails after base_Constructor linked the instance into its type's list leaves it
// there, and the original frees it all the same. The console's constructors never fail once linked, but natively the
// sky ramp's and the sky glow's do (their meshes, built by the GPU layer, are not native yet, so their re initialisers
// return 1): the next instance of the type then walked into the freed one in base_Constructor. So a failed instance is
// taken out of its list before it is freed.
weatherComponentBaseInstance_s* weatherNewComponent(weatherObject_s* weather, const weatherComponentDefinition_s* definition) {
  if (definition == nullptr) {
    return nullptr;
  }
  const int32_t type = static_cast<int32_t>(definition->type);
  if (type >= static_cast<int32_t>(kComponentTypes)) {
    return nullptr;
  }
  const weatherComponentFunctions_s* table = kClassTable[type]();
  if (table == nullptr) {
    return nullptr;
  }
  if (table->sizeOf == nullptr || table->constructor == nullptr) {
    return nullptr;
  }
  const uint32_t size = table->sizeOf();
  auto* instance = static_cast<weatherComponentBaseInstance_s*>(gl::glMemAllocCleared(size));
  if (instance == nullptr) {
    return nullptr;
  }
  Ptr<weatherComponentBaseInstance_s>* listHead = &weather->componentList[definition->type];
  if (table->constructor(instance, definition, weather, listHead) != 0) {
    UnlinkFailedComponent(listHead, instance);
    gl::glMemFree(instance);
    return nullptr;
  }
  ++weather->componentListSize[definition->type];
  return instance;
}
DETIP_NATIVE(sub_822A49B8, weatherNewComponent);

// weatherTick(weather, t): the clock moved to the time of day t (a new day when it went back, and the year turned when
// the days run out), every blend moved on by the day delta (the rain only rises once the clouds are half way there), the
// wind vector from its direction, every component ticked, the gusts moved on (each new gust a random speed), the rain
// sound kept playing while it rains (louder the heavier) and released when it stops, and the rendered rain and snow set
// to their levels at once unless they follow them.
void weatherTick(weatherObject_s* weather, float t) {
  const float dt = SceneDeltaSeconds(weather->scene);
  float delta = t - weather->dailyTimeFrac;
  if (!(delta >= 0.0f)) {
    delta += 1.0f;
    const float days = weather->annualTimeDays + 1.0f;
    const float year = weather->lengthOfYearInGametimeDays;
    weather->annualTimeDays = days;
    if (!(days < year)) {
      weather->annualTimeDays = days - year;
    }
    weather->annualTimeFrac = weather->annualTimeDays / year;
  }
  weather->dailyTimeFrac = t;
  weather->dailyTimeDelta = delta;

  for (mlFloatBlend_s* blend : {&weather->windSpeed, &weather->windDirection, &weather->cloudCover, &weather->snowLevel, &weather->snowRenderLevel, &weather->precipitationRenderLevel}) {
    ml::mlInterpUpdate(blend, delta);
  }
  const mlFloatBlend_s& rain = weather->precipitationLevel;
  const mlFloatBlend_s& cloud = weather->cloudCover;
  if (!(rain.to > rain.value) || !(cloud.elapsedTime < cloud.blendTime * 0.5f)) {
    ml::mlInterpUpdate(&weather->precipitationLevel, delta);
  }

  weather->windVector.x = math::mathSin(weather->windDirection.value * ml::kPi * kOneOver180);
  weather->windVector.y = 0.0f;
  weather->windVector.z = -math::mathCos(weather->windDirection.value * ml::kPi * kOneOver180);

  for (uint32_t type = 0; type < kComponentTypes; ++type) {
    weatherComponentBaseInstance_s* instance = weather->componentList[type];
    if (weather->componentListSize[type] <= 0) {
      continue;
    }
    for (int32_t i = 0; instance != nullptr;) {
      instance->functions->tick(instance);
      ++i;
      const bool more = i < weather->componentListSize[type];
      instance = instance->next;
      if (!more) {
        break;
      }
    }
  }

  const float gustX = weather->gustXOffset + weather->gustXOffsetDelta * dt;
  weather->gustXOffset = gustX;
  if (!(gustX < 1.0f)) {
    weather->gustXOffset = gustX - 1.0f;
    weather->gustXOffsetDelta = RandomUnit() * kGustXRange + kGustXMin;
  }
  const float gustZ = weather->gustZOffset + weather->gustZOffsetDelta * dt;
  weather->gustZOffset = gustZ;
  if (!(gustZ < 1.0f)) {
    weather->gustZOffset = gustZ - 1.0f;
    weather->gustZOffsetDelta = RandomUnit() * kMoonWeight + 0.5f;
  }

  if (rain.value > 0.0f) {
    if (audio::audioCueGetPlayingStatus(weather->rainSfxUnit.sfxRef) == 0) {
      AssetIdString name;
      libcmt::strncpy_s(name, sizeof(AssetIdString), audio::audioMainGetWeatherCue(audio::kWeatherCueRain), sizeof(AssetIdString) - 1);
      const uint32_t token = audio::audioCueIdGetToken(name);
      scene::sceneSfxUnitRequestHash(app::appSceneGetSfx(weather->scene), &weather->rainSfxUnit, 0, nullptr, &token, 0, nullptr, 0, 0.0f);
    } else {
      const float dry = 1.0f - rain.value;
      const float drySquared = dry * dry;
      const float volume = 1.0f - drySquared * dry;
      weather->rainSfxUnit.runTimeVolumeScale = std::min(volume, 1.0f);
    }
  } else {
    scene::sceneSfxUnitRelease(app::appSceneGetSfx(weather->scene), &weather->rainSfxUnit);
  }

  if (weather->precipitationInstant == 0) {
    SetBlendNow(&weather->precipitationRenderLevel, rain.value);
    SetBlendNow(&weather->snowRenderLevel, weather->snowLevel.value);
  }
}
DETIP_NATIVE(sub_822A4AB0, weatherTick);

// weatherSetSnowRenderLevel(weather, level, hours): the rendered snow blended to level over hours, or set at once for no
// time (name proposed).
void weatherSetSnowRenderLevel(weatherObject_s* weather, float level, float hours) {
  mlFloatBlend_s* blend = &weather->snowRenderLevel;
  const float days = hours * kDaysPerHour;
  const float kept = ml::mlInterpKeepInRange(blend, level);
  const float from = blend->value;
  if (days > 0.0f) {
    blend->blendTime = days;
  } else {
    blend->blendTime = 0.0f;
    blend->value = kept;
  }
  blend->elapsedTime = 0.0f;
  blend->from = from;
  blend->to = kept;
}
DETIP_NATIVE(sub_822A4EB8, weatherSetSnowRenderLevel);

// weatherGetWindSpeed(weather, position): the wind speed, at a position the blend's value times 1 plus two gusts (sine
// waves along x and z, in wavelengths from their moving offsets).
float weatherGetWindSpeed(const weatherObject_s* weather, const ml::mlVec* position) {
  if (position == nullptr) {
    return weather->windSpeed.value;
  }
  const float waveX = position->x / weather->gustXWavelength + weather->gustXOffset;
  const float waveZ = position->z / weather->gustZWavelength + weather->gustZOffset;
  const float wholeX = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(waveX) - kAlmostHalf));
  const float wholeZ = static_cast<float>(fpu::ConvertToInt64(static_cast<double>(waveZ) - kAlmostHalf));
  const float sineX = math::mathSin((waveX - wholeX) * ml::kTwoPi);
  const float sineZ = math::mathSin((waveZ - wholeZ) * ml::kTwoPi);
  const float gustZ = sineZ * weather->gustZAmplitude;
  const float gusts = gustZ + sineX * weather->gustXAmplitude + 1.0f;
  return weather->windSpeed.value * gusts;
}
DETIP_NATIVE(sub_822A4F28, weatherGetWindSpeed);

// weatherFindBrightestCelestial(weather, t): the showing sun or moon whose colour table at t is the brightest (luminance
// 0.3 r + 0.59 g + 0.11 b above 0), or null.
sunInstance_s* weatherFindBrightestCelestial(const weatherObject_s* weather, float t) {
  const sunInstance_s* best = nullptr;
  float brightness = 0.0f;
  if (weather == nullptr) {
    return nullptr;
  }
  mlFloatColour_s colour;
  for (uint32_t type = kSun; type <= kMoon; ++type) {
    for (const sunInstance_s* body = FirstBody(weather, type); body != nullptr; body = NextBody(body)) {
      if (!IsShowing(body)) {
        continue;
      }
      LerpHour(body->colours[3], t, &colour);
      const float luminance = colour.g * kLumG + colour.r * kLumR + colour.b * kLumB;
      if (luminance > brightness) {
        best = body;
        brightness = luminance;
      }
    }
  }
  return const_cast<sunInstance_s*>(best);
}
DETIP_NATIVE(sub_822A5038, weatherFindBrightestCelestial);

// meGetBrightestLightComponents(weather, t, first, second): per channel the brightest of the showing bodies' two light
// tables at t (tables 3 and 5), from black.
void meGetBrightestLightComponents(const weatherObject_s* weather, float t, mlFloatColour_s* first, mlFloatColour_s* second) {
  first->r = 0.0f;
  first->a = 1.0f;
  second->r = 0.0f;
  second->a = 1.0f;
  first->g = 0.0f;
  first->b = 0.0f;
  second->g = 0.0f;
  second->b = 0.0f;
  if (weather == nullptr) {
    return;
  }
  mlFloatColour_s a;
  mlFloatColour_s b;
  for (uint32_t type = kSun; type <= kMoon; ++type) {
    for (const sunInstance_s* body = FirstBody(weather, type); body != nullptr; body = NextBody(body)) {
      if (!IsShowing(body)) {
        continue;
      }
      LerpHour(body->colours[3], t, &a);
      LerpHour(body->colours[5], t, &b);
      const float ag = first->g;
      const float ab = first->b;
      const float br = second->r;
      const float bg = second->g;
      first->r = std::max(a.r, first->r);
      first->g = std::max(a.g, ag);
      first->b = std::max(a.b, ab);
      second->r = std::max(b.r, br);
      const float bb = second->b;
      second->g = std::max(b.g, bg);
      second->b = std::max(b.b, bb);
    }
  }
}
DETIP_NATIVE(sub_822A5148, meGetBrightestLightComponents);

// weatherGetLightningFlash(weather, out): the brightest flash of the lightning showing now (0 without), into out when
// given. Nonzero when there is one.
int32_t weatherGetLightningFlash(const weatherObject_s* weather, float* out) {
  float best = 0.0f;
  for (const weatherComponentBaseInstance_s* bolt = weather->componentList[kLightning]; bolt != nullptr; bolt = bolt->next) {
    const lightningInstance* lightning = As<lightningInstance>(bolt);
    if (lightning->showTime > 0.0f && lightning->alpha > best) {
      best = lightning->alpha;
    }
  }
  if (out != nullptr) {
    *out = best;
  }
  return best > 0.0f ? 1 : 0;
}
DETIP_NATIVE(sub_822A52D8, weatherGetLightningFlash);

// weatherGetBrightestAmbientLightColour(weather, out): the ambient light: per channel the brightest showing body's
// ambient (table 2) blended by the clear sky with its cloudy ambient (table 4), dimmed during a lightning flash. The
// original reads the cover before it tests the weather (a null one reads guest address 8, which is zero), and hands
// even a null weather on to weatherGetLightningFlash.
void weatherGetBrightestAmbientLightColour(const weatherObject_s* weather, mlFloatColour_s* out) {
  const float cover = weather != nullptr ? weather->cloudCover.value : 0.0f;
  float cloudyR = 0.0f;
  float cloudyG = 0.0f;
  float cloudyB = 0.0f;
  *out = {0.0f, 0.0f, 0.0f, 1.0f};
  const float clear = 1.0f - cover;
  if (weather != nullptr) {
    mlFloatColour_s clearSky;
    mlFloatColour_s cloudySky;
    for (uint32_t type = kSun; type <= kMoon; ++type) {
      for (const sunInstance_s* body = FirstBody(weather, type); body != nullptr; body = NextBody(body)) {
        if (!IsShowing(body)) {
          continue;
        }
        const float t = weather->dailyTimeFrac;
        LerpHour(body->colours[2], t, &clearSky);
        LerpHour(body->colours[4], t, &cloudySky);
        out->r = std::max(clearSky.r, out->r);
        out->g = std::max(clearSky.g, out->g);
        out->b = std::max(clearSky.b, out->b);
        cloudyR = std::max(cloudySky.r, cloudyR);
        cloudyG = std::max(cloudySky.g, cloudyG);
        cloudyB = std::max(cloudySky.b, cloudyB);
      }
    }
  }
  const float cloudy = 1.0f - clear;
  const float clearR = out->r * clear;
  const float clearB = clear * out->b;
  const float g = out->g;
  const float cloudyGPart = cloudy * cloudyG;
  out->r = clearR + cloudy * cloudyR;
  out->b = clearB + cloudy * cloudyB;
  out->g = cloudyGPart + g * clear;
  float flash;
  if (weatherGetLightningFlash(weather, &flash) != 0) {
    const float scale = ml::mlMap(flash, kFlashScale, 1.0f, 1.0f, kFlashScale);
    const float sg = out->g;
    const float sb = out->b;
    out->r *= scale;
    out->g = sg * scale;
    out->b = scale * sb;
  }
}
DETIP_NATIVE(sub_822A5338, weatherGetBrightestAmbientLightColour);

// weatherGetBrightestLightDirection(weather, out, t): the direction from the brightest body (straight down without).
void weatherGetBrightestLightDirection(const weatherObject_s* weather, ml::mlVec* out, float t) {
  const sunInstance_s* body = weatherFindBrightestCelestial(weather, t);
  if (body != nullptr) {
    weatherCelestialGetDir(body, t, out);
  } else {
    *out = {0.0f, kDown, 0.0f};
  }
}
DETIP_NATIVE(sub_822A5568, weatherGetBrightestLightDirection);

// weatherGetBlendedDirectionalLightColourBelowClouds(weather, out): the directional light under the clouds: the
// brightest clear sky light (table 3) blended by the cover with the brightest cloudy one (table 5); during a lightning
// flash every channel at least the flash (at most 1).
void weatherGetBlendedDirectionalLightColourBelowClouds(const weatherObject_s* weather, mlFloatColour_s* out) {
  const float cover = weather->cloudCover.value;
  const float t = weather->dailyTimeFrac;
  const float clear = 1.0f - cover;
  mlFloatColour_s cloudy;
  meGetBrightestLightComponents(weather, t, out, &cloudy);
  const float cloudyShare = 1.0f - clear;
  const float g = out->g;
  const float b = out->b;
  const float cloudyG = cloudyShare * cloudy.g;
  const float cloudyB = cloudyShare * cloudy.b;
  out->r = cloudyShare * cloudy.r + out->r * clear;
  out->g = cloudyG + g * clear;
  out->b = cloudyB + b * clear;
  float flash;
  if (weatherGetLightningFlash(weather, &flash) != 0) {
    float level = flash;
    level = std::min(1.0f, level);
    out->r = std::max(level, out->r);
    out->g = std::max(level, out->g);
    out->b = std::max(level, out->b);
  }
}
DETIP_NATIVE(sub_822A55D8, weatherGetBlendedDirectionalLightColourBelowClouds);

// weatherGetBlendedLightDirection(weather, out, t): the light direction: the directions of up to three showing bodies
// weighted by their brightness (a moon's half as much again) and normalised, straight down without. A light lower than
// 0.22 below the horizon swings towards a fixed tilt of -0.14 below it, fully at 0.08.
void weatherGetBlendedLightDirection(const weatherObject_s* weather, ml::mlVec* out, float t) {
  int32_t count = 0;
  if (weather != nullptr) {
    mlFloatColour_s colour;
    float weights[3];
    ml::mlVec directions[3];
    for (uint32_t type = kSun; type <= kMoon && count < 3; ++type) {
      for (const sunInstance_s* body = FirstBody(weather, type); body != nullptr && count < 3; body = NextBody(body)) {
        if (!IsShowing(body)) {
          continue;
        }
        LerpHour(body->colours[3], t, &colour);
        const float luminance = colour.g * kLumG + colour.b * kLumB + colour.r * kLumR;
        if (!(luminance > 0.0f)) {
          continue;
        }
        weatherCelestialGetDir(body, t, &directions[count]);
        weights[count] = luminance;
        if (type == kMoon) {
          weights[count] = luminance * kMoonWeight;
        }
        ++count;
      }
    }
    if (count > 0) {
      *out = {};
      for (int32_t i = 0; i < count; ++i) {
        *out += directions[i] * weights[i];
      }
      *out *= ml::mlFastInvSqrt(LengthSq(*out));
    }
  }
  if (count <= 0) {
    *out = {0.0f, kDown, 0.0f};
  }

  if (out->y > kLowLightY) {
    const float blend = std::max(0.0f, std::min((out->y - kLowLightY) * kLowLightBlend, 1.0f));
    const ml::mlVec tilted{out->x, kLowLightTilt, out->z};
    *out = Lerp(*out, tilted * ml::mlFastInvSqrt(LengthSqXZ(*out) + kLowLightTiltSquared), blend);
    *out *= ml::mlFastInvSqrt(LengthSq(*out));
  }
}
DETIP_NATIVE(sub_822A5700, weatherGetBlendedLightDirection);

// weatherGetCloudAmbientColour(weather, t, out): the cloud sprites' ambient colour for now, mid grey without clouds.
void weatherGetCloudAmbientColour(const weatherObject_s* weather, [[maybe_unused]] float t, mlFloatColour_s* out) {
  if (weather->componentListSize[kSingleClouds] != 0) {
    weatherComponentsSingleCloudsGetAverageCloudColour(As<singleCloudsInstance>(weather->componentList[kSingleClouds].get()), out, 0.0f);
    return;
  }
  *out = {0.5f, 0.5f, 0.5f, 1.0f};
}
DETIP_NATIVE(sub_822A5AA0, weatherGetCloudAmbientColour);

// weatherSetIsBeingReflectedXZ(weather, reflected): whether the calling thread draws the sky mirrored in the water.
void weatherSetIsBeingReflectedXZ(weatherObject_s* weather, uint32_t reflected) {
  weather->isBeingReflectedXZ[ml::mlThreadId()] = reflected;
}
DETIP_NATIVE(sub_822A6AE8, weatherSetIsBeingReflectedXZ);

// weatherSetReflectionY(weather, y): the calling thread's mirror plane height.
void weatherSetReflectionY(weatherObject_s* weather, float y) {
  weather->reflectionY[ml::mlThreadId()] = y;
}
DETIP_NATIVE(sub_822A6B38, weatherSetReflectionY);

// weatherSetViewMatrix(weather, view): the calling thread's view matrix copied in (not onto itself).
void weatherSetViewMatrix(weatherObject_s* weather, const ml::mlMtx44* view) {
  ml::mlMtx44& own = weather->viewMtx[ml::mlThreadId()];
  if (view != &own) {
    own = *view;
  }
}
DETIP_NATIVE(sub_822A6B88, weatherSetViewMatrix);

// weatherSetProjectionMatrix(weather, projection): the calling thread's projection copied in (not onto itself).
void weatherSetProjectionMatrix(weatherObject_s* weather, const ml::mlMtx44* projection) {
  ml::mlMtx44& own = weather->projectionMtx[ml::mlThreadId()];
  if (projection != &own) {
    own = *projection;
  }
}
DETIP_NATIVE(sub_822A6BE8, weatherSetProjectionMatrix);

// weatherGetSkyAmbient(weather, out): the sky's colour for now (black without a sky) lerped by the cloud cover towards
// the horizon band's (when there is one).
void weatherGetSkyAmbient(const weatherObject_s* weather, mlFloatColour_s* out) {
  mlFloatColour_s colour;
  float r;
  float g;
  float b;
  float a;
  if (weather->componentListSize[kSkyRamp] > 0) {
    const skyRampInstance_s* sky = As<skyRampInstance_s>(weather->componentList[kSkyRamp].get());
    LerpHour(sky->rampColours, sky->base.parent->dailyTimeFrac, &colour);
    a = colour.a;
    b = colour.b;
    g = colour.g;
    r = colour.r;
  } else {
    r = 0.0f;
    colour.r = r;
    g = 0.0f;
    colour.g = g;
    b = 0.0f;
    colour.b = b;
    a = 0.0f;
    colour.a = a;
  }
  if (weather->componentListSize[kHorizonCloud] > 0) {
    weatherHorizonGetColour(As<horizonCloudInstance>(weather->componentList[kHorizonCloud].get()), &colour, 0.0f);
    const float cover = weather->cloudCover.value;
    const float dr = colour.r - r;
    const float dg = colour.g - g;
    const float db = colour.b - b;
    const float da = colour.a - a;
    *out = {r + dr * cover, g + dg * cover, b + db * cover, a + da * cover};
  } else {
    *out = colour;
  }
}
DETIP_NATIVE(sub_822A7200, weatherGetSkyAmbient);

// weatherMainGetAverageCloudColour(weather, out, k): the horizon band's colour (weatherHorizonGetColour with k) into out,
// 1; 0 without a band.
int32_t weatherMainGetAverageCloudColour(const weatherObject_s* weather, mlFloatColour_s* out, float k) {
  if (weather->componentListSize[kHorizonCloud] <= 0) {
    return 0;
  }
  weatherHorizonGetColour(As<horizonCloudInstance>(weather->componentList[kHorizonCloud].get()), out, k);
  return 1;
}
DETIP_NATIVE(sub_822A7350, weatherMainGetAverageCloudColour);

// weatherGetSunScreenPos(weather, out): the screen position of the body higher in the sky of the first sun and the first
// moon, (10000, 10000) when it is behind the camera or there is no sun. With a sun and no moon the sun is projected but
// the answer is still (10000, 10000).
void weatherGetSunScreenPos(const weatherObject_s* weather, ml::mlVec* out) {
  if (weather->componentListSize[kSun] > 0) {
    const sunInstance_s* sun = FirstBody(weather, kSun);
    if (weather->componentListSize[kMoon] > 0) {
      const sunInstance_s* moon = FirstBody(weather, kMoon);
      ml::mlVec sunDirection;
      ml::mlVec moonDirection;
      weatherCelestialGetDir(sun, weather->dailyTimeFrac, &sunDirection);
      weatherCelestialGetDir(moon, weather->dailyTimeFrac, &moonDirection);
      const sunInstance_s* body = sunDirection.y >= moonDirection.y ? moon : sun;
      if (weatherComponentsSunGetScreenPosition(body, out) != 0) {
        return;
      }
    } else {
      weatherComponentsSunGetScreenPosition(sun, out);
    }
  }
  out->x = kOffScreen;
  out->y = kOffScreen;
}
DETIP_NATIVE(sub_822A7398, weatherGetSunScreenPos);

namespace {

constexpr uint32_t kTypeIdFloatBlend = 1018;  // mlFloatBlend_s
constexpr uint32_t kReflectionViews = 6;

// The weather object's blends in the order they are saved, with their names.
struct SerialisedBlend {
  mlFloatBlend_s weatherObject_s::* blend;
  const char* name;
};

constexpr SerialisedBlend kBlends[] = {
    {&weatherObject_s::cloudCover, "cloudCover"},
    {&weatherObject_s::precipitationLevel, "precipitationLevel"},
    {&weatherObject_s::precipitationRenderLevel, "precipitationRenderLevel"},
    {&weatherObject_s::snowLevel, "snowLevel"},
    {&weatherObject_s::snowRenderLevel, "snowRenderLevel"},
    {&weatherObject_s::windSpeed, "windSpeed"},
    {&weatherObject_s::windDirection, "windDirection"},
};

// The clock and gust floats in the order they are saved, with their names.
struct SerialisedFloat {
  float weatherObject_s::* field;
  const char* name;
};

constexpr SerialisedFloat kFloats[] = {
    {&weatherObject_s::lengthOfDayInRealtimeSecs, "lengthOfDayInRealtimeSecs"},
    {&weatherObject_s::lengthOfYearInGametimeDays, "lengthOfYearInGametimeDays"},
    {&weatherObject_s::dailyTimeFrac, "dailyTimeFrac"},
    {&weatherObject_s::annualTimeDays, "annualTimeDays"},
    {&weatherObject_s::annualTimeFrac, "annualTimeFrac"},
    {&weatherObject_s::dailyTimeDelta, "dailyTimeDelta"},
    {&weatherObject_s::gustXWavelength, "gustXWavelength"},
    {&weatherObject_s::gustXOffset, "gustXOffset"},
    {&weatherObject_s::gustXOffsetDelta, "gustXOffsetDelta"},
    {&weatherObject_s::gustXAmplitude, "gustXAmplitude"},
    {&weatherObject_s::gustZWavelength, "gustZWavelength"},
    {&weatherObject_s::gustZOffset, "gustZOffset"},
    {&weatherObject_s::gustZOffsetDelta, "gustZOffsetDelta"},
    {&weatherObject_s::gustZAmplitude, "gustZAmplitude"},
};

}  // namespace

// weatherObject_Serialise(stream, weather): the weather saved or loaded: whether it is active, its seven blends and
// wind vector, its clock and wind gust floats, the six views' reflection flags and heights (each array as a loop), and
// whether it was set instantly (a read clears the applied flag) and the mist override. The guest inlines the write of
// the last two bools; it is serialiseStreamWriteBoolX's. Returns 1.
int32_t weatherObject_Serialise(serialise::serialiseStream_s* stream, weatherObject_s* weather) {
  using namespace serialise;
  serialiseStreamSetStructureSizeIfUnset(stream, sizeof(weatherObject_s));
  RWBool(stream, &weather->active, "active");
  for (const SerialisedBlend& blend : kBlends) {
    RWStructure(stream, &(weather->*blend.blend), blend.name, kTypeIdFloatBlend, 1, ml::mlFloatBlend_Serialise);
  }
  RWStructure(stream, &weather->windVector, "windVector", ml::kTypeIdVec, 1, ml::mlVec_Serialise);
  for (const SerialisedFloat& field : kFloats) {
    RWFloat(stream, &(weather->*field.field), field.name);
  }
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint32_t view = 0; view < kReflectionViews; ++view) {
    RWBool(stream, &weather->isBeingReflectedXZ[view], "isBeingReflectedXZ");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 1);
  for (uint32_t view = 0; view < kReflectionViews; ++view) {
    RWFloat(stream, &weather->reflectionY[view], "reflectionY");
  }
  serialiseStreamSetIsSerialisingLoop(stream, 0);
  RWBool(stream, &weather->setInstantly, "setInstantly");
  if (stream->streamType == kStreamRead) {
    weather->setInstantlyApplied = 0;
  }
  RWBool(stream, &weather->isMistOverrideActive, "isMistOverrideActive");
  return 1;
}
DETIP_NATIVE(sub_822A7458, weatherObject_Serialise);

// weatherSetVertexShaderTransform(weather, world, device): the vertex shader's transform constants from world and the
// calling thread's weather view and projection, reflected about the thread's water plane while the weather is drawn in
// a reflection.
void weatherSetVertexShaderTransform(weatherObject_s* weather, const ml::mlMtx44* world, gpu::D3DDevice* device) {
  if (weather->isBeingReflectedXZ[ml::mlThreadId()] == 0) {
    const uint32_t projectionSlot = ml::mlThreadId();
    const uint32_t viewSlot = ml::mlThreadId();
    drawcommon::drawCommonSetVertexShaderTransformMtxWithDeviceAndSuppliedMatrices(device, 0, world, &weather->viewMtx[viewSlot], &weather->projectionMtx[projectionSlot]);
    return;
  }
  const uint32_t projectionSlot = ml::mlThreadId();
  const uint32_t viewSlot = ml::mlThreadId();
  const uint32_t planeSlot = ml::mlThreadId();
  const float y = weather->reflectionY[planeSlot];
  drawcommon::drawCommonSetVertexShaderTransformMtxXZReflectedWithDeviceAndSuppliedMatrices(device, 0, world, y, &weather->viewMtx[viewSlot], &weather->projectionMtx[projectionSlot]);
}
DETIP_NATIVE(sub_822A6C48, weatherSetVertexShaderTransform);

}  // namespace detip::native::weather
