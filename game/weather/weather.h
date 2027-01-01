#pragma once

// weather, native: the functions of the weather system that have native versions, by the source file they mirror. Each
// is marked with its guest symbol where it is defined.
//
// The functions a component type's table holds (its constructor, destructor, re-initialise, tick and force to current)
// take the instance as its base and the definition as its header, as the table calls them, and look at their own
// structures inside; the other component functions take their own instance. Each type's function table is an object in
// the native arena built on first use by its getter, as the guest's are constant data.
//
// Not native: weatherSetVertexShaderTransform and weatherCelestialDrawThunk (they only hand matrices or the instance on
// to the GPU layer's draws).

#include <cstdint>

#include "game/weather/weather_types.h"
#include "ml/ml_types.h"
#include "core/native_ptr.h"

namespace detip::native::serialise {
struct serialiseStream_s;
}  // namespace detip::native::serialise

namespace detip::native::weather {

// weather_main.cpp
void weatherConstructor(weatherObject_s* weather, app::appScene_s* scene);
void weatherDestructor(weatherObject_s* weather);
weatherComponentBaseInstance_s* weatherNewComponent(weatherObject_s* weather, const weatherComponentDefinition_s* definition);
void weatherTick(weatherObject_s* weather, float t);
void weatherSetSnowRenderLevel(weatherObject_s* weather, float level, float hours);
float weatherGetWindSpeed(const weatherObject_s* weather, const ml::mlVec* position);
sunInstance_s* weatherFindBrightestCelestial(const weatherObject_s* weather, float t);
void meGetBrightestLightComponents(const weatherObject_s* weather, float t, mlFloatColour_s* first, mlFloatColour_s* second);
int32_t weatherGetLightningFlash(const weatherObject_s* weather, float* out);
void weatherGetBrightestAmbientLightColour(const weatherObject_s* weather, mlFloatColour_s* out);
void weatherGetBrightestLightDirection(const weatherObject_s* weather, ml::mlVec* out, float t);
void weatherGetBlendedDirectionalLightColourBelowClouds(const weatherObject_s* weather, mlFloatColour_s* out);
void weatherGetBlendedLightDirection(const weatherObject_s* weather, ml::mlVec* out, float t);
void weatherGetCloudAmbientColour(const weatherObject_s* weather, float t, mlFloatColour_s* out);
void weatherSetIsBeingReflectedXZ(weatherObject_s* weather, uint32_t reflected);
void weatherSetReflectionY(weatherObject_s* weather, float y);
void weatherSetViewMatrix(weatherObject_s* weather, const ml::mlMtx44* view);
void weatherSetProjectionMatrix(weatherObject_s* weather, const ml::mlMtx44* projection);
void weatherGetSkyAmbient(const weatherObject_s* weather, mlFloatColour_s* out);
int32_t weatherMainGetAverageCloudColour(const weatherObject_s* weather, mlFloatColour_s* out, float k);
void weatherGetSunScreenPos(const weatherObject_s* weather, ml::mlVec* out);

// weather_render.cpp: the pass before the scene's copy (0x822A6D28).
void weatherDrawBeforeSceneCopy(weatherObject_s* weather);
void weatherDrawAfterSceneCopy(weatherObject_s* weather);
int32_t weatherObject_Serialise(serialise::serialiseStream_s* stream, weatherObject_s* weather);

// weather_components/weather_components_base.cpp
int32_t base_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherComponentFunctions_s* functions, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
void base_Destructor(weatherComponentBaseInstance_s* instance);

// weather_components/weather_components_cloudtextured.cpp
weatherComponentFunctions_s* overcastCloud_GetFunctions();
weatherComponentFunctions_s* cloudTextured_GetFunctions();
uint32_t cloudTextured_SizeOf();
int32_t meCloudTexturedConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
int32_t meCloudTexturedReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);

// weather_components/weather_components_desaturation.cpp
weatherComponentFunctions_s* desaturation_GetFunctions();
uint32_t desaturation_SizeOf();
int32_t meDesaturationConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
int32_t meDesaturationReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
void meDesaturationTick(weatherComponentBaseInstance_s* instance);
void meDesaturateForceToCurrent(weatherComponentBaseInstance_s* instance);

// weather_components/weather_components_fog.cpp
weatherComponentFunctions_s* fog_GetFunctions();
uint32_t fog_SizeOf();
int32_t meFogConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
int32_t meFogReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
void meFogTick(weatherComponentBaseInstance_s* instance);

// weather_components/weather_components_heathaze.cpp
weatherComponentFunctions_s* heatHaze_GetFunctions();
uint32_t heatHaze_SizeOf();
int32_t meHeatHazeConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
int32_t meHeatHazeReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
void meHeatHazeTick(weatherComponentBaseInstance_s* instance);

// weather_components/weather_components_horizoncloud.cpp
weatherComponentFunctions_s* horizonCloud_GetFunctions();
uint32_t horizonCloud_SizeOf();
int32_t meHorizonCloudConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
void meCloudTexturedDestructor(weatherComponentBaseInstance_s* instance);
int32_t meHorizonCloudReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
void meHorizonCloudTick(weatherComponentBaseInstance_s* instance);
void meHorizonCloudForceToCurrent(weatherComponentBaseInstance_s* instance);
void weatherHorizonGetColour(const horizonCloudInstance* band, mlFloatColour_s* out, float k);

// weather_components/weather_components_lightning.cpp
weatherComponentFunctions_s* lightning_GetFunctions();
uint32_t lightning_SizeOf();
int32_t meLightningConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
void meLightningDestructor(weatherComponentBaseInstance_s* instance);
int32_t meLightningReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
void meLightningTick(weatherComponentBaseInstance_s* instance);
int32_t meAddBranch(lightningInstance* bolt, const ml::mlVec* start, int32_t length, float angleX, float angleZ);
void meCreateLightning(lightningInstance* bolt, const ml::mlVec* position);

// weather_components/weather_components_mist.cpp
weatherComponentFunctions_s* mist_GetFunctions();
uint32_t mist_SizeOf();
int32_t meMistConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
void meDesaturationDestructor(weatherComponentBaseInstance_s* instance);
int32_t meMistReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
void meMistTick(weatherComponentBaseInstance_s* instance);
void meTickNaturalMist(const weatherComponentBaseInstance_s* instance, mistInstance_s* mist, app::appScene_s* scene, float hour);

// weather_components/weather_components_precipitation.cpp
weatherComponentFunctions_s* weatherStubComponent_GetFunctions();
uint32_t weatherStubComponent_SizeOf();
weatherComponentFunctions_s* precipitation_GetFunctions();
uint32_t precipitation_SizeOf();
int32_t precipitation_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
void precipitation_Destructor(weatherComponentBaseInstance_s* instance);
int32_t precipitation_ReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
void precipitation_Tick(weatherComponentBaseInstance_s* instance);

// weather_components/weather_components_singleclouds.cpp
weatherComponentFunctions_s* singleClouds_GetFunctions();
uint32_t singleClouds_SizeOf();
int32_t meSingleCloudsConstructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
void meSingleCloudsDestructor(weatherComponentBaseInstance_s* instance);
int32_t meSingleCloudsReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
void meSingleCloudsTick(weatherComponentBaseInstance_s* instance);
void meSingleCloudsForceToCurrent(weatherComponentBaseInstance_s* instance);
void meInitCloudData(singleCloudsInstance* clouds, const singleCloudsDefinition_s* definition);
void weatherComponentsSingleCloudsGetAverageCloudColour(const singleCloudsInstance* clouds, mlFloatColour_s* out, float k);
float meGetTargetPitch(float yaw);

// weather_components/weather_components_skyglow.cpp
weatherComponentFunctions_s* skyGlow_GetFunctions();
uint32_t skyGlow_SizeOf();
int32_t skyGlow_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
int32_t skyGlow_ReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);

// weather_components/weather_components_skyramp.cpp
void skyGlow_Destructor(weatherComponentBaseInstance_s* instance);
weatherComponentFunctions_s* skyRamp_GetFunctions();
uint32_t skyRamp_SizeOf();
int32_t skyRamp_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
int32_t skyRamp_ReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);

// weather_components/weather_components_snow.cpp
weatherComponentFunctions_s* snow_GetFunctions();
uint32_t snow_SizeOf();
int32_t weatherSnowCreate(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
void weatherSnowDestroy(weatherComponentBaseInstance_s* instance);
int32_t weatherSnowLoad(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
void weatherSnowTick(weatherComponentBaseInstance_s* instance);

// weather_components/weather_components_stars.cpp
weatherComponentFunctions_s* stars_GetFunctions();
uint32_t stars_SizeOf();
int32_t stars_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
void stars_Destructor(weatherComponentBaseInstance_s* instance);
int32_t stars_ReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);

// weather_components/weather_components_sun.cpp
weatherComponentFunctions_s* sun_GetFunctions();
uint32_t sun_SizeOf();
int32_t sun_Constructor(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead);
void sun_Destructor(weatherComponentBaseInstance_s* instance);
int32_t sun_ReInitialise(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition);
void sun_Tick(weatherComponentBaseInstance_s* instance);
float sun_GetDirection(const sunInstance_s* sun, float t);
float sun_GetElevation(const sunInstance_s* sun, float t);
void weatherCelestialGetDir(const sunInstance_s* sun, float t, ml::mlVec* out);
float weatherCelestialFindKeys(const sunKey_s* keys, float t, const sunKey_s** from, const sunKey_s** to);
int32_t weatherComponentsSunGetScreenPosition(const sunInstance_s* sun, ml::mlVec* out);

}  // namespace detip::native::weather
