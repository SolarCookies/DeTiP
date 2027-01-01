// weather_components_stars, native: the star field (type 2), points that fade out in the morning and back in at night.

#include <bit>

#include "game/weather/weather_support.h"
#include "core/native.h"

namespace detip::native::weather {

namespace {

constexpr float kDaysPerHour = std::bit_cast<float>(0x3D2AAAABu);  // 1 / 24, 0x821612BC

}  // namespace

// stars_GetFunctions(): the star field's function table (0x82BDAEF4).
weatherComponentFunctions_s* stars_GetFunctions() {
  static weatherComponentFunctions_s* const table = NewFunctionTable({stars_SizeOf, stars_Constructor, stars_Destructor, stars_ReInitialise, NothingToDo, stars_Render, nullptr, nullptr});
  return table;
}
DETIP_NATIVE(sub_822A3108, stars_GetFunctions);

// stars_SizeOf(): the bytes of a starsInstance_s.
uint32_t stars_SizeOf() {
  return sizeof(starsInstance_s);
}
DETIP_NATIVE(sub_822A3118, stars_SizeOf);

// stars_Constructor(instance, definition, weather, listHead): the base linked in, no stars yet, then the settings
// loaded. Returns 1 on failure.
int32_t stars_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead) {
  return ConstructComponent(instance, definition, stars_GetFunctions(), weather, listHead, [&] {
    starsInstance_s* stars = As<starsInstance_s>(instance);
    stars->numberOfStars = 0;
    stars->vertices = nullptr;
    return stars_ReInitialise(instance, definition);
  });
}
DETIP_NATIVE(sub_822A3120, stars_Constructor);

// stars_Destructor(instance): the instance unlinked and its vertices released.
void stars_Destructor(weatherComponentBaseInstance_s* instance) {
  if (instance == nullptr) {
    return;
  }
  base_Destructor(instance);
  starsInstance_s* stars = As<starsInstance_s>(instance);
  if (stars->vertices != nullptr) {
    gpu::D3DResource_Release(stars->vertices);
    stars->vertices = nullptr;
  }
}
DETIP_NATIVE(sub_822A3198, stars_Destructor);

// stars_ReInitialise(instance, definition): the stars rebuilt when their number changed, and the four fade hours copied
// as days. Returns 1 without an instance or a definition.
int32_t stars_ReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition) {
  if (instance == nullptr || definition == nullptr) {
    return 1;
  }
  starsInstance_s* stars = As<starsInstance_s>(instance);
  const starsDefinition_s* source = DefinitionAs<starsDefinition_s>(definition);
  if (source->numberOfStars != stars->numberOfStars) {
    if (stars->vertices != nullptr) {
      gpu::D3DResource_Release(stars->vertices);
      stars->vertices = nullptr;
    }
    stars_CreateVertices(stars, source);
  }
  stars->onAM = source->onAM * kDaysPerHour;
  stars->offAM = source->offAM * kDaysPerHour;
  stars->offPM = source->offPM * kDaysPerHour;
  stars->onPM = source->onPM * kDaysPerHour;
  return 0;
}
DETIP_NATIVE(sub_822A31E8, stars_ReInitialise);

}  // namespace detip::native::weather
