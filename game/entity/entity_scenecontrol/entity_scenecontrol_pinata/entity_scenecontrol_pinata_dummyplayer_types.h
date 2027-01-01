#pragma once

// entity_scenecontrol_pinata_dummyplayer, native: the pinata dummy player scene controller's instance (176 bytes on the
// guest, as its serialiser gives it) and parameters (216 bytes): the stand in player of the tutorial and the just for
// fun demo.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::player {

struct playerInst_s;  // a player (stage 1 game/player)

}  // namespace detip::native::player

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataDummyPlayerInst_s: the dummy player after the scene controller.
struct entitySceneControlPinataDummyPlayerInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<player::playerInst_s> dummyPlayer;  // +0xA0
  float justForFunDemoTimeoutSecs;        // +0xA4 the limit of the dummy's value that ends the demo
  int32_t borderOpened;                   // +0xA8 the loading border was opened
  uint8_t unknown_AC[4];
};

// entitySceneControlPinataDummyPlayerParams_s: the scene controller's parameters and the demo's time in minutes.
struct entitySceneControlPinataDummyPlayerParams_s {
  scene::sceneControlObjParams_s base;
  float timeoutMinutes;  // +0xD0
  uint8_t unknown_D4[4];
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataDummyPlayerInst_s) == 176 && offsetof(entitySceneControlPinataDummyPlayerInst_s, borderOpened) == 168);
static_assert(sizeof(entitySceneControlPinataDummyPlayerParams_s) == 216);
#endif

}  // namespace detip::native::entity::scenecontrol
