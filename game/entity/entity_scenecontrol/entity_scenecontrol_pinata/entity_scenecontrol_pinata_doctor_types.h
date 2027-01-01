#pragma once

// entity_scenecontrol_pinata_doctor, native: the pinata doctor scene controller's instance (1488 bytes on the guest, as
// its serialiser gives it), its parameters (984 bytes) and its workspace (4 bytes).

#include <cstddef>
#include <cstdint>

#include "game/asset/asset_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_types.h"
#include "game/scene/scene_control_types.h"
#include "core/native_ptr.h"

namespace detip::native::entity::scenecontrol {

// The doctor's sub states.
inline constexpr int32_t kDoctorLoading = 1;
inline constexpr int32_t kDoctorLeave = 2;
inline constexpr int32_t kDoctorShow = 3;
inline constexpr int32_t kDoctorHeal = 4;
inline constexpr int32_t kDoctorGoHome = 5;
inline constexpr int32_t kDoctorInterrupted = 6;
inline constexpr int32_t kDoctorSpawned = 7;
inline constexpr int32_t kDoctorTrapped = 8;
inline constexpr int32_t kDoctorAway = 9;

// entitySceneControlPinataDoctorInst_s: Doctor Pretztail (names from her serialiser).
struct entitySceneControlPinataDoctorInst_s {
  scene::sceneControlObjInst_s base;
  int32_t state;                                    // +0xA0 kDoctor*
  Ptr<avatar::avatarInst_s> doctorActor;            // +0xA4
  ds::dsList2_s healList;                           // +0xA8 the animals waiting to be healed (Ptr blocks)
  ds::dsList2_s sickList;                           // +0xBC the sick animals she has heard of (Ptr blocks)
  Ptr<avatar::avatarInst_s> emergencyHeal;          // +0xD0 the animal she is healing
  uint32_t hasToldPlayerHowToDirectToIllPinata;     // +0xD4 the busy line was said
  uint32_t doctorDrivingToFirstPatient;             // +0xD8 the player was told of a sick animal
  float giveUpOnPatientTime;                        // +0xDC
  entityScenePinataHelperLoadUnit_u bundles;             // +0xE0 the load unit of her bundles
  uint8_t user;                                     // +0x2B8 the session key of the user who called her, 0xFE for none
  uint8_t unknown_2B9[3];
  entityScenePinataPhrase_s hitPhrases[3];          // +0x2BC her sick animal lines
  entityScenePinataPhrase_s waterPhrases[3];        // +0x43C her healing lines
  float returnTimer;                                // +0x5BC seconds before she comes back after leaving
  uint32_t returned;                                // +0x5C0 she came back
  float stuckTimer;                                 // +0x5C4 seconds she may stay stuck in one state
  int32_t stuckCount;                               // +0x5C8 how often the stuck timer ran out
  float goHomeTimer;                                // +0x5CC seconds she may take to go home
};

// entitySceneControlPinataDoctorParams_s: the scene controller's parameters, then the give up time and her lines.
struct entitySceneControlPinataDoctorParams_s {
  scene::sceneControlObjParams_s base;
  float giveUpOnPatientTime;                  // +0xD0
  entityScenePinataPhrase_s hitPhrases[3];    // +0xD4
  entityScenePinataPhrase_s waterPhrases[3];  // +0x254
  uint8_t unknown_3D4[4];
};

// entitySceneControlPinataDoctorWorkspace_s: the doctor's controller.
struct entitySceneControlPinataDoctorWorkspace_s {
  Ptr<entitySceneControlPinataDoctorInst_s> doctorControllerInst;
};

// The answer to message 452 (how much healing an animal needs).
struct entitySceneControlPinataDoctorMsgNeedsHealing_s {
  obj::objMsg_s header;
  float amount;  // +4
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataDoctorInst_s) == 1488 && offsetof(entitySceneControlPinataDoctorInst_s, healList) == 168 && offsetof(entitySceneControlPinataDoctorInst_s, bundles) == 224);
static_assert(offsetof(entitySceneControlPinataDoctorInst_s, user) == 696 && offsetof(entitySceneControlPinataDoctorInst_s, waterPhrases) == 1084 && offsetof(entitySceneControlPinataDoctorInst_s, returnTimer) == 1468);
static_assert(sizeof(entitySceneControlPinataDoctorParams_s) == 984 && sizeof(entitySceneControlPinataDoctorWorkspace_s) == 4);
#endif

}  // namespace detip::native::entity::scenecontrol
