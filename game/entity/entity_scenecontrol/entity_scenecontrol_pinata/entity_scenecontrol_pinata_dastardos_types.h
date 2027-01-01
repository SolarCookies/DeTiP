#pragma once

// entity_scenecontrol_pinata_dastardos, native: the pinata Dastardos scene controller's structures (names from the
// serialisers and the beta's entitySceneControlPinataDastardosInstRuntime_s, _Workspace_s and _Obstruction_s): the
// controller with its tuning and its lists of sick animals, flowers, pests and interrupting actors, and the garden's
// Dastardos workspace (the controller and its runtime, held in place in the garden). Also the bundles' load unit the
// Dastardos and Seedos controllers hold in place.

#include <cstddef>
#include <cstdint>

#include "game/asset/asset_types.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_load_unit_types.h"
#include "game/ds/ds_types.h"
#include "game/scene/scene_control_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

// A bundles' load unit, which the guest holds in place in its 472 bytes (game/entity/entity_load_unit_types.h).
using entityScenePinataLoadUnit_u = entityLoadUnit_u;

// What every node of the controller's lists starts with: its link and the avatar it is for.
struct entitySceneControlPinataDastardosNode_s {
  ds::dsLinkedListNode_s listNode;
  Ptr<avatar::avatarInst_s> avatar;
};

// entitySceneControlPinataDastardosSickAnimal_s: a sick animal he is to collect (24 bytes on the guest).
struct entitySceneControlPinataDastardosSickAnimal_s {
  ds::dsLinkedListNode_s listNode;
  Ptr<avatar::avatarInst_s> actor;
  float timedelay;      // seconds before it is waiting to be collected
  uint16_t uniqueId;
  uint8_t unknown_12[2];
  int32_t tag;
};

// entitySceneControlPinataDastardosPest_s: a pest that earns him rewards (32 bytes on the guest).
struct entitySceneControlPinataDastardosPest_s {
  ds::dsLinkedListNode_s listNode;
  Ptr<avatar::avatarInst_s> actor;
  int32_t region;       // 3 once it is in range
  float distanceToDastardosSqr;
  float timeTilNextReward;
  uint16_t uniqueId;
  uint8_t unknown_1A[2];
  int32_t tag;
};

// entitySceneControlPinataDastardosFlowerToBeKilled_s: a flower he is to kill (24 bytes on the guest).
struct entitySceneControlPinataDastardosFlowerToBeKilled_s {
  ds::dsLinkedListNode_s listNode;
  Ptr<avatar::avatarInst_s> avatar;
  int32_t location;     // 0 in Dedos' garden, 1 in his, 2 at the grave
  uint16_t uniqueId;
  uint8_t unknown_12[2];
  int32_t tag;
};

// entitySceneControlPinataDastardosInteruptActor_s: an actor interrupting him (32 bytes on the guest).
struct entitySceneControlPinataDastardosInteruptActor_s {
  ds::dsLinkedListNode_s listNode;
  Ptr<avatar::avatarInst_s> actor;
  uint32_t handled;
  float timeTilExpire;
  uint16_t uniqueId;
  uint8_t unknown_16[2];
  float interruptDuration;
  int32_t tag;
};

// entitySceneControlPinataDastardosObstruction_s (24 bytes).
struct entitySceneControlPinataDastardosObstruction_s {
  ml::mlVec posInFront;
  ml::mlVec posBehind;
};

// entitySceneControlPinataDastardosInstRuntime_s: his runtime (136 bytes on the guest).
struct entitySceneControlPinataDastardosInstRuntime_s {
  uint32_t justLoaded;                                     // +0x00
  uint32_t sendDoctorAlert;                                // +0x04
  uint32_t dastardosDoorHasBeenPainted;                    // +0x08
  uint32_t dedosDoorHasBeenPainted;                        // +0x0C
  float currentEnterGardenTime;                            // +0x10
  float currentLeaveGardenTime;                            // +0x14
  Ptr<avatar::avatarInst_s> currentPest;                   // +0x18
  Ptr<avatar::avatarInst_s> currentSickAnimal;             // +0x1C
  entitySceneControlPinataDastardosObstruction_s obstruction;  // +0x20
  ml::mlVec destinationPos;                                // +0x38
  int32_t destinationNode;                                 // +0x44
  uint32_t canCollectWhilstInObstacle;                     // +0x48
  Ptr<avatar::avatarInst_s> homeAvatar;                    // +0x4C
  int32_t numObstructions;                                 // +0x50
  int32_t pathMode;                                        // +0x54 dastardosPathState_e
  int32_t pathModePrev;                                    // +0x58
  uint32_t savedStrategyId;                                // +0x5C actorStrategyId_e
  ml::mlVec savedPosition;                                 // +0x60
  float currentAlphaValue;                                 // +0x6C
  float wantedAlphaValue;                                  // +0x70
  float startingAlphaValue;                                // +0x74
  float fadeDuration;                                      // +0x78
  float currentFadeTime;                                   // +0x7C
  uint32_t cutsceneHandle;                                 // +0x80 the at home alert's handle
  uint32_t concentrateIsActive;                            // +0x84
};

struct entitySceneControlPinataDastardosInst_s;

// entitySceneControlPinataDastardosWorkspace_s: the garden's Dastardos workspace (140 bytes, +19228 of the garden):
// the controller and its runtime. The functions the strategies call take it as the lists.
struct entitySceneControlPinataDastardosWorkspace_s {
  Ptr<entitySceneControlPinataDastardosInst_s> dastardosControllerInst;
  entitySceneControlPinataDastardosInstRuntime_s runtime;
};

// His enter and leave times (16 bytes, saved as an unregistered sub structure "timing").
struct entitySceneControlPinataDastardosTiming_s {
  float enterGardenTime;
  float leaveGardenTime;
  float enterGardenRandomFactor;
  float leaveGardenRandomFactor;
};

// The bytes of the collect sweet emitter's asset id text.
inline constexpr uint32_t kDastardosAidTextBytes = 128;

// entitySceneControlPinataDastardosInst_s: the controller (968 bytes on the guest). Each list's sentinel node has the
// list's first node as its next link.
struct entitySceneControlPinataDastardosInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<avatar::avatarInst_s> dastardosActor;                // +0x0A0
  Ptr<avatar::avatarInst_s> dastardosHouse;                // +0x0A4
  entitySceneControlPinataDastardosTiming_s timing;        // +0x0A8
  float stickHittingRange;                                 // +0x0B8
  float timeDelayBeforeCollectingSickPinata;               // +0x0BC
  float timeDelayBeforeCollectingPoisonedPinata;           // +0x0C0
  float maxLengthOfPathSegment;                            // +0x0C4
  float walkSpeed;                                         // +0x0C8
  float ruffianProximityRadius;                            // +0x0CC
  float pestProximityRadius;                               // +0x0D0
  float timeTilNextReward;                                 // +0x0D4
  float actorMoveAwayRadius;                               // +0x0D8 his path object's extra cost zone
  float seedosLeaveHouseTimeRemaining;                     // +0x0DC
  float doctorTriggerDistanceSqr;                          // +0x0E0
  float lifespanOfHitOrWaterInterupt;                      // +0x0E4
  float ruffianTalkTime;                                   // +0x0E8
  int32_t aStarSearchDepth;                                // +0x0EC
  ml::mlVec pathDestination;                               // +0x0F0
  ml::mlVec intoHomeVertexPathStartPos;                    // +0x0FC
  ml::mlVec intoHomeVertexPathEndPos;                      // +0x108
  float sweetAcceleration;                                 // +0x114
  float delayBeforeCollectingSweets;                       // +0x118
  char collectSweetEmitterAid[kDastardosAidTextBytes];     // +0x11C
  ds::dsLinkedListNode_s listSickAnimalsNotYetTriggered;   // +0x19C entitySceneControlPinataDastardosSickAnimal_s
  ds::dsLinkedListNode_s listSickAnimalsWaitingForCollection;  // +0x1A4
  ds::dsLinkedListNode_s listFlowersInDedosGarden;         // +0x1AC entitySceneControlPinataDastardosFlowerToBeKilled_s
  ds::dsLinkedListNode_s listFlowersAtGrave;               // +0x1B4
  ds::dsLinkedListNode_s listFlowersInDastardosGarden;     // +0x1BC
  ds::dsLinkedListNode_s listPestsWaitingForReward;        // +0x1C4 entitySceneControlPinataDastardosPest_s
  ds::dsLinkedListNode_s listRewardedPests;                // +0x1CC
  ds::dsLinkedListNode_s listInteruptActors;               // +0x1D4 entitySceneControlPinataDastardosInteruptActor_s
  ds::dsLinkedListNode_s listProcessedInteruptActors;      // +0x1DC
  int32_t subState;                                        // +0x1E4
  uint32_t isStuck;                                        // +0x1E8
  uint8_t unknown_1EC[4];                                  // +0x1EC
  entityScenePinataLoadUnit_u bundles;                     // +0x1F0 his bundles while they load
};

// entitySceneControlPinataDastardosParams_s: what the controller is made from (416 bytes on the guest).
struct entitySceneControlPinataDastardosParams_s {
  scene::sceneControlObjParams_s base;
  entitySceneControlPinataDastardosTiming_s timing;        // +0x0D0
  float timeDelayBeforeCollectingSickPinata;               // +0x0E0
  float timeDelayBeforeCollectingPoisonedPinata;           // +0x0E4
  int32_t maxLengthOfPathSegment;                          // +0x0E8 a whole number here
  float stickHittingRange;                                 // +0x0EC
  float ruffianProximityRadius;                            // +0x0F0
  float pestProximityRadius;                               // +0x0F4
  float timeTilNextReward;                                 // +0x0F8
  float actorMoveAwayRadius;                               // +0x0FC
  float doctorTriggerDistance;                             // +0x100 squared by the controller
  float seedosLeaveHouseTimeRemaining;                     // +0x104
  int32_t aStarSearchDepth;                                // +0x108
  float lifespanOfHitOrWaterInterupt;                      // +0x10C
  float sweetAcceleration;                                 // +0x110
  float delayBeforeCollectingSweets;                       // +0x114
  float ruffianTalkTime;                                   // +0x118
  char collectSweetEmitterAid[kDastardosAidTextBytes];     // +0x11C
  uint8_t unknown_19C[4];                                  // +0x19C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityScenePinataLoadUnit_u) == kGuestLoadUnitSize);
static_assert(sizeof(entitySceneControlPinataDastardosSickAnimal_s) == 24 && sizeof(entitySceneControlPinataDastardosPest_s) == 32);
static_assert(sizeof(entitySceneControlPinataDastardosFlowerToBeKilled_s) == 24 && sizeof(entitySceneControlPinataDastardosInteruptActor_s) == 32);
static_assert(sizeof(entitySceneControlPinataDastardosInstRuntime_s) == 136 && sizeof(entitySceneControlPinataDastardosWorkspace_s) == 140);
static_assert(offsetof(entitySceneControlPinataDastardosInstRuntime_s, savedPosition) == 0x60 && offsetof(entitySceneControlPinataDastardosInstRuntime_s, concentrateIsActive) == 0x84);
static_assert(sizeof(entitySceneControlPinataDastardosInst_s) == 968 && offsetof(entitySceneControlPinataDastardosInst_s, collectSweetEmitterAid) == 284);
static_assert(offsetof(entitySceneControlPinataDastardosInst_s, listSickAnimalsNotYetTriggered) == 412 && offsetof(entitySceneControlPinataDastardosInst_s, subState) == 484);
static_assert(offsetof(entitySceneControlPinataDastardosInst_s, bundles) == 496 && sizeof(entitySceneControlPinataDastardosParams_s) == 416);
#endif

}  // namespace detip::native::entity::scenecontrol
