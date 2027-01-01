#pragma once

// entity_scenecontrol_pinata_peststartfights, native: the pinata pest start fights scene controller's structures: a pest
// walks up to an animal, whispers to it and points it at a victim, then the two fight.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::avatar {

struct avatarInst_s;  // an object in the world (game/avatar)

}  // namespace detip::native::avatar

namespace detip::native::entity {

// The controller's modes (entitySceneControlPinataPestStartFights_meSetMode).
enum entitySceneControlPinataPestStartFightsMode_e : uint32_t {
  kPestStartFightsFindVictims = 0,  // pick the animal to set on another
  kPestStartFightsWalkToFighter = 1,
  kPestStartFightsGiveUp = 2,
  kPestStartFightsCleanUp = 3,
  kPestStartFightsWhisper = 4,      // the pest whispers to the fighter
  kPestStartFightsPoint = 5,        // and points at the victim
  kPestStartFightsFight = 6,
};

// entitySceneControlPinataPestStartFightsInst_s: the controller (200 bytes, its serialiser).
struct entitySceneControlPinataPestStartFightsInst_s {
  scene::sceneControlObjInst_s base;
  uint32_t mode;                      // +0xA0 entitySceneControlPinataPestStartFightsMode_e
  Ptr<avatar::avatarInst_s> pest;     // +0xA4 the pest that starts the fight
  Ptr<avatar::avatarInst_s> fighter;  // +0xA8 the animal it sets on another
  Ptr<avatar::avatarInst_s> victim;   // +0xAC the animal the fighter fights
  ds::dsList2_s avatarList;           // +0xB0 the victims to pick from, of Ptr<avatar::avatarInst_s>
  uint32_t listIndex;                 // +0xC4 the next one to try
};

// entitySceneControlPinataPestStartFightsParams_s: what the controller is made from (216 bytes): the pest and the
// fighter.
struct entitySceneControlPinataPestStartFightsParams_s {
  scene::sceneControlObjParams_s base;
  Ptr<avatar::avatarInst_s> pest;     // +0xD0
  Ptr<avatar::avatarInst_s> fighter;  // +0xD4
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataPestStartFightsInst_s) == 200 && offsetof(entitySceneControlPinataPestStartFightsInst_s, avatarList) == 176 && offsetof(entitySceneControlPinataPestStartFightsInst_s, listIndex) == 196);
static_assert(sizeof(entitySceneControlPinataPestStartFightsParams_s) == 216 && offsetof(entitySceneControlPinataPestStartFightsParams_s, pest) == 208);
#endif

}  // namespace detip::native::entity
