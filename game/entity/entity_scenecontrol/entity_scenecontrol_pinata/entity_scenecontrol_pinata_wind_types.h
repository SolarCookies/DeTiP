#pragma once

// entity_scenecontrol_pinata_wind, native: the pinata wind scene controller's instance (176 bytes on the guest, as its
// serialiser gives it). Its parameters are the scene controller's own.

#include <cstddef>
#include <cstdint>

#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataWindInst_s: the wind's vector after the scene controller.
struct entitySceneControlPinataWindInst_s {
  scene::sceneControlObjInst_s base;
  ml::mlVec windVector;  // +0xA0
  uint8_t unknown_AC[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataWindInst_s) == 176 && offsetof(entitySceneControlPinataWindInst_s, windVector) == 0xA0);
#endif

}  // namespace detip::native::entity::scenecontrol
