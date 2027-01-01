#pragma once

// entity_scenecontrol_pinata_cursorcontrol, native: the pinata cursor control scene controller's parameters (336 bytes
// on the guest). Its instance is the scene controller's own (160 bytes): it only makes a cursor.

#include <cstddef>
#include <cstdint>

#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataCursorControlParams_s: the scene controller's parameters (their scene the cursor's) and the
// cursor's stats tag.
struct entitySceneControlPinataCursorControlParams_s {
  scene::sceneControlObjParams_s base;
  char cursorTag[128];  // +0xD0
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataCursorControlParams_s) == 336);
#endif

}  // namespace detip::native::entity::scenecontrol
