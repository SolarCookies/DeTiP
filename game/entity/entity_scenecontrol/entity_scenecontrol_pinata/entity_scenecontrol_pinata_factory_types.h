#pragma once

// entity_scenecontrol_pinata_factory, native: the pinata factory scene controller's instance (184 bytes on the guest,
// as its serialiser gives it): the list of the objects it made. Its parameters are the scene controller's own.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// An object the factory made (8 bytes on the guest): the object and its unit id.
struct entitySceneControlPinataFactoryUnit_s {
  Ptr<obj::objInst_s> control;
  int32_t id;
};

// entitySceneControlPinataFactoryInst_s: the factory after the scene controller.
struct entitySceneControlPinataFactoryInst_s {
  scene::sceneControlObjInst_s base;
  ds::dsList2_s sceneControlList;  // +0xA0 of entitySceneControlPinataFactoryUnit_s
  uint8_t unknown_B4[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataFactoryUnit_s) == 8);
static_assert(sizeof(entitySceneControlPinataFactoryInst_s) == 184 && offsetof(entitySceneControlPinataFactoryInst_s, sceneControlList) == 0xA0);
#endif

}  // namespace detip::native::entity::scenecontrol
