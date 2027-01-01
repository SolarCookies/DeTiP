#pragma once

// entity_scenecontrol_pinata_meet, native: the pinata meet scene controller's structures (two animals meeting: each
// plays its action, then the other's response to it). Field names come from entitySceneControlPinataMeetInst_Serialise.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::avatar {

struct avatarInst_s;

}  // namespace detip::native::avatar

namespace detip::native::entity::scenecontrol {

// entitySceneControlPinataMeetInst_s: a meeting (200 bytes on the guest).
struct entitySceneControlPinataMeetInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<avatar::avatarInst_s> actor[2];  // +0xA0 the two animals meeting
  uint32_t actionId[2];                // +0xA8 what each does next (the first one's meet, then responses)
  uint32_t doneActions[2];             // +0xB0 each has played its last action
  uint32_t meetingOver;                // +0xB8
  uint32_t fightStarted;               // +0xBC a fight has been tried
  uint32_t playStarted;                // +0xC0 play has begun
  uint8_t unknown_C4[4];
};

// entitySceneControlPinataMeetParams_s: what a meeting is made from (216 bytes on the guest): the two animals.
struct entitySceneControlPinataMeetParams_s {
  scene::sceneControlObjParams_s base;
  Ptr<avatar::avatarInst_s> actors[2];  // +0xD0
};

// The meet investigate asset ("meetinvestigate", aid_misc_pinata_meet_investigate): a mask of meets per aggression
// level, from level 1. Its native record is asset::assetMiscWords_s (the json's masks).

// The messages that take an avatar out of the meeting (160, 316 and 317): the avatar.
struct entitySceneControlPinataMeetMsgAvatar_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataMeetInst_s) == 200 && offsetof(entitySceneControlPinataMeetInst_s, actionId) == 168 && offsetof(entitySceneControlPinataMeetInst_s, meetingOver) == 184);
static_assert(sizeof(entitySceneControlPinataMeetParams_s) == 216 && offsetof(entitySceneControlPinataMeetParams_s, actors) == 208);
#endif

}  // namespace detip::native::entity::scenecontrol
