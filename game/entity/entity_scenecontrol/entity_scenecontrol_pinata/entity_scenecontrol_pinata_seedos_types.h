#pragma once

// entity_scenecontrol_pinata_seedos, native: the pinata Seedos scene controller's structures: Seedos' tuning and phrase
// names from his parameters, his runtime state, his bundles and his avatar, seed generator and house. Names from the
// serialisers.

#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_scenecontrol/entity_scenecontrol_pinata/entity_scenecontrol_pinata_dastardos_types.h"
#include "game/generator/generator_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::entity::scenecontrol {

// The bytes of a phrase name, and how many of each kind Seedos has.
inline constexpr uint32_t kSeedosPhraseBytes = 128;
inline constexpr uint32_t kSeedosTalkPhrases = 21;
inline constexpr uint32_t kSeedosHitPhrases = 10;
inline constexpr uint32_t kSeedosPerHit = 5;

// entitySceneControlPinataSeedosInstRuntime_s: Seedos' visit state (64 bytes on the guest).
struct entitySceneControlPinataSeedosInstRuntime_s {
  uint32_t wantedActivate;                // +0x00
  float leaveHouseTime;                   // +0x04 a time of day, 0 to 1
  uint32_t desiredOutsideGardenStrategy;  // +0x08 actorStrategyId_e
  uint32_t waitingForFirstTalk;           // +0x0C
  uint32_t waitingForSecondTalk;          // +0x10
  uint32_t waitingForFirstHit;            // +0x14
  int32_t timesTapped;                    // +0x18
  int32_t timesHit;                       // +0x1C
  int32_t timesTalked;                    // +0x20
  int32_t weedsToThrow;                   // +0x24
  int32_t weedsBanked;                    // +0x28
  uint32_t weedsInterrupted;              // +0x2C
  uint32_t lastHitType;                   // +0x30
  uint32_t beenWatered;                   // +0x34
  float wateredBonusTimer;                // +0x38
  uint32_t isGoingHome;                   // +0x3C
};

// Seedos' phrase names: his first talk, his talk phrases (the last also said once while he waits for his second
// talk), his first hit, his hit phrases and one more.
struct entitySceneControlPinataSeedosPhrases_s {
  char firstTalkPhrase[kSeedosPhraseBytes];
  char talkPhrases[kSeedosTalkPhrases][kSeedosPhraseBytes];
  char firstHitPhrase[kSeedosPhraseBytes];
  char hitPhrases[kSeedosHitPhrases][kSeedosPhraseBytes];
  char otherPhrase[kSeedosPhraseBytes];
};

// entitySceneControlPinataSeedosInst_s: the controller (5184 bytes on the guest).
struct entitySceneControlPinataSeedosInst_s {
  scene::sceneControlObjInst_s base;
  float enterGardenChance;                        // +0x0A0
  float talkGiveSeedChance;                       // +0x0A4
  int32_t seedsWhenHit[kSeedosPerHit];            // +0x0A8 one per hit
  float avoidSpadeChances[kSeedosPerHit];         // +0x0BC
  float runSpeeds[kSeedosPerHit];                 // +0x0D0
  float seedAfterTalkChances[kSeedosPerHit];      // +0x0E4
  float stayHomeTimeMin;                          // +0x0F8 hours
  float stayHomeTimeMax;                          // +0x0FC
  float damageHomeTime;                           // +0x100 hours more per hit
  int32_t bankedTrigger;                          // +0x104
  int32_t numTalksBeforeLeave;                    // +0x108
  entitySceneControlPinataSeedosPhrases_s phrases;  // +0x10C
  uint32_t forceLeaveHome;                        // +0x120C
  entitySceneControlPinataSeedosInstRuntime_s runtime;  // +0x1210
  uint8_t unknown_1250[4];                        // +0x1250
  int32_t subState;                               // +0x1254 0 loading, 1 waiting, 2 made, 3 active
  entityScenePinataLoadUnit_u bundles;            // +0x1258 his bundles while they load
  Ptr<avatar::avatarInst_s> seedosActor;          // +0x1430
  Ptr<generator::generatorSeedGeneratorInst_s> seedGenerator;  // +0x1434
  Ptr<avatar::avatarInst_s> seedosHouse;          // +0x1438
  uint8_t unknown_143C[4];                        // +0x143C
};

// entitySceneControlPinataSeedosParams_s: what the controller is made from (4672 bytes on the guest).
struct entitySceneControlPinataSeedosParams_s {
  scene::sceneControlObjParams_s base;
  float talkGiveSeedChance;                       // +0x0D0
  int32_t numTalksBeforeLeave;                    // +0x0D4
  float enterGardenChance;                        // +0x0D8
  int32_t seedsWhenHit[kSeedosPerHit];            // +0x0DC
  float avoidSpadeChances[kSeedosPerHit];         // +0x0F0
  float runSpeeds[kSeedosPerHit];                 // +0x104
  float seedAfterTalkChances[kSeedosPerHit];      // +0x118
  float stayHomeTimeMin;                          // +0x12C
  float stayHomeTimeMax;                          // +0x130
  float damageHomeTime;                           // +0x134
  int32_t bankedTrigger;                          // +0x138
  entitySceneControlPinataSeedosPhrases_s phrases;  // +0x13C
  uint8_t unknown_123C[4];                        // +0x123C
};

// entitySceneControlPinataSeedosWorkspace_s: Seedos' workspace (4 bytes on the guest), the controller.
struct entitySceneControlPinataSeedosWorkspace_s {
  Ptr<entitySceneControlPinataSeedosInst_s> seedosControllerInst;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataSeedosInstRuntime_s) == 64 && sizeof(entitySceneControlPinataSeedosPhrases_s) == 4352);
static_assert(sizeof(entitySceneControlPinataSeedosInst_s) == 5184 && offsetof(entitySceneControlPinataSeedosInst_s, phrases) == 268 && offsetof(entitySceneControlPinataSeedosInst_s, runtime) == 4624);
static_assert(offsetof(entitySceneControlPinataSeedosInst_s, subState) == 4692 && offsetof(entitySceneControlPinataSeedosInst_s, bundles) == 4696 && offsetof(entitySceneControlPinataSeedosInst_s, seedosActor) == 5168);
static_assert(sizeof(entitySceneControlPinataSeedosParams_s) == 4672 && offsetof(entitySceneControlPinataSeedosParams_s, phrases) == 316 && offsetof(entitySceneControlPinataSeedosParams_s, stayHomeTimeMin) == 300);
#endif

}  // namespace detip::native::entity::scenecontrol
