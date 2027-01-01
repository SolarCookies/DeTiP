#pragma once

// entity_scenecontrol_pinata_attack, native: the pinata attack scene controller's instance (1320 bytes on the guest)
// and parameters (352 bytes): two fighters, their bundles, the stage they fight on and the fight's running state.
// Names follow entitySceneControlPinataAttackInst_Serialise and entitySceneControlPinataAttackFighter_Serialise.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/scene/scene_control_types.h"
#include "game/scene/scene_fwd.h"

namespace detip::native::scene {

struct scenePinataFoodSource_s;  // a food source (game/scene)

}  // namespace detip::native::scene

namespace detip::native::support {

struct supportPinataStage_s;  // the place two animals fight on (entity_scenecontrol_pinata_hunt_pending.h)

}  // namespace detip::native::support

namespace detip::native::entity::scenecontrol {

// The bytes of the fight's name (also its cheer's sound cue).
inline constexpr uint32_t kAttackNameSize = 128;

// entitySceneControlPinataAttackFighter_s: one fighter (12 bytes): its actor, the trample mask taken over from its
// strategy for the fight, and the target of its alert.
struct entitySceneControlPinataAttackFighter_s {
  Ptr<avatar::avatarInst_s> actor;          // +0
  int32_t trampleMask;                      // +4
  Ptr<avatar::avatarInst_s> alertTarget;    // +8
};

// entitySceneControlPinataAttackInst_s: the attack controller.
struct entitySceneControlPinataAttackInst_s {
  scene::sceneControlObjInst_s base;
  entitySceneControlPinataAttackFighter_s fighter[2];          // +0xA0 the attacker, then the victim
  asset::assetDbPackageManagerLoadUnit_s bundles[2];           // +0xB8 each fighter's bundles (472 bytes each on the guest)
  uint32_t mode;                                               // +1128
  Ptr<support::supportPinataStage_s> stage;                    // +1132 an entry of 36 bytes per fighter
  float timer;                                                 // +1136 a wait, counted down by the first fighter's step
  float index1AttackProb;                                      // +1140 the share of attacks the first fighter makes
  uint32_t resetFightProb;                                     // +1144 the fight turned one sided
  uint32_t blockDetected;                                      // +1148 a fighter gave up and fixed the attack chance
  uint32_t attackCountDown;                                    // +1152 the rounds left; 0 stops the fight
  uint32_t winningFighter;                                     // +1156 by fighter index
  uint32_t losingFighter;                                      // +1160
  char name[kAttackNameSize];                                  // +1164 from the params, also the cheer's sound cue
  uint32_t nextStrategy;                                       // +1292 1141 keeps the loser's food source and the winner's mood
  Ptr<scene::scenePinataFoodSource_s> foodSource;              // +1296 the loser's food source after the fight
  uint32_t alertHandle;                                        // +1300 the fight's game alert, -1 for none
  uint32_t triggeredAlert;                                     // +1304 the fight event still has to be sent with the winner
  uint32_t startedFightMusic;                                  // +1308 the ambient tune plays its fight event
  float drawTimer;                                             // +1312 the fight ends in a draw when it runs out
  uint32_t scripted;                                           // +1316 the fight follows a script
};

// entitySceneControlPinataAttackParams_s: what an attack is made from.
struct entitySceneControlPinataAttackParams_s {
  scene::sceneControlObjParams_s base;
  Ptr<avatar::avatarInst_s> attacker;  // +208
  Ptr<avatar::avatarInst_s> victim;    // +212
  char name[kAttackNameSize];          // +216
  uint32_t scripted;                   // +344
  uint32_t nextStrategy;               // +348
};

// The native load unit is not the guest's 472 bytes, so only the fields before the bundles keep the guest's offsets.
#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entitySceneControlPinataAttackFighter_s) == 12);
static_assert(offsetof(entitySceneControlPinataAttackInst_s, fighter) == 0xA0 && offsetof(entitySceneControlPinataAttackInst_s, bundles) == 0xB8);
static_assert(sizeof(entitySceneControlPinataAttackParams_s) == 352 && offsetof(entitySceneControlPinataAttackParams_s, name) == 216 && offsetof(entitySceneControlPinataAttackParams_s, scripted) == 344);
#endif

}  // namespace detip::native::entity::scenecontrol
