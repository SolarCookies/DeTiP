#pragma once

// entity_scenecontrol_pinata_hunter, native: the pinata hunter scene controller's instance (200 bytes on the guest, as
// its serialiser gives it), its parameters (216 bytes) and its workspace (4 bytes).

#include <cstddef>
#include <cstdint>

#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"
#include "core/native_ptr.h"

namespace detip::native::entity::scenecontrol {

// The hunter's sub states.
inline constexpr int32_t kHunterIdle = 0;
inline constexpr int32_t kHunterHunting = 1;   // away fetching the animal
inline constexpr int32_t kHunterAlerting = 2;  // back, repeating his alert until it is collected

// entitySceneControlPinataHunterInst_s: the hunter (names from its serialiser).
struct entitySceneControlPinataHunterInst_s {
  scene::sceneControlObjInst_s base;
  int32_t repeatAlertNumberOfTimes;   // +0xA0
  float repeatAlertInterval;          // +0xA4
  int32_t subState;                   // +0xA8 kHunter*
  float secondsUntilAnimalIsFetched;  // +0xAC
  int32_t animal;                     // +0xB0 the animal's tag
  uint32_t fetchedAnimal;             // +0xB4
  uint32_t service;                   // +0xB8
  float timeUntilRepeatAlert;         // +0xBC
  uint32_t remainingAlertRepeats;     // +0xC0
  uint8_t sentByPlayer;               // +0xC4 the session key of the player who sent him, 0xFE for none
  uint8_t unknown_C5[3];
};

// entitySceneControlPinataHunterParams_s: the scene controller's parameters, then the hunter's alert repeats.
struct entitySceneControlPinataHunterParams_s {
  scene::sceneControlObjParams_s base;
  int32_t repeatAlertNumberOfTimes;  // +0xD0
  float repeatAlertInterval;         // +0xD4
};

// entitySceneControlPinataHunterWorkspace_s: the hunter's controller.
struct entitySceneControlPinataHunterWorkspace_s {
  Ptr<entitySceneControlPinataHunterInst_s> hunterControllerInst;
};

// A hunt ordered (message 620): the animal's tag and the service.
struct entitySceneControlPinataHunterMsgHunt_s {
  obj::objMsg_s header;
  int32_t animal;    // +4
  uint32_t service;  // +8
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataHunterInst_s) == 200 && offsetof(entitySceneControlPinataHunterInst_s, repeatAlertNumberOfTimes) == 0xA0 && offsetof(entitySceneControlPinataHunterInst_s, sentByPlayer) == 0xC4);
static_assert(sizeof(entitySceneControlPinataHunterParams_s) == 216 && sizeof(entitySceneControlPinataHunterWorkspace_s) == 4);
#endif

}  // namespace detip::native::entity::scenecontrol
