// weather_components_skyglow, native: the sky glow (type 1), a coloured glow on the sky in one direction that fades in
// and out over the day.

#include <bit>

#include "game/weather/weather_support.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

constexpr float kDaysPerHour = std::bit_cast<float>(0x3D2AAAABu);  // 1 / 24, 0x821612BC

}  // namespace

// skyGlow_GetFunctions(): the sky glow's function table (0x82BDAF54). It shares the sky's destructor and draws only in
// the glow pass.
weatherComponentFunctions_s* skyGlow_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({skyGlow_SizeOf, skyGlow_Constructor, skyGlow_Destructor, skyGlow_ReInitialise, NothingToDo, nullptr, skyGlow_RenderGlow, nullptr});
  return table;
}
DETIP_NATIVE(sub_822A1440, skyGlow_GetFunctions);

// skyGlow_SizeOf(): the bytes of a skyGlowInstance_s.
uint32_t skyGlow_SizeOf() {
  return sizeof(skyGlowInstance_s);
}
DETIP_NATIVE(sub_822A1450, skyGlow_SizeOf);

// skyGlow_Constructor(instance, definition, weather, listHead): the base linked in, the texture opened and no vertices
// yet, then the settings loaded. Returns 1 on failure.
int32_t skyGlow_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, skyGlow_GetFunctions(), weather, listHead, [&] {
    skyGlowInstance_s* glow = As<skyGlowInstance_s>(instance);
    glow->texture = OpenTexture(DefinitionAs<skyGlowDefinition_s>(definition)->textureAssetId);
    glow->vertices = nullptr;
    return skyGlow_ReInitialise(instance, definition);
  });
}
DETIP_NATIVE(sub_822A1458, skyGlow_Constructor);

// skyGlow_ReInitialise(instance, definition): the vertices rebuilt and the direction, the fade times (hours to days) and
// the colour copied. Returns 1 without an instance or a definition, or when the texture or the vertices are missing.
int32_t skyGlow_ReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (definition == nullptr || instance == nullptr) {
    return 1;
  }
  skyGlowInstance_s* glow = As<skyGlowInstance_s>(instance);
  const skyGlowDefinition_s* source = DefinitionAs<skyGlowDefinition_s>(definition);
  if (glow->vertices != nullptr) {
    gpu::D3DResource_Release(glow->vertices);
    glow->vertices = nullptr;
  }
  skyGlow_CreateVertices(glow, source);
  const db::dbTexture_s* texture = glow->texture;
  glow->direction = source->direction;
  glow->fadeInTime = source->fadeInTime * kDaysPerHour;
  glow->fadeFullTime = source->fadeFullTime * kDaysPerHour;
  glow->fadeOutTime = source->fadeOutTime * kDaysPerHour;
  glow->colour = source->colour;
  if (texture == nullptr || glow->vertices == nullptr) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_822A1558, skyGlow_ReInitialise);

}  // namespace detip::native::weather
