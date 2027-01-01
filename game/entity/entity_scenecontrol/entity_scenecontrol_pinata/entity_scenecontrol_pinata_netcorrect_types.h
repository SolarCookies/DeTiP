#pragma once

// entity_scenecontrol_pinata_netcorrect, native: the pinata net correct scene controller's instance (192 bytes on the
// guest): the objects whose state is sent to the other boxes again a while after it changed. Its parameters are the
// scene controller's own.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// An object to correct (20 bytes on the guest).
struct entitySceneControlPinataNetCorrectEntry_s {
  Ptr<avatar::avatarInst_s> avatar;
  uint8_t key;          // +4 a session key byte
  uint8_t unknown_05[3];
  int32_t state;        // +8
  float secondsLeft;    // +12
  uint32_t corrections;  // +16 the corrections sent, at most 10000
};

// entitySceneControlPinataNetCorrectInst_s: the net correct controller after the scene controller.
struct entitySceneControlPinataNetCorrectInst_s {
  scene::sceneControlObjInst_s base;
  ds::dsList2_s entries;  // +0xA0 of entitySceneControlPinataNetCorrectEntry_s
  uint32_t firstSend;     // +0xB4 the first correction of an entry is sent too
  float timer;            // +0xB8 seconds since the last garden correction
  uint8_t unknown_BC[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataNetCorrectEntry_s) == 20 && offsetof(entitySceneControlPinataNetCorrectEntry_s, secondsLeft) == 12);
static_assert(sizeof(entitySceneControlPinataNetCorrectInst_s) == 192 && offsetof(entitySceneControlPinataNetCorrectInst_s, firstSend) == 180 && offsetof(entitySceneControlPinataNetCorrectInst_s, timer) == 184);
#endif

}  // namespace detip::native::entity::scenecontrol
