#pragma once

// weather, native: what the native weather files share (stage 1 game/weather/weather_support.h): the constants
// every component loads, the patterns the compiler inlined everywhere (a scene's frame seconds, the global random
// number, an hourly table read at a time of day, a component's base construction), the function tables built in the
// arena, and the stand ins for the entity module's do nothing functions the guest's tables share.
//
// The guest tests the address of a blend inside the weather object before it reads it (the inlined
// mlFloatBlendGetValue); that address is 0 only for an absurd weather pointer, so natively the blend is read as it is.

#include <cstdint>
#include <cstring>

#include "game/asset/asset.h"
#include "game/ml/ml_rnd/ml_rnd.h"
#include "game/weather/weather.h"
#include "game/weather/weather_pending.h"
#include "game/weather/weather_types.h"
#include "ml/ml_interp.h"
#include "core/native_alloc.h"

namespace detip::native::weather {

// The scene's frame seconds: none while it is paused, else its tick seconds times the frame's (DeltaTick2 + 20).
inline float SceneDeltaSeconds(const app::appScene_s* scene) {
  return app::appSceneGetPauseSecs(scene) > 0.0f ? 0.0f : app::appSceneGetTickSecs(scene) * app::appGetTimeScale();
}

using ml::RandomUnit;

// weatherHourlyTableLerp(table, 24, t, 1, ...): the table's colour at the time of day t.
inline void LerpHour(const HourlyTable& table, float t, mlFloatColour_s* out) {
  ml::weatherHourlyTableLerp(reinterpret_cast<const ml::mlVec4*>(table), t, 24u, 1u, &out->r, &out->g, &out->b, &out->a);
}

// The inlined strncpy_s(dst, 128, src, 127) every component copies an asset id with.
inline void CopyAssetId(AssetIdString& dst, const AssetIdString& src) {
  libcmt::strncpy_s(dst, sizeof(AssetIdString), src, sizeof(AssetIdString) - 1);
}

// Whether an asset id string holds an id: its first four characters are "aid_".
inline bool HoldsAid(const AssetIdString& aid) {
  return std::memcmp(aid, kAidPrefix, sizeof(kAidPrefix)) == 0;
}

// A texture asset opened from its id.
inline db::dbTexture_s* OpenTexture(const AssetIdString& aid) {
  return static_cast<db::dbTexture_s*>(asset::assetManOpen(aid));
}

// A component's own structure, from its base (every instance starts with it).
template <typename Instance>
Instance* As(weatherComponentBaseInstance_s* base) {
  return reinterpret_cast<Instance*>(base);
}

template <typename Instance>
const Instance* As(const weatherComponentBaseInstance_s* base) {
  return reinterpret_cast<const Instance*>(base);
}

// A component's own definition record, from its header.
template <typename Definition>
const Definition* DefinitionAs(const weatherComponentDefinition_s* definition) {
  return reinterpret_cast<const Definition*>(definition);
}

// Every component constructor's shape: nothing without an instance and a definition, the base linked in, then the
// component's own set up. Returns 1 when the base fails.
template <typename Body>
int32_t ConstructComponent(weatherComponentBaseInstance_s* instance, const weatherComponentDefinition_s* definition, weatherComponentFunctions_s* functions, weatherObject_s* weather, Ptr<weatherComponentBaseInstance_s>* listHead, Body body) {
  if (definition == nullptr || instance == nullptr) {
    return 1;
  }
  if (base_Constructor(instance, definition, functions, weather, listHead) != 0) {
    return 1;
  }
  return body();
}

// A type's function table as an arena object (the base of each instance points at it), built once from its slots.
inline weatherComponentFunctions_s* NewFunctionTable(const weatherComponentFunctions_s& slots) {
  return New<weatherComponentFunctions_s>(slots);
}

// The guest fills the slots a type does nothing in with two functions of the entity module that ignore their arguments:
// emptyFunction (sub_8249E9D0) and ReturnOne (sub_8237ACF8). A native slot has its own signature, so these stand in for
// them there.
inline void NothingToDo([[maybe_unused]] weatherComponentBaseInstance_s* instance) {}

inline void NothingToDraw([[maybe_unused]] weatherComponentBaseInstance_s* instance, [[maybe_unused]] gpu::D3DDevice* device, [[maybe_unused]] uint32_t pass) {}

inline int32_t RefuseToConstruct([[maybe_unused]] weatherComponentBaseInstance_s* instance, [[maybe_unused]] const weatherComponentDefinition_s* definition, [[maybe_unused]] weatherObject_s* weather, [[maybe_unused]] Ptr<weatherComponentBaseInstance_s>* listHead) {
  return 1;
}

inline int32_t RefuseToReInitialise([[maybe_unused]] weatherComponentBaseInstance_s* instance, [[maybe_unused]] const weatherComponentDefinition_s* definition) {
  return 1;
}

}  // namespace detip::native::weather
