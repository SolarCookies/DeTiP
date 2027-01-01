#pragma once

// entity_scenecontrol_pinata_play, native: the pinata play scene controller (an instance of 160 bytes and parameters
// of 216 on the guest) and the profile shop load controller (168 and 208 bytes), which the same source file sets up.

#include <cstddef>
#include <cstdint>

#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataPlayInst_s: the scene controller alone.
struct entitySceneControlPinataPlayInst_s {
  scene::sceneControlObjInst_s base;
};

// entitySceneControlPinataPlayParams_s: the scene controller's parameters and 8 bytes no code of the class reads.
struct entitySceneControlPinataPlayParams_s {
  scene::sceneControlObjParams_s base;
  uint8_t unknown_D0[8];
};

// entitySceneControlPinataProfileShopLoadInst_s: the scene controller and the ticks counted until the shop opens (its
// constructor and tick are in stage 1 entity_scenecontrol_pinata_ruffians_appeartable.cpp).
struct entitySceneControlPinataProfileShopLoadInst_s {
  scene::sceneControlObjInst_s base;
  int32_t ticks;  // +0xA0 the shop opens on the 60th
  uint8_t unknown_A4[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataPlayInst_s) == 160 && sizeof(entitySceneControlPinataPlayParams_s) == 216);
static_assert(sizeof(entitySceneControlPinataProfileShopLoadInst_s) == 168);
#endif

}  // namespace detip::native::entity::scenecontrol
