// weather_components_precipitation, native: rain (type 6). Streaks fill a box that moves round the camera; the tick
// scrolls the box with the fall speed and the wind, and spawns drops on the camera lens and ripples on the ground as the
// rain grows heavier. The getter of the unused type 13 sits here too.

#include <bit>

#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/cam/cam.h"
#include "game/weather/weather_support.h"
#include "ml/ml_scalar.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

constexpr float kSecondsPerFrame = std::bit_cast<float>(0x3C888889u);  // 1 / 60, 0x82161294
constexpr float kSplashLookMin = -0.5f;                                 // 0x82161118
constexpr float kSplashLookMax = std::bit_cast<float>(0x3F4CCCCDu);    // 0.8, 0x8204CCD0
constexpr float kSplashScaleMax = 2.5f;                                 // 0x820E75DC

// A coordinate of the box offset wrapped into 0..1, a whole box at a time.
void WrapUnit(float& value, float current) {
  if (!(current < 1.0f)) {
    do {
      value -= 1.0f;
    } while (value >= 1.0f);
  }
  if (!(value >= 0.0f)) {
    do {
      value += 1.0f;
    } while (value < 0.0f);
  }
}

}  // namespace

// weatherStubComponent_GetFunctions(): the function table of type 13 (0x82BDAFB4; name proposed). Its constructor and
// re-initialise return 1, so weatherNewComponent never keeps one, and its other functions do nothing.
weatherComponentFunctions_s* weatherStubComponent_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({weatherStubComponent_SizeOf, RefuseToConstruct, NothingToDo, RefuseToReInitialise, NothingToDo, NothingToDraw, nullptr, nullptr});
  return table;
}
DETIP_NATIVE(sub_8229F078, weatherStubComponent_GetFunctions);

// weatherStubComponent_SizeOf(): the bytes of type 13's instance, the beta's overcastCloudInstance (never made: the
// type refuses to construct).
uint32_t weatherStubComponent_SizeOf() {
  return sizeof(overcastCloudInstance);
}
DETIP_NATIVE(sub_8229F088, weatherStubComponent_SizeOf);

// precipitation_GetFunctions(): the rain's function table (0x82BDAF94).
weatherComponentFunctions_s* precipitation_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({precipitation_SizeOf, precipitation_Constructor, precipitation_Destructor, precipitation_ReInitialise, precipitation_Tick, precipitation_Render, nullptr, precipitation_ForceToCurrent});
  return table;
}
DETIP_NATIVE(sub_8229F090, precipitation_GetFunctions);

// precipitation_SizeOf(): the bytes of a precipitationInstance_s.
uint32_t precipitation_SizeOf() {
  return sizeof(precipitationInstance_s);
}
DETIP_NATIVE(sub_8229F0A0, precipitation_SizeOf);

// precipitation_Constructor(instance, definition, weather, listHead): the base linked in, the texture opened, no
// particles yet, the intensity taken from the weather's rain and the box offset centred, then the settings loaded.
// Returns 1 on failure.
int32_t precipitation_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, precipitation_GetFunctions(), weather, listHead, [&] {
    precipitationInstance_s* rain = As<precipitationInstance_s>(instance);
    db::dbTexture_s* texture = OpenTexture(DefinitionAs<precipitationDefinition_s>(definition)->textureAssetId);
    const float intensity = weather->precipitationLevel.value;
    rain->texture = texture;
    rain->numberOfParticles = 0;
    rain->vertices = nullptr;
    rain->intensity = intensity;
    rain->offsetInBox = {0.5f, 0.5f, 0.5f, 1.0f};
    return precipitation_ReInitialise(instance, definition);
  });
}
DETIP_NATIVE(sub_8229F0A8, precipitation_Constructor);

// precipitation_Destructor(instance): the instance unlinked, the texture closed and the particles released.
void precipitation_Destructor(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  base_Destructor(instance);
  precipitationInstance_s* rain = As<precipitationInstance_s>(instance);
  if (rain->texture != nullptr) {
    asset::assetManCloseData(rain->texture);
    rain->texture = nullptr;
  }
  if (rain->vertices != nullptr) {
    gpu::D3DResource_Release(rain->vertices);
    rain->vertices = nullptr;
  }
}
DETIP_NATIVE(sub_8229F160, precipitation_Destructor);

// precipitation_ReInitialise(instance, definition): the particles rebuilt when their number changed, then the box (its
// base and its size), the fall speeds, the streak width, the effect aids and frequencies copied; no splashes or ripples
// owed. Returns 1 without an instance or a definition.
int32_t precipitation_ReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  precipitationInstance_s* rain = As<precipitationInstance_s>(instance);
  const precipitationDefinition_s* source = DefinitionAs<precipitationDefinition_s>(definition);
  if (source->numberOfParticles != rain->numberOfParticles) {
    if (rain->vertices != nullptr) {
      gpu::D3DResource_Release(rain->vertices);
      rain->vertices = nullptr;
    }
    precipitation_CreateParticles(rain, source);
  }
  rain->aabbBase = {source->boxMinBounds.x, source->boxMinBounds.y, source->boxMinBounds.z, 1.0f};
  rain->aabbScale.x = source->boxMaxBounds.x - source->boxMinBounds.x;
  rain->aabbScale.y = source->boxMaxBounds.y - source->boxMinBounds.y;
  rain->aabbScale.z = source->boxMaxBounds.z - source->boxMinBounds.z;
  rain->aabbScale.w = 1.0f;
  rain->fallVelocityMin = source->fallVelocityMin;
  rain->fallVelocityMax = source->fallVelocityMax;
  rain->dropletWidth = source->dropletWidth;
  CopyAssetId(rain->spotPertAid, source->spotPertAid);
  CopyAssetId(rain->spotHlAid, source->spotHlAid);
  CopyAssetId(rain->rippleAid, source->rippleAid);
  rain->camSpotFrequency = source->camSpotFrequency;
  rain->rippleFrequency = source->rippleFrequency;
  rain->rippleSizeLand = source->rippleSizeLand;
  rain->rippleSizeWater = source->rippleSizeWater;
  rain->cameraSpotCount = 0.0f;
  rain->rippleCount = 0.0f;
  return 0;
}
DETIP_NATIVE(sub_8229F1D0, precipitation_ReInitialise);

// precipitation_Tick(instance): nothing while the scene is paused or its time stands still. The intensity follows the
// weather's rendered rain, and the box offset moves by a frame's fall and wind (in box sizes, wrapped into 0..1), which
// is kept as the last frame's movement. In rain, lens splashes come faster the more the camera looks down (mlMap of its
// direction from -0.5..0.8 to 0..2.5), each costing 0.5 to 1.5 of the owed count, and ripples one each.
void precipitation_Tick(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  precipitationInstance_s* rain = As<precipitationInstance_s>(instance);
  const weatherObject_s* weather = instance->parent;
  app::appScene_s* scene = weather->scene;
  if (app::appSceneGetPauseSecs(scene) > 0.0f) {
    return;
  }
  const float dt = app::appSceneGetTickSecs(scene) * app::appGetTimeScale();
  if (!(dt > 0.0f)) {
    return;
  }
  rain->intensity = weather->precipitationRenderLevel.value;

  ml::mlVec camera;
  drawcommon::drawCommonGetPrevCamPos(&camera);
  const float windSpeed = weatherGetWindSpeed(weather, &camera);
  const ml::mlVec& wind = instance->parent->windVector;
  const float fallY = rain->fallVelocityMax + wind.y * windSpeed;
  const float windX = wind.x * windSpeed;
  const float moveX = windX * kSecondsPerFrame;
  const float moveY = fallY * kSecondsPerFrame;
  // Frame rate fix: the original moves the box by the same amount every frame, whatever its length, so above 30 fps the
  // rain fell faster; moved by the frame's length in console frames here. movementLastFrame stays the movement of a whole
  // console frame, as the streaks are drawn as long as it is.
  const float frames = frame_rate::ConsoleFrames(frame_rate::FrameSeconds());
  const float offsetX = rain->offsetInBox.x - moveX * frames / rain->aabbScale.x;
  rain->offsetInBox.x = offsetX;
  const float offsetY = rain->offsetInBox.y - moveY * frames / rain->aabbScale.y;
  rain->offsetInBox.y = offsetY;
  const float windZ = wind.z * windSpeed;
  const float moveZ = windZ * kSecondsPerFrame;
  const float offsetZ = rain->offsetInBox.z - moveZ * frames / rain->aabbScale.z;
  rain->offsetInBox.z = offsetZ;
  WrapUnit(rain->offsetInBox.x, offsetX);
  WrapUnit(rain->offsetInBox.y, offsetY);
  WrapUnit(rain->offsetInBox.z, offsetZ);
  const float intensity = rain->intensity;
  rain->movementLastFrame = {moveX, moveY, moveZ, 1.0f};
  if (!(intensity > 0.0f)) {
    return;
  }

  const float lookDown = cam::camMainGetWorkspace()->dirVec.y;
  const float splashScale = ml::mlMap(lookDown, kSplashLookMin, kSplashLookMax, 0.0f, kSplashScaleMax);
  const float splashRate = splashScale * rain->camSpotFrequency;
  const float spots = rain->cameraSpotCount;
  const float rippleRate = rain->rippleFrequency * intensity;
  const float ripples = rain->rippleCount;
  const float spotStep = splashRate * intensity;
  rain->rippleCount = ripples + rippleRate * dt;
  rain->cameraSpotCount = spots + spotStep * dt;
  while (rain->cameraSpotCount > 1.0f) {
    scene::sceneEffectCreateCameraSplash(scene, rain->spotPertAid, rain->spotHlAid);
    const float random = ml::mlRndInstStepOneToTwo(ml::mlRndGetGlobalPtr());
    rain->cameraSpotCount -= (random - 1.0f) + 0.5f;
  }
  while (rain->rippleCount > 1.0f) {
    scene::scenePinataEffectCreateRipple(scene, nullptr, rain->rippleAid, rain->rippleSizeLand, rain->rippleSizeWater);
    rain->rippleCount -= 1.0f;
  }
}
DETIP_NATIVE(sub_8229F330, precipitation_Tick);

// precipitation_ForceToCurrent(instance): the rain brought to now, which is just a tick (the original branches to it).
void precipitation_ForceToCurrent(weatherComponentBaseInstance_s* instance) {
  precipitation_Tick(instance);
}
DETIP_NATIVE(sub_8229F660, precipitation_ForceToCurrent);

}  // namespace detip::native::weather
