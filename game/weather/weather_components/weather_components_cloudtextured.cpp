// weather_components_cloudtextured, native: the cloud dome (type 11), a textured mesh over the camera; and the getter
// of the unused type 5.

#include "game/weather/weather_support.h"
#include "core/native.h"

namespace detip::native::weather {

// overcastCloud_GetFunctions(): the function table of type 5 (name proposed: the beta has an overcastCloudInstance).
// The guest's is zeroed memory (0x83DBD52C), so weatherNewComponent never creates one; natively a cleared table.
weatherComponentFunctions_s* overcastCloud_GetFunctions() {
  static weatherComponentFunctions_s* const table = New<weatherComponentFunctions_s>();
  return table;
}
DETIP_NATIVE(sub_8229C2B8, overcastCloud_GetFunctions);

// cloudTextured_GetFunctions(): the cloud dome's function table (0x82BDB094). It shares the horizon band's destructor.
weatherComponentFunctions_s* cloudTextured_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({cloudTextured_SizeOf, meCloudTexturedConstructor, meCloudTexturedDestructor, meCloudTexturedReInitialise, NothingToDo, weatherComponentsCloudTextured_Render, nullptr, nullptr});
  return table;
}
DETIP_NATIVE(sub_8229C2C8, cloudTextured_GetFunctions);

// cloudTextured_SizeOf(): the bytes of a cloudTexturedInstance (name proposed, from its table slot).
uint32_t cloudTextured_SizeOf() {
  return sizeof(cloudTexturedInstance);
}
DETIP_NATIVE(sub_8229C2D8, cloudTextured_SizeOf);

// meCloudTexturedConstructor(instance, definition, weather, listHead): the base linked in, the dome's mesh built and its
// texture opened. Returns 1 on failure.
int32_t meCloudTexturedConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, cloudTextured_GetFunctions(), weather, listHead, [&] {
    weatherComponentsCloudTextured_meGenerateMeshVertices(As<cloudTexturedInstance>(instance), DefinitionAs<cloudTexturedDefinition_s>(definition));
    return meCloudTexturedReInitialise(instance, definition);
  });
}
DETIP_NATIVE(sub_8229C2E0, meCloudTexturedConstructor);

// meCloudTexturedReInitialise(instance, definition): the dome's texture opened from the definition's aid. Returns 1
// without an instance or a definition.
int32_t meCloudTexturedReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  As<cloudTexturedInstance>(instance)->texture = OpenTexture(DefinitionAs<cloudTexturedDefinition_s>(definition)->textureAid);
  return 0;
}
DETIP_NATIVE(sub_8229C360, meCloudTexturedReInitialise);

}  // namespace detip::native::weather
