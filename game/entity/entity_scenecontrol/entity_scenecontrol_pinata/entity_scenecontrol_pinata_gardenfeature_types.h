#pragma once

// entity_scenecontrol_pinata_gardenfeature, native: the pinata garden feature scene controller's instance (1168 bytes
// on the guest) and parameters (1216 bytes): seven feature classes the parameters give, of which classes 1 to 6 are
// placed; and the feature asset marker it reads.

#include <cstddef>
#include <cstdint>

#include "game/marker/marker_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

inline constexpr uint32_t kGardenFeatureClasses = 7;
inline constexpr uint32_t kGardenFeaturePatternSize = 128;

// A feature class (144 bytes): the asset id pattern its features are picked from, the least and most features placed,
// whether each asset is placed only once and whether placements snap to the grid's corners.
struct entitySceneControlPinataGardenFeatureClass_s {
  char pattern[kGardenFeaturePatternSize];
  uint32_t minCount;   // +0x80
  uint32_t maxCount;   // +0x84
  uint32_t pickOnce;   // +0x88
  uint32_t snap;       // +0x8C
};

// entitySceneControlPinataGardenFeatureInst_s: the classes copied from the parameters (class 0 is never placed).
struct entitySceneControlPinataGardenFeatureInst_s {
  scene::sceneControlObjInst_s base;
  entitySceneControlPinataGardenFeatureClass_s classes[kGardenFeatureClasses];  // +0xA0
};

// entitySceneControlPinataGardenFeatureParams_s.
struct entitySceneControlPinataGardenFeatureParams_s {
  scene::sceneControlObjParams_s base;
  entitySceneControlPinataGardenFeatureClass_s classes[kGardenFeatureClasses];  // +0xD0
};

// A feature asset marker (type 38) of the scene's markers asset: the feature asset's id (+48) and whether its
// placement snaps to the grid's corners (+56).
using entityScenePinataFeatureMarker_s = marker::marker_GardenFeature_Structure_s;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataGardenFeatureClass_s) == 144);
static_assert(sizeof(entitySceneControlPinataGardenFeatureInst_s) == 1168 && offsetof(entitySceneControlPinataGardenFeatureInst_s, classes) + sizeof(entitySceneControlPinataGardenFeatureClass_s) == 304);
static_assert(sizeof(entitySceneControlPinataGardenFeatureParams_s) == 1216);
#endif

}  // namespace detip::native::entity::scenecontrol
