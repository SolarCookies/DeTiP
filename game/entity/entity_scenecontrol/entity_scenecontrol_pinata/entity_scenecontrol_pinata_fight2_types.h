#pragma once

// entity_scenecontrol_pinata_fight2, native: the pinata fight scene controller's structures (its main file and its
// fight2/ files): the two fighters, their projectile bundle load units, the fight's stage, rounds, results,
// sounds and lights (1624 bytes on the guest, as its serialiser gives it), what it is made from (352 bytes), and what
// the create message of a fight made on another box unpacks into (96 bytes).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/asset/asset_types.h"
#include "game/avatar/avatar_types.h"
#include "game/obj/obj_types.h"
#include "game/scene/scene_control_types.h"

namespace detip::native::scene {

struct scenePinataFoodSource_s;  // a food source (game/scene)

}  // namespace detip::native::scene

namespace detip::native::support {

struct supportPinataStage_s;  // the stage between two actors (stage 1 game/support, 136 bytes)

}  // namespace detip::native::support

namespace detip::native::entity::scenecontrol {

struct entitySceneControlPinataFightAudienceInst_s;  // the fight's audience (entity_scenecontrol_pinata_fightaudience_types.h)

// The bytes of the fight's sound cue names.
inline constexpr uint32_t kFightCueNameSize = 128;

// entitySceneControlPinataFightInstFighter_s: one fighter (20 bytes, entitySceneControlPinataFightInstFighter_Serialise).
// trampleMask keeps the strategy's trample mask (its controller word, +4956 of the animal strategy) while the fight
// holds it; the two hit bodge fields are the net sync's interrupt step and the fight state it gives back.
struct entitySceneControlPinataFightInstFighter_s {
  Ptr<avatar::avatarInst_s> actor;        // +0x00
  uint32_t trampleMask;                   // +0x04
  Ptr<avatar::avatarInst_s> alertTarget;  // +0x08 the fighter as the fight event's alert knows it
  uint32_t hitBodgeMode;                  // +0x0C 0, 1 or 2 (entityScenecontrolPinataFight2NetSyncCheckInterrupts)
  int32_t hitBodgeFightState;             // +0x10
};

// The fight's modes (entitySceneControlPinataFight2SetMode).
enum entitySceneControlPinataFight2Mode_e : uint32_t {
  kFightModeStart = 0,
  kFightModeApproach = 1,
  kFightModeFaceOff = 2,
  kFightModeMoveToStage = 3,
  kFightModeSetUpStage = 4,
  kFightModeWalkToStage = 5,
  kFightModeLoadAndTaunt = 6,
  kFightModeTaunted = 7,
  kFightModeRoundOne = 8,
  kFightModeNextRound = 9,
  kFightModeReady = 10,
  kFightModeFight = 11,
  kFightModeRoundOver = 12,
  kFightModeFightOver = 13,
  kFightModeLoserFalls = 14,
  kFightModeLoserDown = 15,
  kFightModeWinnerCheers = 16,
  kFightModeResults = 17,
  kFightModeCleanUp = 18,
  kFightModeAbort = 19,
  kFightModeDistracted = 20,
};

// entitySceneControlPinataFight2Inst_s: the fight.
struct entitySceneControlPinataFight2Inst_s {
  scene::sceneControlObjInst_s base;
  entitySceneControlPinataFightInstFighter_s fighter[2];          // +0x0A0
  asset::assetDbPackageManagerLoadUnit_s projectileLoadUnit[2];   // +0x0C8 each fighter's projectile bundles
  uint32_t mode;                                                  // +0x478 entitySceneControlPinataFight2Mode_e
  Ptr<support::supportPinataStage_s> stage;                       // +0x47C made again on a read
  float timer;                                                    // +0x480 the taunt and result timer
  uint32_t currentRound;                                          // +0x484
  uint32_t numRounds;                                             // +0x488
  uint32_t roundWinners[3];                                       // +0x48C the fighter whose round it is
  uint32_t numAttacksPerCurrentRound;                             // +0x498
  uint32_t eventualWinner;                                        // +0x49C the fighter the draw favoured
  uint32_t doneLastAttackForRound;                                // +0x4A0
  uint32_t roundIsWon;                                            // +0x4A4
  uint32_t forceAnimalsToMove;                                    // +0x4A8 the fight is over by attacks
  uint32_t winningFighter;                                        // +0x4AC 0 or 1
  uint32_t losingFighter;                                         // +0x4B0
  Ptr<avatar::avatarInst_s> loser;                                // +0x4B4 the fighter that left last
  char soundCue[kFightCueNameSize];                               // +0x4B8 the cue of a refusal and of the win
  int32_t nextStrategy;                                           // +0x538 the winner's reward selector
  Ptr<scene::scenePinataFoodSource_s> foodSource;                 // +0x53C taken from the loser
  Ptr<entitySceneControlPinataFightAudienceInst_s> audienceController;  // +0x540
  uint32_t alertHandle;                                           // +0x544 the fight event's ui scene, -1 for none
  uint32_t triggeredAlert;                                        // +0x548
  uint32_t randomSeed;                                            // +0x54C
  uint32_t numRandomNumbers;                                      // +0x550
  uint32_t thrownFirstProjectile;                                 // +0x554
  Ptr<avatar::avatarInst_s> distractionActor;                     // +0x558 also the mandrill tune's source
  uint32_t failedConstructor;                                     // +0x55C the script said nothing happens
  int32_t lights[2];                                              // +0x560 the fighters' point lights, -1 for none
  uint32_t startedFightTune;                                      // +0x568
  uint32_t startedMandrillTune;                                   // +0x56C
  char interruptCue[kFightCueNameSize];                           // +0x570
  scene::sceneSfxUnit_s mandrillSfx;                              // +0x5F0 the mandrill tune's sound
  float drawTimer;                                                // +0x644 the fight is called off when it runs out
  uint32_t aborted;                                               // +0x648
  uint32_t doneFinalBlow;                                         // +0x64C
  uint32_t lastAttackScoredHit;                                   // +0x650
  uint8_t unknown_654[4];
};

// entitySceneControlPinataFight2Params_s: what a fight is made from: its two fighters, its sound cue and the winner's
// reward selector.
struct entitySceneControlPinataFight2Params_s {
  scene::sceneControlObjParams_s base;
  Ptr<avatar::avatarInst_s> first;      // +0xD0
  Ptr<avatar::avatarInst_s> second;     // +0xD4
  char soundCue[kFightCueNameSize];     // +0xD8
  int32_t nextStrategy;                 // +0x158
  uint8_t unknown_15C[4];
};

// What the create message of a fight another box made unpacks into: the scene controller's create params, the two
// fighters' game ids and the fight's packed mode.
struct entitySceneControlPinataFight2NetSyncCreateParams_s {
  scene::sceneControlNetSyncCreateParams_s base;
  uint8_t unknown_30[6];
  obj::gameIdComplete_s first;          // +0x36
  obj::gameIdComplete_s second;         // +0x3C
  uint8_t unknown_42[10];
  uint32_t mode;                        // +0x4C
  uint8_t unknown_50[16];
};

#if DETIP_NATIVE_POINTER_BITS == 32
// The load units are the asset module's native ones, whose size is not the guest's 472 bytes even in this mode (their
// section load unit is native), so the fields after them are checked from the mode (+1144 on the guest).
using fight2_s = entitySceneControlPinataFight2Inst_s;
inline constexpr size_t kFight2Mode = offsetof(fight2_s, mode);
static_assert(sizeof(entitySceneControlPinataFightInstFighter_s) == 20 && offsetof(fight2_s, projectileLoadUnit) == 200);
static_assert(kFight2Mode == 200 + 2 * sizeof(asset::assetDbPackageManagerLoadUnit_s) && sizeof(fight2_s) - kFight2Mode == 1624 - 1144);
static_assert(offsetof(fight2_s, loser) - kFight2Mode == 1204 - 1144 && offsetof(fight2_s, nextStrategy) - kFight2Mode == 1336 - 1144 && offsetof(fight2_s, distractionActor) - kFight2Mode == 1368 - 1144);
static_assert(offsetof(fight2_s, lights) - kFight2Mode == 1376 - 1144 && offsetof(fight2_s, interruptCue) - kFight2Mode == 1392 - 1144 && offsetof(fight2_s, mandrillSfx) - kFight2Mode == 1520 - 1144);
static_assert(offsetof(fight2_s, drawTimer) - kFight2Mode == 1604 - 1144 && offsetof(fight2_s, lastAttackScoredHit) - kFight2Mode == 1616 - 1144);
static_assert(sizeof(entitySceneControlPinataFight2Params_s) == 352 && offsetof(entitySceneControlPinataFight2Params_s, soundCue) == 216 && offsetof(entitySceneControlPinataFight2Params_s, nextStrategy) == 344);
static_assert(sizeof(entitySceneControlPinataFight2NetSyncCreateParams_s) == 96 && offsetof(entitySceneControlPinataFight2NetSyncCreateParams_s, first) == 54 && offsetof(entitySceneControlPinataFight2NetSyncCreateParams_s, mode) == 76);
#endif

}  // namespace detip::native::entity::scenecontrol
