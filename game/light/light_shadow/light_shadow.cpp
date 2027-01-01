// light_shadow, native: the global light source the shadow buffers are cast from: a script override, else 1900 units
// back along the main directional light.

#include "game/light/light.h"
#include "core/native.h"
#include "core/native_alloc.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::light {

namespace {

constexpr float kSourceDistance = -1900.0f;  // 0x82161774

// The source made from the main light when no override is active.
void RefreshSource(lightShadowGlobalLightSourceOverride_s* override) {
  const ml::mlVec& direction = lightMainGetWorkspace()->dirLightDir;
  override->source = direction * kSourceDistance;
}

}  // namespace

// lightShadowGetGlobalLightSourceOverrideData(): the global light source override, made cleared on first use.
lightShadowGlobalLightSourceOverride_s* lightShadowGetGlobalLightSourceOverrideData() {
  static lightShadowGlobalLightSourceOverride_s* const override = New<lightShadowGlobalLightSourceOverride_s>();
  return override;
}

// lightShadowGetGlobalLightSourceOverride(out): the light source the shadows are cast from, into out.
void lightShadowGetGlobalLightSourceOverride(ml::mlVec* out) {
  lightShadowGlobalLightSourceOverride_s* override = lightShadowGetGlobalLightSourceOverrideData();
  if (override->active == 0) {
    RefreshSource(override);
  }
  *out = override->source;
}
DETIP_NATIVE(sub_8222CDE0, lightShadowGetGlobalLightSourceOverride);

// lightShadowGetGlobalLightSourceOverridePtr(): the light source the shadows are cast from, refreshed from the main
// light unless overridden.
const ml::mlVec* lightShadowGetGlobalLightSourceOverridePtr() {
  lightShadowGlobalLightSourceOverride_s* override = lightShadowGetGlobalLightSourceOverrideData();
  if (override->active == 0) {
    RefreshSource(override);
  }
  return &override->source;
}
DETIP_NATIVE(sub_8222CE40, lightShadowGetGlobalLightSourceOverridePtr);

}  // namespace detip::native::light
