// weather_components_horizoncloud, native: the horizon band (type 12), a cloud cylinder round the camera whose alpha
// follows the cloud cover and whose colour comes from hourly ambient and directional tables.

#include <algorithm>
#include <bit>

#include "game/asset/asset.h"
#include "game/weather/weather_support.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

constexpr float kCoverThreshold = std::bit_cast<float>(0x3DCCCCCDu);  // 0.1, 0x8215C720; also the fade per second
constexpr float kCoverScale = 2.5f;                                    // 0x820E75DC
constexpr float kAlphaRange = 0.75f;                                   // 0x8212BF74
constexpr float kMinAlpha = 0.25f;                                     // 0x8212F904

}  // namespace

// horizonCloud_GetFunctions(): the horizon band's function table (0x82BDB014).
weatherComponentFunctions_s* horizonCloud_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({horizonCloud_SizeOf, meHorizonCloudConstructor, meCloudTexturedDestructor, meHorizonCloudReInitialise, meHorizonCloudTick, weatherComponentsHorizonCloud_Render, nullptr, meHorizonCloudForceToCurrent});
  return table;
}
DETIP_NATIVE(sub_8229D150, horizonCloud_GetFunctions);

// horizonCloud_SizeOf(): the bytes of a horizonCloudInstance.
uint32_t horizonCloud_SizeOf() {
  return sizeof(horizonCloudInstance);
}
DETIP_NATIVE(sub_8229D160, horizonCloud_SizeOf);

// meHorizonCloudConstructor(instance, definition, weather, listHead): the base linked in, the band's mesh built and its
// texture and tables loaded. Returns 1 on failure.
int32_t meHorizonCloudConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, horizonCloud_GetFunctions(), weather, listHead, [&] {
    weatherComponentsHorizonCloud_meGenerateMeshVertices(As<horizonCloudInstance>(instance), DefinitionAs<horizonCloudDefinition_s>(definition));
    return meHorizonCloudReInitialise(instance, definition);
  });
}
DETIP_NATIVE(sub_8229D168, meHorizonCloudConstructor);

// meCloudTexturedDestructor(instance): the instance unlinked, its texture closed and its mesh released. The cloud dome
// and the horizon band share it (both keep the texture and the mesh first).
void meCloudTexturedDestructor(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  base_Destructor(instance);
  horizonCloudInstance* band = As<horizonCloudInstance>(instance);
  asset::assetManCloseData(band->texture);
  gpu::D3DVertexBuffer* vertices = band->meshVertices;
  band->texture = nullptr;
  gpu::D3DResource_Release(vertices);
}
DETIP_NATIVE(sub_8229D1E8, meCloudTexturedDestructor);

// meHorizonCloudReInitialise(instance, definition): the texture opened, the alpha set to a half and the hourly tables
// loaded from the lighting texture. Returns 1 without an instance or a definition.
int32_t meHorizonCloudReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  horizonCloudInstance* band = As<horizonCloudInstance>(instance);
  const horizonCloudDefinition_s* source = DefinitionAs<horizonCloudDefinition_s>(definition);
  band->texture = OpenTexture(source->textureAid);
  band->alpha = 0.5f;
  weatherExtractLightColours(source->lightingAid, &band->ambientColours, &band->directionalColours);
  return 0;
}
DETIP_NATIVE(sub_8229D238, meHorizonCloudReInitialise);

// meHorizonCloudTick(instance): the alpha moved towards its target, at most a tenth per scaled second. The target is
// 0.25 + 0.75 * 2.5 * (cover - 0.1), clamped to 0.25..1.
void meHorizonCloudTick(weatherComponentBaseInstance_s* instance) {
  horizonCloudInstance* band = As<horizonCloudInstance>(instance);
  const weatherObject_s* weather = instance->parent;
  const float dt = SceneDeltaSeconds(weather->scene);
  const float cover = weather->cloudCover.value;
  const float wanted = (cover - kCoverThreshold) * kCoverScale * kAlphaRange + kMinAlpha;
  float target;
  if (wanted > 1.0f) {
    target = 1.0f;
  } else if (wanted < kMinAlpha) {
    target = kMinAlpha;
  } else {
    target = wanted;
  }
  const float step = dt * kCoverThreshold;
  const float alpha = band->alpha;
  const float change = target - alpha;
  band->targetAlpha = target;
  const float down = -step;
  const float atMost = std::min(std::max(down, change), step);
  band->alpha = atMost + alpha;
}
DETIP_NATIVE(sub_8229D2B0, meHorizonCloudTick);

// meHorizonCloudForceToCurrent(instance): a tick, then the alpha jumps to its target.
void meHorizonCloudForceToCurrent(weatherComponentBaseInstance_s* instance) {
  meHorizonCloudTick(instance);
  horizonCloudInstance* band = As<horizonCloudInstance>(instance);
  band->alpha = band->targetAlpha;
}
DETIP_NATIVE(sub_8229D378, meHorizonCloudForceToCurrent);

// weatherHorizonGetColour(band, out, k): the band's ambient colour for now, plus k times its directional colour (rgb
// only) when k is above 0.
void weatherHorizonGetColour(const horizonCloudInstance* band, mlFloatColour_s* out, float k) {
  LerpHour(band->ambientColours, band->base.parent->dailyTimeFrac, out);
  if (k > 0.0f) {
    mlFloatColour_s lit;
    LerpHour(band->directionalColours, band->base.parent->dailyTimeFrac, &lit);
    const float r = out->r;
    const float g = out->g;
    const float b = out->b;
    out->r = r + lit.r * k;
    out->g = g + lit.g * k;
    out->b = b + lit.b * k;
  }
}
DETIP_NATIVE(sub_8229DA38, weatherHorizonGetColour);

}  // namespace detip::native::weather
