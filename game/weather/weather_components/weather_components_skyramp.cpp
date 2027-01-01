// weather_components_skyramp, native: the sky (type 0), a ring of vertices coloured from a ramp texture's hourly tables.

#include "game/asset/asset.h"
#include "game/weather/weather_support.h"
#include "core/native.h"

namespace detip::native::weather {

// skyGlow_Destructor(instance): the instance unlinked, the texture closed and the vertices released. The sky and the
// sky glow share it (both keep the texture and the vertices first).
void skyGlow_Destructor(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  base_Destructor(instance);
  skyRampInstance_s* sky = As<skyRampInstance_s>(instance);
  if (sky->texture != nullptr) {
    asset::assetManCloseData(sky->texture);
    sky->texture = nullptr;
  }
  if (sky->vertices != nullptr) {
    gpu::D3DResource_Release(sky->vertices);
    sky->vertices = nullptr;
  }
}
DETIP_NATIVE(sub_822A14E8, skyGlow_Destructor);

// skyRamp_GetFunctions(): the sky's function table (0x82BDAF34).
weatherComponentFunctions_s* skyRamp_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({skyRamp_SizeOf, skyRamp_Constructor, skyGlow_Destructor, skyRamp_ReInitialise, NothingToDo, skyRamp_Render, nullptr, nullptr});
  return table;
}
DETIP_NATIVE(sub_822A1A88, skyRamp_GetFunctions);

// skyRamp_SizeOf(): the bytes of a skyRampInstance_s.
uint32_t skyRamp_SizeOf() {
  return sizeof(skyRampInstance_s);
}
DETIP_NATIVE(sub_822A1A98, skyRamp_SizeOf);

// skyRamp_Constructor(instance, definition, weather, listHead): the base linked in, the texture opened and no vertices
// yet, then the settings loaded. Returns 1 on failure.
int32_t skyRamp_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, skyRamp_GetFunctions(), weather, listHead, [&] {
    skyRampInstance_s* sky = As<skyRampInstance_s>(instance);
    sky->texture = OpenTexture(DefinitionAs<skyRampDefinition_s>(definition)->textureAssetId);
    sky->vertices = nullptr;
    return skyRamp_ReInitialise(instance, definition);
  });
}
DETIP_NATIVE(sub_822A1AA0, skyRamp_Constructor);

// skyRamp_ReInitialise(instance, definition): the vertices rebuilt and the ramp, high and low hourly tables loaded from
// the ramp texture. Returns 1 without an instance or a definition, or when the texture or the vertices are missing.
int32_t skyRamp_ReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (definition == nullptr || instance == nullptr) {
    return 1;
  }
  skyRampInstance_s* sky = As<skyRampInstance_s>(instance);
  const skyRampDefinition_s* source = DefinitionAs<skyRampDefinition_s>(definition);
  if (sky->vertices != nullptr) {
    gpu::D3DResource_Release(sky->vertices);
    sky->vertices = nullptr;
  }
  skyRamp_CreateVertices(sky, source);
  weatherExtractLightColours(source->textureAssetId, &sky->rampColours, nullptr);
  weatherExtractHighLowSkyColours(source->textureAssetId, &sky->highColours, &sky->lowColours);
  if (sky->texture == nullptr || sky->vertices == nullptr) {
    return 1;
  }
  return 0;
}
DETIP_NATIVE(sub_822A1B30, skyRamp_ReInitialise);

}  // namespace detip::native::weather
