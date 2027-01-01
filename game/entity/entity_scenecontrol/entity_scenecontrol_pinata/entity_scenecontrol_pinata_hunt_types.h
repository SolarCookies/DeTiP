#pragma once

// entity_scenecontrol_pinata_hunt, native: the pinata hunt scene controller's instance (328 bytes on the guest) and
// parameters (216 bytes), shared by the hunt and its ground, air and sneak files (stage 1
// entity_scenecontrol_pinata_hunt_hunt.h), with the hunt fields of the hunter's and the prey's stats records. Names
// follow entitySceneControlPinataHuntInst_Serialise.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_fwd.h"
#include "game/stats/stats_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity::scenecontrol {

// The hunter's and the prey's hunt settings: the hunt strategy records of an animal's stats
// (statsActorAnimal_s.huntStrategy, game/stats/stats_types.h). The hunter's: the sneak's chance of a random range and
// the air chase's chance the prey evades (successProbability); the sneak's surfaces (surfaceMask: bit 0 leaves water out
// of the raised path costs, bit 1 surface 24), what the path costs are raised by while it plans (badNodeCost), its
// look around time (hideTime), the exclusion zone's and the scare's radius (tiptoeDist), its near and far run and its
// widest range (minRunDist, maxRunDist, maxFailRadius); the chase's least and most seconds, how far short of the prey
// the approach ends (tauntDistance, also the air chase's reach), the approach's speed and the pursuit's delay, and the
// speed mapped from the distance (close and far urgency and distance). The prey's: the chance a chase follows when both
// fly and its own speed mapping.
using entityScenePinataHuntHunterStats_s = stats::statsActorAnimal_Hunter_s;
using entityScenePinataHuntPreyStats_s = stats::statsActorAnimal_Prey_s;

// entitySceneControlPinataHuntInst_s: the hunt controller.
struct entitySceneControlPinataHuntInst_s {
  scene::sceneControlObjInst_s base;
  Ptr<avatar::avatarInst_s> hunter;                         // +160
  Ptr<avatar::avatarInst_s> prey;                           // +164
  uint32_t hunterCanFly;                                    // +168 the hunter's juice runtime flag bit 1 at the start
  uint32_t preyCanFly;                                      // +172
  Ptr<avatar::avatarInst_s> hunterAvatar;                   // +176 the hunter again, for the messages and the sight test
  Ptr<avatar::avatarInst_s> preyAvatar;                     // +180 the prey again
  float chaseTimerStartTime;                                // +184
  float chaseTimer;                                         // +188
  ml::mlVec chasePos;                                       // +192
  float chasePursueDelayTimer;                              // +204
  uint32_t chaseHunterChasing;                              // +208 the hunter flies after the prey
  float eatSweetTimer;                                      // +212
  float totalEatSweetTimer;                                 // +216
  ml::mlVec killPosition;                                   // +220
  Ptr<const entityScenePinataHuntHunterStats_s> hunterStats;  // +232 not saved: taken again after a load
  Ptr<const entityScenePinataHuntPreyStats_s> preyStats;    // +236 not saved
  uint32_t preyWasSick;                                     // +240 the prey was sick when the hunt began
  uint32_t huntWillFail;                                    // +244 the prey no longer is sick
  float landTimer;                                          // +248 the final air chase's seconds
  uint32_t mode;                                            // +252
  uint32_t chaseMode;                                       // +256
  uint32_t sneakMode;                                       // +260
  float sneakHideTimer;                                     // +264
  float sneakHideFacingAngle;                               // +268
  float sneakFailureRange;                                  // +272
  Ptr<scene::sceneLookAt_s> lookat;                         // +276
  uint32_t disappointHunter;                                // +280 the hunt is being interrupted
  uint32_t addedExclusionZoneAroundPrey;                    // +284
  ml::mlVec exclusionZoneCentrePos;                         // +288
  uint32_t preyPoisonedFlagSet;                             // +300 the prey's body flag byte +1122 at the start
  uint32_t sweetsCreated;                                   // +304
  float initialEatTimer;                                    // +308
  Ptr<avatar::avatarInst_s> lifeSweet;                      // +312
  uint32_t preyKilled;                                      // +316 the prey was caught: its abilities and controller stay
  int32_t lastNode;                                         // +320 the sneak's last target node, -1 for none (not saved)
  uint32_t huntAlert;                                       // +324 the hunt alert's handle, -1 before it is sent
};

// entitySceneControlPinataHuntParams_s: what a hunt is made from.
struct entitySceneControlPinataHuntParams_s {
  scene::sceneControlObjParams_s base;
  Ptr<avatar::avatarInst_s> hunter;  // +208
  Ptr<avatar::avatarInst_s> prey;    // +212
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataHuntInst_s) == 328 && offsetof(entitySceneControlPinataHuntInst_s, hunter) == 160 && offsetof(entitySceneControlPinataHuntInst_s, killPosition) == 220);
static_assert(offsetof(entitySceneControlPinataHuntInst_s, mode) == 252 && offsetof(entitySceneControlPinataHuntInst_s, lookat) == 276 && offsetof(entitySceneControlPinataHuntInst_s, lifeSweet) == 312);
static_assert(sizeof(entitySceneControlPinataHuntParams_s) == 216);
#endif
static_assert(sizeof(entityScenePinataHuntHunterStats_s) == 68 && sizeof(entityScenePinataHuntPreyStats_s) == 20);

}  // namespace detip::native::entity::scenecontrol
