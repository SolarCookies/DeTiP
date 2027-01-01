#pragma once

// entity_scenecontrol_pinata_headcamera, native: the pinata head camera scene controller's instance (176 bytes on the
// guest, as its serialiser gives it): a camera that follows an avatar's head. Its parameters are the scene
// controller's own.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::cam {

struct camVirt_s;  // a virtual camera (game/cam)

}  // namespace detip::native::cam

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataHeadCameraInst_s: the head camera after the scene controller.
struct entitySceneControlPinataHeadCameraInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<cam::camVirt_s> headCamera;    // +0xA0 the camera in use
  Ptr<avatar::avatarInst_s> avatar;  // +0xA4 the followed avatar
  float tBlend;                      // +0xA8
  float blendScale;                  // +0xAC the share of the way panned each frame close up
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataHeadCameraInst_s) == 176 && offsetof(entitySceneControlPinataHeadCameraInst_s, blendScale) == 172);
#endif

}  // namespace detip::native::entity::scenecontrol
