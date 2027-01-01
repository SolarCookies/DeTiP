// weather_components_singleclouds, native: the cloud sprites (type 14). A ring of clouds round the sky, as many showing
// as the cloud cover asks for: a cloud fades in and climbs to a random pitch, and fading out sinks below the horizon
// again.

#include <algorithm>
#include <bit>
#include <cmath>

#include "game/asset/asset.h"
#include "game/gl/gl_mem/gl_mem.h"
#include "game/weather/weather_support.h"
#include "ml/ml_constants.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

namespace fpu = ml::fpu;

constexpr float kCoverStart = std::bit_cast<float>(0x3DCCCCCDu);         // 0.1, 0x8215C720; also the pitch tolerance
constexpr float kCoverScale = std::bit_cast<float>(0x40555555u);         // 1 / 0.3, 0x82161758
constexpr float kFadeRate = std::bit_cast<float>(0x3E4CCCCDu);           // 0.2, 0x820C92DC: alpha and speed per second
constexpr float kRiseMaxSpeed = std::bit_cast<float>(0x3F4CCCCDu);       // 0.8, 0x8204CCD0
constexpr float kSinkMaxSpeedMin = std::bit_cast<float>(0x3F19999Au);    // 0.6, 0x820CC430
constexpr float kSinkMaxSpeedRange = 0.5f;                                // 0x820CC70C
constexpr float kMoveDelay = 10.0f;                                       // 0x8210A9F4
constexpr float kPitchRate = std::bit_cast<float>(0x3CA3D70Au);          // 0.02, 0x82161120
constexpr float kScaleMin = 185.0f;                                       // 0x8216187C
constexpr float kScaleRange = 430.0f;                                     // 0x82161878
constexpr float kUnplacedYaw = -1.0f;                                     // 0x820F5ABC
constexpr float kPitchFromFacing = std::bit_cast<float>(0x3E19999Au);    // 0.15, 0x82161138
constexpr float kPitchMin = std::bit_cast<float>(0x3EB33333u);           // 0.35, 0x82BC0EE4
constexpr float kPitchMax = std::bit_cast<float>(0x3F8CCCCDu);           // 1.1, 0x8212E10C

// speed moved towards speed + change, by at most step either way (the original's fsel pair).
float Approach(float speed, float change, float step) {
  const float down = -step;
  const float atMost = std::min(std::max(down, change), step);
  return atMost + speed;
}

}  // namespace

// singleClouds_GetFunctions(): the cloud sprites' function table (0x82BDAF74).
weatherComponentFunctions_s* singleClouds_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({singleClouds_SizeOf, meSingleCloudsConstructor, meSingleCloudsDestructor, meSingleCloudsReInitialise, meSingleCloudsTick, weatherComponentsSingleClouds_Render, nullptr, meSingleCloudsForceToCurrent});
  return table;
}
DETIP_NATIVE(sub_8229FD18, singleClouds_GetFunctions);

// singleClouds_SizeOf(): the bytes of a singleCloudsInstance.
uint32_t singleClouds_SizeOf() {
  return sizeof(singleCloudsInstance);
}
DETIP_NATIVE(sub_8229FD28, singleClouds_SizeOf);

// meSingleCloudsConstructor(instance, definition, weather, listHead): the base linked in, the sprite mesh built, the
// textures and tables loaded and the clouds placed. Returns 1 on failure, else what the re-initialise returned.
int32_t meSingleCloudsConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, singleClouds_GetFunctions(), weather, listHead, [&] {
    singleCloudsInstance* clouds = As<singleCloudsInstance>(instance);
    const singleCloudsDefinition_s* source = DefinitionAs<singleCloudsDefinition_s>(definition);
    weatherComponentsSingleClouds_meGenerateMeshVertices(clouds, source);
    const int32_t result = meSingleCloudsReInitialise(instance, definition);
    meInitCloudData(clouds, source);
    return result;
  });
}
DETIP_NATIVE(sub_8229FD30, meSingleCloudsConstructor);

// meSingleCloudsDestructor(instance): the instance unlinked, every texture closed, the mesh released and the clouds
// freed. It does not test the instance.
void meSingleCloudsDestructor(weatherComponentBaseInstance_s* instance) {
  base_Destructor(instance);
  singleCloudsInstance* clouds = As<singleCloudsInstance>(instance);
  for (CloudTextures& pair : clouds->textures) {
    if (pair.texture != nullptr) {
      asset::assetManCloseData(pair.texture);
    }
    if (pair.normal != nullptr) {
      asset::assetManCloseData(pair.normal);
    }
  }
  if (clouds->meshVertices != nullptr) {
    gpu::D3DResource_Release(clouds->meshVertices);
  }
  if (clouds->cloudData != nullptr) {
    gl::glMemFree(clouds->cloudData);
  }
}
DETIP_NATIVE(sub_8229FDB0, meSingleCloudsDestructor);

// meSingleCloudsReInitialise(instance, definition): the texture pairs opened (a pair counts when its texture aid is set;
// a missing normal map stays null) and the hourly tables loaded. Returns 1 without an instance or a definition.
int32_t meSingleCloudsReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  singleCloudsInstance* clouds = As<singleCloudsInstance>(instance);
  const singleCloudsDefinition_s* source = DefinitionAs<singleCloudsDefinition_s>(definition);
  clouds->numTextures = 0;
  for (const singleCloudTextures& pair : source->textures) {
    if (!HoldsAid(pair.textureAid)) {
      continue;
    }
    clouds->textures[clouds->numTextures].texture = OpenTexture(pair.textureAid);
    if (HoldsAid(pair.normalMapAid)) {
      clouds->textures[clouds->numTextures].normal = OpenTexture(pair.normalMapAid);
    } else {
      clouds->textures[clouds->numTextures].normal = nullptr;
    }
    ++clouds->numTextures;
  }
  weatherExtractLightColours(source->lightingAid, &clouds->ambientColours, &clouds->directionalColours);
  return 0;
}
DETIP_NATIVE(sub_8229FE30, meSingleCloudsReInitialise);

// meSingleCloudsTick(instance): the clouds the cover asks for (numClouds * (cover - 0.1) / 0.3, all of them from 0.4)
// set fading in or out when that number changes, then each cloud moved: after its delay, a fading in cloud gains alpha,
// then climbs at its speed to its target pitch and settles; a fading out cloud sinks to its target pitch and loses
// alpha, and is off at 0. Clouds that are off are counted.
void meSingleCloudsTick(weatherComponentBaseInstance_s* instance) {
  singleCloudsInstance* clouds = As<singleCloudsInstance>(instance);
  const weatherObject_s* weather = instance->parent;
  const float dt = SceneDeltaSeconds(weather->scene);
  const float cover = weather->cloudCover.value;
  float share = (cover - kCoverStart) * kCoverScale;
  if (share > 1.0f) {
    share = 1.0f;
  } else {
    share = std::max(0.0f, share);
  }
  const int32_t lastWanted = clouds->lastWantedClouds;
  const int32_t wanted = fpu::ConvertToInt32TowardZero(static_cast<float>(clouds->numClouds) * share);
  if (wanted != lastWanted) {
    if (wanted > lastWanted) {
      for (int32_t i = lastWanted, left = wanted - lastWanted; left != 0; ++i, --left) {
        CloudData* cloud = &clouds->cloudData[i];
        cloud->mode = kCloudFadingIn;
        if (cloud->alpha > 0.0f) {
          continue;
        }
        cloud->alpha = 0.0f;
        cloud->pitch = RandomUnit() * kFadeRate;
        cloud->speed = 0.0f;
        const float speedRandom = RandomUnit();
        cloud->maxSpeed = speedRandom * kRiseMaxSpeed + kRiseMaxSpeed;
        const float delayRandom = RandomUnit();
        cloud->moveDelay = delayRandom * kMoveDelay;
      }
    } else {
      int32_t i = wanted;
      do {
        CloudData* cloud = &clouds->cloudData[i];
        cloud->mode = kCloudFadingOut;
        cloud->targetPitch = RandomUnit() * kFadeRate;
        cloud->speed = -cloud->speed;
        const float speedRandom = RandomUnit();
        cloud->maxSpeed = speedRandom * kSinkMaxSpeedRange + kSinkMaxSpeedMin;
        const float delayRandom = RandomUnit();
        cloud->moveDelay = delayRandom * kMoveDelay;
        ++i;
      } while (i < lastWanted);
    }
    clouds->lastWantedClouds = wanted;
  }

  clouds->numDisabled = 0;
  for (int32_t i = 0; i < clouds->numClouds; ++i) {
    CloudData* cloud = &clouds->cloudData[i];
    const uint32_t mode = cloud->mode;
    if (mode < kCloudFadingIn) {
      ++clouds->numDisabled;
      continue;
    }
    if (mode >= kCloudOn) {
      continue;
    }
    const float delay = cloud->moveDelay;
    if (delay > 0.0f) {
      cloud->moveDelay = delay - dt;
      continue;
    }
    if (mode == kCloudFadingIn) {
      const float alpha = cloud->alpha;
      if (!(alpha >= 1.0f)) {
        const float raised = alpha + dt * kFadeRate;
        cloud->alpha = raised;
        if (!(raised < 1.0f)) {
          cloud->alpha = 1.0f;
          cloud->targetPitch = meGetTargetPitch(cloud->yaw);
          cloud->reachedTargetPitch = 0;
        }
        continue;
      }
      const float speed = cloud->speed;
      const float step = dt * kFadeRate;
      if (cloud->reachedTargetPitch != 0) {
        const float slowed = Approach(speed, -speed, step);
        cloud->speed = slowed;
        if (!(slowed > 0.0f)) {
          cloud->mode = kCloudOn;
        }
      } else {
        const float distance = cloud->targetPitch - cloud->pitch;
        cloud->speed = Approach(speed, 1.0f - speed, step);
        if (!(std::fabs(distance) >= kCoverStart)) {
          cloud->reachedTargetPitch = 1;
        }
      }
      const float climb = cloud->maxSpeed * dt * cloud->speed;
      cloud->pitch += climb * kPitchRate;
    } else {
      const float target = cloud->targetPitch;
      const float pitch = cloud->pitch;
      const float speed = cloud->speed;
      const float step = dt * kFadeRate;
      if (pitch > target) {
        cloud->speed = Approach(speed, 1.0f - speed, step);
      } else {
        const float lowered = cloud->alpha - step;
        cloud->alpha = lowered;
        cloud->speed = Approach(speed, -speed, step);
        if (!(lowered > 0.0f)) {
          cloud->mode = kCloudOff;
        }
      }
      const float sink = cloud->maxSpeed * dt * cloud->speed;
      cloud->pitch = pitch - sink * kPitchRate;
    }
  }
}
DETIP_NATIVE(sub_8229FF08, meSingleCloudsTick);

// meSingleCloudsForceToCurrent(instance): a tick, then every fading cloud finished at once: fading in ones are fully
// shown at their target pitch (drawn now), fading out ones are off.
void meSingleCloudsForceToCurrent(weatherComponentBaseInstance_s* instance) {
  meSingleCloudsTick(instance);
  singleCloudsInstance* clouds = As<singleCloudsInstance>(instance);
  for (int32_t i = 0; i < clouds->numClouds; ++i) {
    CloudData* cloud = &clouds->cloudData[i];
    const uint32_t mode = cloud->mode;
    if (mode == kCloudFadingIn) {
      cloud->alpha = 1.0f;
      cloud->pitch = meGetTargetPitch(cloud->yaw);
      cloud->reachedTargetPitch = 1;
      cloud->mode = kCloudOn;
    } else if (mode == kCloudFadingOut) {
      cloud->alpha = 0.0f;
      cloud->mode = kCloudOff;
    } else {
      continue;
    }
    cloud->speed = 0.0f;
  }
}
DETIP_NATIVE(sub_822A0470, meSingleCloudsForceToCurrent);

// meInitCloudData(clouds, definition): room for the definition's maxClouds clouds, each given a random texture and scale
// (185 to 615) and left off, then spread evenly round the sky in a random order (each takes a random free slot, or the
// next free one after it).
void meInitCloudData(singleCloudsInstance* clouds, const singleCloudsDefinition_s* definition) {
  const int32_t count = definition->maxClouds;
  clouds->numClouds = count;
  clouds->cloudData = static_cast<CloudData*>(gl::glMemAlloc(static_cast<uint32_t>(count) * static_cast<uint32_t>(sizeof(CloudData))));
  for (int32_t i = 0; i < clouds->numClouds; ++i) {
    CloudData* cloud = &clouds->cloudData[i];
    const float textureRandom = RandomUnit();
    const float textures = static_cast<float>(clouds->numTextures);
    cloud->textureIdx = static_cast<int32_t>(textureRandom * textures);
    cloud->alpha = 0.0f;
    const float scaleRandom = RandomUnit();
    cloud->scale = scaleRandom * kScaleRange + kScaleMin;
    cloud->mode = kCloudOff;
    cloud->speed = 0.0f;
    cloud->yaw = kUnplacedYaw;
  }
  for (int32_t i = 0; i < clouds->numClouds; ++i) {
    const float slotRandom = RandomUnit();
    CloudData* data = clouds->cloudData;
    int32_t slot = static_cast<int32_t>(slotRandom * static_cast<float>(clouds->numClouds));
    if (!(data[slot].yaw < 0.0f)) {
      const int32_t countNow = clouds->numClouds;
      do {
        ++slot;
        if (slot >= countNow) {
          slot = 0;
        }
      } while (data[slot].yaw >= 0.0f);
    }
    data[slot].yaw = static_cast<float>(i) * ml::kTwoPi / static_cast<float>(clouds->numClouds);
  }
}
DETIP_NATIVE(sub_822A1038, meInitCloudData);

// weatherComponentsSingleCloudsGetAverageCloudColour(clouds, out, k): the clouds' ambient colour for now, plus k times
// their directional colour (rgb only) when k is above 0.
void weatherComponentsSingleCloudsGetAverageCloudColour(const singleCloudsInstance* clouds, mlFloatColour_s* out, float k) {
  LerpHour(clouds->ambientColours, clouds->base.parent->dailyTimeFrac, out);
  if (k > 0.0f) {
    mlFloatColour_s lit;
    LerpHour(clouds->directionalColours, clouds->base.parent->dailyTimeFrac, &lit);
    const float r = out->r;
    const float g = out->g;
    const float b = out->b;
    out->r = r + lit.r * k;
    out->g = g + lit.g * k;
    out->b = b + lit.b * k;
  }
}
DETIP_NATIVE(sub_822A12B8, weatherComponentsSingleCloudsGetAverageCloudColour);

// meGetTargetPitch(yaw): a random pitch for a cloud at yaw, from its facing value f = 0.15 * max(1 - |yaw - pi|, 0)
// + 0.35 up to 1.1, nearer f the more often (1 - sqrt of a random number).
float meGetTargetPitch(float yaw) {
  const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
  const float facing = 1.0f - std::fabs(yaw - ml::kPi);
  const float spread = std::sqrt(random - 1.0f);
  const float front = std::max(facing, 0.0f);
  const float low = front * kPitchFromFacing + kPitchMin;
  return low + (1.0f - spread) * (kPitchMax - low);
}
DETIP_NATIVE(sub_822A1378, meGetTargetPitch);

}  // namespace detip::native::weather
