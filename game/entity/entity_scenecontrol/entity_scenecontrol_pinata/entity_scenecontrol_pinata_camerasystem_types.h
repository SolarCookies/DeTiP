#pragma once

// entity_scenecontrol_pinata_camerasystem, native: the pinata camera system scene controller's instance (264 bytes on
// the guest, as its serialiser gives it): the camera's move along a quadratic spline from its starting place through a
// mid point to the required one, turning from the starting to the required rotation. Its parameters are the scene
// controller's own.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataCameraSystemInst_s: the camera system after the scene controller.
struct entitySceneControlPinataCameraSystemInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<avatar::avatarInst_s> actor[2];  // +0xA0
  int32_t cameraShot;                  // +0xA8
  ml::mlVec startingPosition;          // +0xAC
  ml::mlRot_s startingRotation;        // +0xB8
  ml::mlVec midPoint;                  // +0xC4
  ml::mlRot_s midRotation;             // +0xD0
  ml::mlVec requiredPosition;          // +0xDC
  ml::mlRot_s requiredRotation;        // +0xE8
  float radius;                        // +0xF4
  float spliceT;                       // +0xF8 0 to 1: how far along the move
  float spliceTimePeriod;              // +0xFC the move's seconds
  float timePeriod;                    // +0x100 the seconds moved
  uint8_t unknown_104[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataCameraSystemInst_s) == 264 && offsetof(entitySceneControlPinataCameraSystemInst_s, startingPosition) == 172 && offsetof(entitySceneControlPinataCameraSystemInst_s, timePeriod) == 256);
#endif

}  // namespace detip::native::entity::scenecontrol
