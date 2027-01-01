#pragma once

// entity_scenecontrol_ui, native: the ui scene controller's instance (296 bytes on the guest, as its serialiser gives
// it) and parameters (344 bytes), and the entries of the ui controller asset it reads.

#include <cstddef>
#include <cstdint>

#include "game/cam/cam_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlUIInst_s: the ui controller after the scene controller: its camera, when it uses one.
struct entitySceneControlUIInst_s {
  scene::sceneControlObjInst_s base;
  cam::camVirt_s camera;       // +0xA0 "UI Cam"
  uint32_t cameraConnected;    // +0x118
  uint32_t disablePause;       // +0x11C holds one count of the app's pause disables
  uint32_t useCamera;          // +0x120
  uint32_t useDefaultControl;  // +0x124 the scenes it opens are for the signed in user only
};

// entitySceneControlUIParams_s: the scene controller's parameters (its disablePause read too), the controller's ui
// asset, the camera flag and the default control flag.
struct entitySceneControlUIParams_s {
  scene::sceneControlObjParams_s base;
  char uiAid[128];             // +0xD0 an aid string
  uint32_t useCamera;          // +0x150
  uint32_t useDefaultControl;  // +0x154
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlUIInst_s) == 296 && offsetof(entitySceneControlUIInst_s, cameraConnected) == 0x118 && offsetof(entitySceneControlUIInst_s, useDefaultControl) == 0x124);
static_assert(sizeof(entitySceneControlUIParams_s) == 344 && offsetof(entitySceneControlUIParams_s, useCamera) == 0x150);
#endif

}  // namespace detip::native::entity::scenecontrol
