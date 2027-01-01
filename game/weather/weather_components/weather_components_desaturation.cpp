// weather_components_desaturation, native: the scene's desaturation and darkness tint (type 7), from hourly tables for
// a clear and for a rainy sky, blended by how overcast the weather is.

#include <algorithm>

#include "game/weather/weather_support.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

constexpr float kGainScale = 5.0f;  // 0x820E6E90

// The six tables in the definition's aid order: a clear sky's gain colours, desaturation scalars and gain scalars, then
// the same for rain.
HourlyTable* Table(desaturationInstance_s* desaturation, uint32_t index) {
  HourlyTable* const tables[6] = {&desaturation->gainColours, &desaturation->scalars, &desaturation->gainScalars, &desaturation->gainColoursRain, &desaturation->scalarsRain, &desaturation->gainScalarsRain};
  return tables[index];
}

}  // namespace

// desaturation_GetFunctions(): the desaturation component's function table (0x82BDB074).
weatherComponentFunctions_s* desaturation_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({desaturation_SizeOf, meDesaturationConstructor, meDesaturationDestructor, meDesaturationReInitialise, meDesaturationTick, nullptr, nullptr, meDesaturateForceToCurrent});
  return table;
}
DETIP_NATIVE(sub_8229C820, desaturation_GetFunctions);

// desaturation_SizeOf(): the bytes of a desaturationInstance_s.
uint32_t desaturation_SizeOf() {
  return sizeof(desaturationInstance_s);
}
DETIP_NATIVE(sub_8229C830, desaturation_SizeOf);

// meDesaturationConstructor(instance, definition, weather, listHead): the base linked in and the tables loaded. Returns 1
// on failure.
int32_t meDesaturationConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, desaturation_GetFunctions(), weather, listHead, [&] { return meDesaturationReInitialise(instance, definition); });
}
DETIP_NATIVE(sub_8229C838, meDesaturationConstructor);

// meDesaturationReInitialise(instance, definition): the six hourly tables loaded from the definition's six aids. Returns
// 1 without an instance or a definition.
int32_t meDesaturationReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  desaturationInstance_s* desaturation = As<desaturationInstance_s>(instance);
  const desaturationDefinition_s* source = DefinitionAs<desaturationDefinition_s>(definition);
  const char* const textures[6] = {source->clearSky.colourTex, source->clearSky.desaturateScalarTex, source->clearSky.gainScalarTex, source->cloudySky.colourTex, source->cloudySky.desaturateScalarTex, source->cloudySky.gainScalarTex};
  for (uint32_t i = 0; i < 6; ++i) {
    weatherExtractLightColours(textures[i], Table(desaturation, i), nullptr);
  }
  return 0;
}
DETIP_NATIVE(sub_8229C8A8, meDesaturationReInitialise);

// meDesaturationTick(instance): the darkness tint for now. The clear sky's tables count by 1 - (cloud + rain)^2 (none
// once that goes negative), the rainy sky's by the rest; the tint is the gain colour, the desaturation the scalar and
// the gain five times the gain scalar, each by red.
void meDesaturationTick(weatherComponentBaseInstance_s* instance) {
  desaturationInstance_s* desaturation = As<desaturationInstance_s>(instance);
  const weatherObject_s* weather = instance->parent;
  const float t = weather->dailyTimeFrac;
  const float cloud = weather->cloudCover.value;
  const float rain = instance->parent->precipitationLevel.value;
  const float overcast = rain + cloud;
  const float clearLeft = 1.0f - overcast * overcast;

  mlFloatColour_s gainColour;
  mlFloatColour_s scalar;
  mlFloatColour_s gainScalar;
  mlFloatColour_s gainColourRain;
  mlFloatColour_s scalarRain;
  mlFloatColour_s gainScalarRain;
  LerpHour(desaturation->gainColours, t, &gainColour);
  LerpHour(desaturation->scalars, t, &scalar);
  LerpHour(desaturation->gainScalars, t, &gainScalar);
  LerpHour(desaturation->gainColoursRain, t, &gainColourRain);
  LerpHour(desaturation->scalarsRain, t, &scalarRain);
  LerpHour(desaturation->gainScalarsRain, t, &gainScalarRain);

  const float clear = std::max(0.0f, clearLeft);
  const float rainy = 1.0f - clear;
  const float r = rainy * gainColourRain.r + gainColour.r * clear;
  const float g = rainy * gainColourRain.g + gainColour.g * clear;
  const float b = rainy * gainColourRain.b + gainColour.b * clear;
  const float desaturationScalar = rainy * scalarRain.r + scalar.r * clear;
  const float gain = (rainy * gainScalarRain.r + gainScalar.r * clear) * kGainScale;
  post::postSetDarknessTint(r, g, b, desaturationScalar, gain, 0);
}
DETIP_NATIVE(sub_8229C958, meDesaturationTick);

// meDesaturateForceToCurrent(instance): the tint set for now at once, which is just a tick.
void meDesaturateForceToCurrent(weatherComponentBaseInstance_s* instance) {
  meDesaturationTick(instance);
}
DETIP_NATIVE(sub_8229CB10, meDesaturateForceToCurrent);

}  // namespace detip::native::weather
