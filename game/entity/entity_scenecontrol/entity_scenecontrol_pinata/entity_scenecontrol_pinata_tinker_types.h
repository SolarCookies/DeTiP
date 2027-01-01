#pragma once

// entity_scenecontrol_pinata_tinker, native: the pinata tinker scene controller's instance (1472 bytes on the guest, as
// its serialiser gives it), its parameters (984 bytes), a job of his list and his workspace (4 bytes).

#include <cstddef>
#include <cstdint>

#include "game/asset/asset_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_types.h"
#include "game/scene/scene_control_types.h"
#include "core/native_ptr.h"

namespace detip::native::entity::scenecontrol {

// The tinker's sub states.
inline constexpr int32_t kTinkerLoading = 1;
inline constexpr int32_t kTinkerLeave = 2;
inline constexpr int32_t kTinkerShow = 3;
inline constexpr int32_t kTinkerWork = 4;
inline constexpr int32_t kTinkerGoHome = 5;
inline constexpr int32_t kTinkerJumpOut = 6;
inline constexpr int32_t kTinkerJumpIn = 7;
inline constexpr int32_t kTinkerFinished = 8;
inline constexpr int32_t kTinkerInterrupted = 9;
inline constexpr int32_t kTinkerSpawned = 10;
inline constexpr int32_t kTinkerTrapped = 11;
inline constexpr int32_t kTinkerAway = 12;
inline constexpr int32_t kTinkerArrive = 13;

// A job of the tinker's list (8 bytes on the guest): the avatar to fix and the service level.
struct entitySceneControlPinataTinkerJob_s {
  Ptr<avatar::avatarInst_s> avatar;
  uint32_t serviceLevel;
};

// entitySceneControlPinataTinkerInst_s: Fixit Tinker (names from his serialiser).
struct entitySceneControlPinataTinkerInst_s {
  scene::sceneControlObjInst_s base;
  int32_t state;                                    // +0xA0 kTinker*
  Ptr<avatar::avatarInst_s> tinkerActor;            // +0xA4
  ds::dsList2_s tinkerList;                         // +0xA8 entitySceneControlPinataTinkerJob_s blocks
  Ptr<avatar::avatarInst_s> emergencyTinker;        // +0xBC the avatar he is fixing
  uint32_t emergencyTinkerServiceLevel;             // +0xC0 and the job
  uint32_t controllerJob;                           // +0xC4 the job of a tinker the player did not direct
  uint32_t hasToldPlayerHowToDirectToTinker;        // +0xC8 the busy line was said
  uint32_t tinkerGoingToFirstTinker;                // +0xCC
  float giveUpOnTinkerTime;                         // +0xD0
  uint8_t unknown_D4[4];
  entityScenePinataHelperLoadUnit_u bundles;             // +0xD8 the load unit of his bundles
  uint8_t user;                                     // +0x2B0 the session key of the user who called him, 0xFE for none
  uint8_t unknown_2B1[3];
  entityScenePinataPhrase_s hitPhrases[3];          // +0x2B4 his asking lines
  entityScenePinataPhrase_s waterPhrases[3];        // +0x434 his working lines
  float returnTimer;                                // +0x5B4 seconds before he comes back after leaving
  uint32_t returned;                                // +0x5B8 he came back
  int32_t lastDinoBoneTinkered;                     // +0x5BC
};

// entitySceneControlPinataTinkerParams_s: the scene controller's parameters, then the give up time and his lines.
struct entitySceneControlPinataTinkerParams_s {
  scene::sceneControlObjParams_s base;
  float giveUpOnTinkerTime;                   // +0xD0
  entityScenePinataPhrase_s hitPhrases[3];    // +0xD4
  entityScenePinataPhrase_s waterPhrases[3];  // +0x254
  uint8_t unknown_3D4[4];
};

// entitySceneControlPinataTinkerWorkspace_s: the tinker's controller.
struct entitySceneControlPinataTinkerWorkspace_s {
  Ptr<entitySceneControlPinataTinkerInst_s> tinkerControllerInst;
};

// A job for the tinker (messages 605 and 677): the avatar and the job.
struct entitySceneControlPinataTinkerMsgJob_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> avatar;  // +4
  uint32_t job;                      // +8
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataTinkerJob_s) == 8 && sizeof(entitySceneControlPinataTinkerMsgJob_s) == 12);
static_assert(sizeof(entitySceneControlPinataTinkerInst_s) == 1472 && offsetof(entitySceneControlPinataTinkerInst_s, emergencyTinker) == 188 && offsetof(entitySceneControlPinataTinkerInst_s, bundles) == 216);
static_assert(offsetof(entitySceneControlPinataTinkerInst_s, user) == 688 && offsetof(entitySceneControlPinataTinkerInst_s, waterPhrases) == 1076 && offsetof(entitySceneControlPinataTinkerInst_s, lastDinoBoneTinkered) == 1468);
static_assert(sizeof(entitySceneControlPinataTinkerParams_s) == 984 && sizeof(entitySceneControlPinataTinkerWorkspace_s) == 4);
#endif

}  // namespace detip::native::entity::scenecontrol
