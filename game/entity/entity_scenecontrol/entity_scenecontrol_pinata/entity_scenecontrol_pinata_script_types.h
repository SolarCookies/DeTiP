#pragma once

// entity_scenecontrol_pinata_script, native: the pinata script scene controller's instance (232 bytes on the guest,
// as its serialiser gives it) and its runtime (56 bytes). Its parameters are the scene controller's own.

#include <cstddef>
#include <cstdint>

#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_gardenparts_pending.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataScriptRuntime_s: what the script controller saves: the tutorial script's position (its first
// byte nonzero while the tutorial's script is to start again) and the avatars the scripts refer to.
struct entitySceneControlPinataScriptRuntime_s {
  pinatascript::pinatascriptLabel_s scriptPosition;      // +0x00
  pinatascript::pinatascriptReflistInst_s avatarList;    // +0x20 of 40 byte entries on the guest
};

// entitySceneControlPinataScriptInst_s: the runtime, the running script, the scripts started for the scene and
// whether the controller has ticked since it was made or read.
struct entitySceneControlPinataScriptInst_s {
  scene::sceneControlObjInst_s base;
  entitySceneControlPinataScriptRuntime_s runtime;       // +0xA0
  Ptr<pinatascript::pinatascriptInst_s> script;          // +0xD8 the tutorial's script
  Ptr<ds::dsList2_s> scripts;                            // +0xDC of Ptr<pinatascriptInst_s>
  uint32_t ticked;                                       // +0xE0
  uint8_t unknown_E4[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataScriptRuntime_s) == 56 && offsetof(entitySceneControlPinataScriptRuntime_s, avatarList) == 0x20);
static_assert(sizeof(entitySceneControlPinataScriptInst_s) == 232 && offsetof(entitySceneControlPinataScriptInst_s, script) == 0xD8 && offsetof(entitySceneControlPinataScriptInst_s, ticked) == 0xE0);
#endif

}  // namespace detip::native::entity::scenecontrol
