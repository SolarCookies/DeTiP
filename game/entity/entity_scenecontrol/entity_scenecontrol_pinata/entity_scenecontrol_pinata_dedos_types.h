#pragma once

// entity_scenecontrol_pinata_dedos, native: the pinata Dedos scene controller's instance (1432 bytes on the guest, as
// its serialiser gives it), its parameters (976 bytes), its runtime record and its workspace (4 bytes each).

#include <cstddef>
#include <cstdint>

#include "game/asset/asset_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_types.h"
#include "game/scene/scene_control_types.h"
#include "core/native_ptr.h"

namespace detip::native::entity::scenecontrol {

// The Dedos controller's modes.
inline constexpr int32_t kDedosWaiting = 0;
inline constexpr int32_t kDedosLoading = 1;
inline constexpr int32_t kDedosSpawned = 2;
inline constexpr int32_t kDedosAtHome = 3;
inline constexpr int32_t kDedosInGarden = 4;

// The six speech asset ids of Dedos's warnings and confiscations, in the instance and in the parameters.
struct entitySceneControlPinataDedosSpeech_s {
  entityScenePinataHelperAidText_s speechAidWarnAboutConfiscateSpade;
  entityScenePinataHelperAidText_s speechAidConfiscateSpade;
  entityScenePinataHelperAidText_s speechAidWarnAboutDownGradeSpade;
  entityScenePinataHelperAidText_s speechAidDownGradeSpade;
  entityScenePinataHelperAidText_s speechAidWarnAboutConfiscateCan;
  entityScenePinataHelperAidText_s speechAidConfiscateCan;
};

// entitySceneControlPinataDedosInst_s: Dedos (names from its serialiser).
struct entitySceneControlPinataDedosInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<avatar::avatarInst_s> dedosActor;             // +0xA0
  Ptr<avatar::avatarInst_s> dedosHouse;             // +0xA4 an avatar he is dealing with
  entitySceneControlPinataDedosSpeech_s speech;     // +0xA8
  entityScenePinataHelperLoadUnit_u bundles;             // +0x3A8 the load unit of his bundles
  int32_t state;                                    // +0x580 kDedos*
  uint32_t gardenIsNearingFull;                     // +0x584 the garden full line was said
  uint32_t gardenIsSpaceFreedUp;                    // +0x588 the garden has room again line was said
  uint32_t noRomancingDueToSpace;                   // +0x58C the no space for a kind line was said
  float gardenFullTimer;                            // +0x590 seconds before he comments on the garden's space again
  uint8_t unknown_594[4];
};

// entitySceneControlPinataDedosParams_s: the scene controller's parameters, then his six speech asset ids.
struct entitySceneControlPinataDedosParams_s {
  scene::sceneControlObjParams_s base;
  entitySceneControlPinataDedosSpeech_s speech;  // +0xD0
};

// entitySceneControlPinataDedosInstRuntime_s: a runtime record of his (4 bytes).
struct entitySceneControlPinataDedosInstRuntime_s {
  uint32_t isActive;
};

// entitySceneControlPinataDedosWorkspace_s: Dedos's controller.
struct entitySceneControlPinataDedosWorkspace_s {
  Ptr<entitySceneControlPinataDedosInst_s> dedosControllerInst;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataDedosInst_s) == 1432 && offsetof(entitySceneControlPinataDedosInst_s, speech) == 168 && offsetof(entitySceneControlPinataDedosInst_s, bundles) == 936);
static_assert(offsetof(entitySceneControlPinataDedosInst_s, state) == 1408 && offsetof(entitySceneControlPinataDedosInst_s, gardenFullTimer) == 1424);
static_assert(sizeof(entitySceneControlPinataDedosParams_s) == 976 && sizeof(entitySceneControlPinataDedosWorkspace_s) == 4);
#endif

}  // namespace detip::native::entity::scenecontrol
