// weather_components_fog, native: the scene's fog colour (type 8), from an hourly table for a clear and one for a cloudy
// sky.

#include "game/weather/weather_support.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

// The scene's fog colour as the tick writes it: alpha, red, green, blue, then a word it sets to one.
enum SceneFog : uint32_t { kFogAlpha = 0, kFogRed = 1, kFogGreen = 2, kFogBlue = 3, kFogOne = 4 };

}  // namespace

// fog_GetFunctions(): the fog component's function table (0x82BDB054). Linked between the desaturation functions, it
// belongs to this file.
weatherComponentFunctions_s* fog_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({fog_SizeOf, meFogConstructor, meDesaturationDestructor, meFogReInitialise, meFogTick, nullptr, nullptr, nullptr});
  return table;
}
DETIP_NATIVE(sub_8229CB18, fog_GetFunctions);

// fog_SizeOf(): the bytes of a fogInstance_s.
uint32_t fog_SizeOf() {
  return sizeof(fogInstance_s);
}
DETIP_NATIVE(sub_8229CB28, fog_SizeOf);

// meFogConstructor(instance, definition, weather, listHead): the base linked in and the tables loaded. Returns 1 on
// failure.
int32_t meFogConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, fog_GetFunctions(), weather, listHead, [&] { return meFogReInitialise(instance, definition); });
}
DETIP_NATIVE(sub_8229CB30, meFogConstructor);

// meFogReInitialise(instance, definition): both tables loaded from the definition's fog texture (row 0 clear, row 1
// cloudy). Returns 1 without an instance or a definition.
int32_t meFogReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  fogInstance_s* fog = As<fogInstance_s>(instance);
  weatherExtractLightColours(DefinitionAs<fogDefinition_s>(definition)->fogTex, &fog->fogColours, &fog->fogCloudyColours);
  return 0;
}
DETIP_NATIVE(sub_8229CBA0, meFogReInitialise);

// meFogTick(instance): the scene's fog colour for now, the clear colour lerped towards the cloudy one by the
// cloud cover.
void meFogTick(weatherComponentBaseInstance_s* instance) {
  const fogInstance_s* fog = As<fogInstance_s>(instance);
  const weatherObject_s* weather = instance->parent;
  const float t = weather->dailyTimeFrac;
  app::appScene_s* scene = weather->scene;

  mlFloatColour_s clear;
  mlFloatColour_s cloudy;
  LerpHour(fog->fogColours, t, &clear);
  LerpHour(fog->fogCloudyColours, t, &cloudy);

  const float cloud = instance->parent->cloudCover.value;
  const float dr = cloudy.r - clear.r;
  const float dg = cloudy.g - clear.g;
  const float db = cloudy.b - clear.b;
  const float da = cloudy.a - clear.a;
  float* sceneFog = app::appSceneGetFogColour(scene);
  sceneFog[kFogOne] = 1.0f;
  sceneFog[kFogRed] = clear.r + dr * cloud;
  sceneFog[kFogGreen] = clear.g + dg * cloud;
  sceneFog[kFogBlue] = clear.b + db * cloud;
  sceneFog[kFogAlpha] = clear.a + da * cloud;
}
DETIP_NATIVE(sub_8229CBF8, meFogTick);

}  // namespace detip::native::weather
