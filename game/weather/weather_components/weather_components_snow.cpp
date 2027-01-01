// weather_components_snow, native: snow (type 16), flakes filling a box round the camera like the rain, falling slower
// and blown further by the wind. The beta has no snow; this file is named for the component, as the beta names the
// others. Its functions sit between the sky and the star field.

#include <bit>

#include "game/app/app_frame_rate.h"
#include "game/asset/asset.h"
#include "game/weather/weather_support.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

constexpr float kWindShare = std::bit_cast<float>(0x3E99999Au);        // 0.3, 0x8210AA10
constexpr float kSecondsPerFrame = std::bit_cast<float>(0x3C888889u);  // 1 / 60, 0x82161294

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

// snow_GetFunctions(): the snow's function table (0x82BDAF14).
weatherComponentFunctions_s* snow_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({snow_SizeOf, weatherSnowCreate, weatherSnowDestroy, weatherSnowLoad, weatherSnowTick, snow_Render, nullptr, snow_ForceToCurrent});
  return table;
}
DETIP_NATIVE(sub_822A2460, snow_GetFunctions);

// snow_SizeOf(): the bytes of a snowInstance_s.
uint32_t snow_SizeOf() {
  return sizeof(snowInstance_s);
}
DETIP_NATIVE(sub_822A2470, snow_SizeOf);

// weatherSnowCreate(instance, definition, weather, listHead): the base linked in, the texture opened, no flakes yet, the
// intensity taken from the weather's snow and the box offset centred, then the settings loaded. Returns 1 on failure.
int32_t weatherSnowCreate(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, snow_GetFunctions(), weather, listHead, [&] {
    snowInstance_s* snow = As<snowInstance_s>(instance);
    db::dbTexture_s* texture = OpenTexture(DefinitionAs<snowDefinition_s>(definition)->textureAssetId);
    const float intensity = weather->snowLevel.value;
    snow->texture = texture;
    snow->numberOfParticles = 0;
    snow->vertices = nullptr;
    snow->intensity = intensity;
    snow->frameCounter = 0;
    snow->offsetInBox = {0.5f, 0.5f, 0.5f, 1.0f};
    return weatherSnowLoad(instance, definition);
  });
}
DETIP_NATIVE(sub_822A2478, weatherSnowCreate);

// weatherSnowDestroy(instance): the instance unlinked, the texture closed and the flakes released.
void weatherSnowDestroy(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  base_Destructor(instance);
  snowInstance_s* snow = As<snowInstance_s>(instance);
  if (snow->texture != nullptr) {
    asset::assetManCloseData(snow->texture);
    snow->texture = nullptr;
  }
  if (snow->vertices != nullptr) {
    gpu::D3DResource_Release(snow->vertices);
    snow->vertices = nullptr;
  }
}
DETIP_NATIVE(sub_822A2538, weatherSnowDestroy);

// weatherSnowLoad(instance, definition): the flakes rebuilt when their number changed, then the box (its base and size),
// the fall speed and the flake settings copied. Returns 1 without an instance or a definition.
int32_t weatherSnowLoad(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  snowInstance_s* snow = As<snowInstance_s>(instance);
  const snowDefinition_s* source = DefinitionAs<snowDefinition_s>(definition);
  if (source->numberOfParticles != snow->numberOfParticles) {
    if (snow->vertices != nullptr) {
      gpu::D3DResource_Release(snow->vertices);
      snow->vertices = nullptr;
    }
    weatherSnowBuildVB(snow, source);
  }
  snow->aabbBase = {source->boxMinBounds.x, source->boxMinBounds.y, source->boxMinBounds.z, 1.0f};
  snow->aabbScale.x = source->boxMaxBounds.x - source->boxMinBounds.x;
  snow->aabbScale.y = source->boxMaxBounds.y - source->boxMinBounds.y;
  snow->aabbScale.z = source->boxMaxBounds.z - source->boxMinBounds.z;
  snow->aabbScale.w = 1.0f;
  snow->fallVelocity = source->fallVelocity;
  for (int i = 0; i < 6; ++i) {
    snow->settings[i] = source->settings[i];
  }
  return 0;
}
DETIP_NATIVE(sub_822A25A8, weatherSnowLoad);

// weatherSnowTick(instance): nothing without the flakes. The intensity follows the weather's rendered snow, and the box
// offset moves by a frame's fall and 0.3 of the wind (in box sizes, wrapped into 0..1), which is kept as the last
// frame's movement; the frame counter counts the console's frames.
void weatherSnowTick(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  snowInstance_s* snow = As<snowInstance_s>(instance);
  if (snow->vertices == nullptr) {
    return;
  }
  const weatherObject_s* weather = instance->parent;
  snow->intensity = weather->snowRenderLevel.value;
  const float windSpeed = weather->windSpeed.value;
  const ml::mlVec& wind = weather->windVector;
  const float blow = windSpeed * kWindShare;
  const float fallY = snow->fallVelocity + wind.y * blow;
  const float windX = wind.x * blow;
  const float moveX = windX * kSecondsPerFrame;
  const float moveY = fallY * kSecondsPerFrame;
  // Frame rate fix: the original moves the box by the same amount every frame, whatever its length, so above 30 fps the
  // snow fell and swayed faster; moved by the frame's length in console frames here.
  const float frames = frame_rate::ConsoleFrames(frame_rate::FrameSeconds());
  const float offsetX = snow->offsetInBox.x - moveX * frames / snow->aabbScale.x;
  snow->offsetInBox.x = offsetX;
  const float offsetY = snow->offsetInBox.y - moveY * frames / snow->aabbScale.y;
  snow->offsetInBox.y = offsetY;
  const float windZ = wind.z * blow;
  const float moveZ = windZ * kSecondsPerFrame;
  const float offsetZ = snow->offsetInBox.z - moveZ * frames / snow->aabbScale.z;
  snow->offsetInBox.z = offsetZ;
  WrapUnit(snow->offsetInBox.x, offsetX);
  WrapUnit(snow->offsetInBox.y, offsetY);
  WrapUnit(snow->offsetInBox.z, offsetZ);
  snow->movementLastFrame = {moveX, moveY, moveZ, 1.0f};
  if (frame_rate::ConsoleFrameDue()) {
    ++snow->frameCounter;
  }
}
DETIP_NATIVE(sub_822A26C0, weatherSnowTick);

// snow_ForceToCurrent(instance): the snow brought to now, which is just a tick (the original branches to it).
void snow_ForceToCurrent(weatherComponentBaseInstance_s* instance) {
  weatherSnowTick(instance);
}
DETIP_NATIVE(sub_822A2F20, snow_ForceToCurrent);

}  // namespace detip::native::weather
