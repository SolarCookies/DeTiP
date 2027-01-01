#pragma once

// entity_scenecontrol_pinata_digitalobjects, native: the pinata digital objects scene controller's instance (176 bytes
// on the guest, the size of its shared getSize): the received crates check's mode and countdown. Its parameters are
// the scene controller's own.

#include <cstddef>
#include <cstdint>

#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataDigitalObjectsInst_s.mode.
inline constexpr int32_t kDigitalObjectsModeSignedOut = 1;  // waiting for a Live sign in
inline constexpr int32_t kDigitalObjectsModeSignedIn = 2;   // waiting for the digital objects workspace
inline constexpr int32_t kDigitalObjectsModeWaiting = 3;    // counting down to the next check
inline constexpr int32_t kDigitalObjectsModeChecking = 4;   // a check running

// entitySceneControlPinataDigitalObjectsInst_s: the check after the scene controller.
struct entitySceneControlPinataDigitalObjectsInst_s {
  scene::sceneControlObjInst_s base;
  int32_t mode;       // +0xA0
  uint8_t unknown_A4[4];
  float countdown;    // +0xA8 seconds to the next check
  uint8_t unknown_AC[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataDigitalObjectsInst_s) == 176 && offsetof(entitySceneControlPinataDigitalObjectsInst_s, countdown) == 168);
#endif

}  // namespace detip::native::entity::scenecontrol
