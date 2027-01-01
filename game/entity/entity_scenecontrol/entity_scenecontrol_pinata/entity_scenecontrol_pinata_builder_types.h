#pragma once

// entity_scenecontrol_pinata_builder, native: the pinata builder scene controller's instance (1464 bytes on the guest,
// as its serialiser gives it), its parameters (984 bytes) and its workspace (4 bytes).

#include <cstddef>
#include <cstdint>

#include "game/asset/asset_types.h"
#include "game/ds/ds_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_common.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_helperchars_types.h"
#include "game/scene/scene_control_types.h"
#include "core/native_ptr.h"

namespace detip::native::entity::scenecontrol {

// The builder's sub states.
inline constexpr int32_t kBuilderLoading = 0;
inline constexpr int32_t kBuilderAway = 1;
inline constexpr int32_t kBuilderShow = 2;
inline constexpr int32_t kBuilderGoToHouse = 3;
inline constexpr int32_t kBuilderBuild = 4;
inline constexpr int32_t kBuilderNap = 5;
inline constexpr int32_t kBuilderGiveUp = 6;
inline constexpr int32_t kBuilderSpawned = 7;

// entitySceneControlPinataBuilderInst_s: Fergy Fudgehog (names from his serialiser).
struct entitySceneControlPinataBuilderInst_s {
  scene::sceneControlObjInst_s base;
  int32_t state;                                    // +0xA0 kBuilder*
  Ptr<avatar::avatarInst_s> builderActor;           // +0xA4
  ds::dsList2_s housesToBuildList;                  // +0xA8 the houses being built (Ptr blocks)
  int32_t impactType;                               // +0xBC what hit the house he is building, 1 to 9
  uint32_t hasBeenIntroducedToPlayer;               // +0xC0
  uint8_t key;                                      // +0xC4 the session key of the user who called him
  uint8_t unknown_C5[3];
  float fortyWinksTimer;                            // +0xC8 the nap he takes while building
  float fortyWinksSeconds;                          // +0xCC
  float smashHBTimer;                               // +0xD0 the smashed house wait
  float smashHBSeconds;                             // +0xD4
  uint32_t playerCancelledJob;                      // +0xD8
  uint8_t unknown_DC[4];
  entityScenePinataHelperLoadUnit_u bundles;             // +0xE0 the load unit of his bundles
  entityScenePinataPhrase_s hitPhrases[3];          // +0x2B8 his lines for state 1185
  entityScenePinataPhrase_s waterPhrases[3];        // +0x438 his lines for state 1186
};

// entitySceneControlPinataBuilderParams_s: the scene controller's parameters, then his nap and smash waits (in
// minutes) and his lines.
struct entitySceneControlPinataBuilderParams_s {
  scene::sceneControlObjParams_s base;
  float fortyWinksMinutes;                    // +0xD0
  float smashHBMinutes;                       // +0xD4
  entityScenePinataPhrase_s hitPhrases[3];    // +0xD8
  entityScenePinataPhrase_s waterPhrases[3];  // +0x258
};

// entitySceneControlPinataBuilderWorkspace_s: the builder's controller.
struct entitySceneControlPinataBuilderWorkspace_s {
  Ptr<entitySceneControlPinataBuilderInst_s> builderControllerInst;
};

// His house hit while he walks to it (message 455): what hit it.
struct entitySceneControlPinataBuilderMsgHouseHit_s {
  obj::objMsg_s header;
  Ptr<avatar::avatarInst_s> from;  // +4
  Ptr<const ml::mlVec> pos;        // +8
  Ptr<avatar::avatarInst_s> part;  // +12
  uint32_t impactType;  // +16
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataBuilderInst_s) == 1464 && offsetof(entitySceneControlPinataBuilderInst_s, impactType) == 188 && offsetof(entitySceneControlPinataBuilderInst_s, key) == 196);
static_assert(offsetof(entitySceneControlPinataBuilderInst_s, playerCancelledJob) == 216 && offsetof(entitySceneControlPinataBuilderInst_s, bundles) == 224 && offsetof(entitySceneControlPinataBuilderInst_s, waterPhrases) == 1080);
static_assert(sizeof(entitySceneControlPinataBuilderParams_s) == 984 && sizeof(entitySceneControlPinataBuilderWorkspace_s) == 4);
#endif

}  // namespace detip::native::entity::scenecontrol
