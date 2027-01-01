#pragma once

// entity state pinata fight, native (stage 2): the fight state (class 80), two pinatas facing off, attacking, dodging
// and blocking until one wins (stage 1 game/entity/entity_state/entity_state_pinata/entity_state_pinata_fight.cpp and
// entity_state_pinata_fight/entity_state_pinata_fight_netsync.cpp). The state is 816 bytes on the guest, its
// parameters 336 (entityStatePinataFight meGetSize, 8241B7B0); offsets from entityStatePinataFightInst_Serialise
// (8241D358). The messages the fight answers are laid out here as its handler reads them.
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr for addresses, guest offsets in the comments and
// unknown_NN padding for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"
#include "game/obj/obj_types.h"
#include "game/pinataactor/pinataactor_types.h"
#include "ml/ml_types.h"

namespace detip::native::fx {

struct effectElectricity;  // the electric charge effect (game/fx/fx_types.h)

}  // namespace detip::native::fx

namespace detip::native::entity {

// entityStatePinataFightMode_e.
inline constexpr uint32_t kFightModeInit = 0;
inline constexpr uint32_t kFightModeInto = 1;
inline constexpr uint32_t kFightModeRun = 2;
inline constexpr uint32_t kFightModeOutOf = 3;
inline constexpr uint32_t kFightModeDone = 4;

// supportPinataFightState_e as retail numbers it: the beta's up to HitSmall (7), a state of its own at 8, the beta's
// plus one from Stand on.
inline constexpr int32_t kFightAttack = 1;
inline constexpr int32_t kFightDodge = 2;
inline constexpr int32_t kFightDodgeInto = 3;
inline constexpr int32_t kFightDodgeOutOf = 4;
inline constexpr int32_t kFightHitLarge = 5;
inline constexpr int32_t kFightHitMedium = 6;
inline constexpr int32_t kFightHitSmall = 7;
inline constexpr int32_t kFightRetail8 = 8;
inline constexpr int32_t kFightStand = 9;
inline constexpr int32_t kFightChargeUp = 10;
inline constexpr int32_t kFightDizzy = 11;
inline constexpr int32_t kFightWon = 12;
inline constexpr int32_t kFightLost = 13;
inline constexpr int32_t kFightOver = 14;
inline constexpr int32_t kFightHuntedCaught = 15;
inline constexpr int32_t kFightReceivedKOBlow = 17;
inline constexpr int32_t kFightScared = 18;
inline constexpr int32_t kFightNotRunning = 19;  // the answer of a fight that is not running

// The bytes of the electric texture's asset id text.
inline constexpr uint32_t kFightTextureAidSize = 128;

// entityStatePinataFightInst_s: the fight state (816 bytes on the guest).
struct entityStatePinataFightInst_s {
  actor::actorStateInst_s state;                               // +0x000
  int32_t fightState;                                          // +0x080 kFight*
  int32_t requiredState;                                       // +0x084
  int32_t nextState;                                           // +0x088
  int32_t prevState;                                           // +0x08C
  supportPinataActorStateButtonTransition_s standTransition;   // +0x090
  uint32_t exitStateTransition;                                // +0x094
  uint32_t mode;                                               // +0x098 kFightMode*
  float toAttackProb;                                          // +0x09C
  uint32_t flyingFighter;                                      // +0x0A0
  float hoverHeight;                                           // +0x0A4
  ml::mlVec targetPosition;                                    // +0x0A8 the opponent's position at the start
  char electricTexture[kFightTextureAidSize];                  // +0x0B4 assetId_s text
  Ptr<fx::effectElectricity> chargeEffect;                     // +0x134
  uint32_t isCaught;                                           // +0x138
  uint32_t notBlocking;                                        // +0x13C
  float attackDelay;                                           // +0x140
  uint32_t mustBlock;                                          // +0x144
  uint32_t mustTakeHit;                                        // +0x148
  uint32_t mustLoseNow;                                        // +0x14C
  uint32_t mustLoseAfterOneHitLarge;                           // +0x150
  uint32_t wasCharging;                                        // +0x154
  pinataactor::pinataactorLoadUnit_u bundles;                  // +0x158 the asset bundles of the fight's effects
};

// entityStatePinataFightParams_s: what a fight state is made from (336 bytes on the guest).
struct entityStatePinataFightParams_s {
  actor::actorStateParams_s state;                             // +0x000
  supportPinataActorStateButtonTransition_s standTransition;   // +0x0C8
  char electricTexture[kFightTextureAidSize];                  // +0x0CC
  uint8_t unknown_14C[4];                                      // +0x14C
};

// The fight's update message unpacked (objNetSyncGenericParams_s): the mode and the fight state after the generic
// head.
struct entityStatePinataFightNetSyncUpdateParams_s {
  uint8_t unknown_00[12];
  uint32_t mode;        // +0x0C
  int32_t fightState;   // +0x10
};

// The messages the fight's handler reads (objMsg_e; names proposed). Each starts with the obj module's header.

// 160, 316 and 317: an avatar gone.
struct entityMsgFightAvatarGone_s {
  obj::objMsg_s msg;
  Ptr<avatar::avatarInst_s> avatar;
};

// 467: a projectile hit: whether it counts, the target, the projectile, the hit's position and normal.
struct entityMsgFightProjectileHit_s {
  obj::objMsg_s msg;
  uint32_t counts;
  Ptr<avatar::avatarInst_s> target;
  Ptr<avatar::avatarInst_s> projectile;
  Ptr<const ml::mlVec> position;
  Ptr<const ml::mlVec> normal;
};

// 469 (the fight state wanted) and 470 (the fight state asked, answered at +4).
struct entityMsgFightState_s {
  obj::objMsg_s msg;
  int32_t fightState;
};

// 471 (set), 472 (added to) and 473 (asked, answered at +4): the attack probability.
struct entityMsgFightAttackProb_s {
  obj::objMsg_s msg;
  float probability;
};

// 480: the target position asked, answered at +4.
struct entityMsgFightTargetPosition_s {
  obj::objMsg_s msg;
  ml::mlVec position;
};

// 583: the forced outcomes set.
struct entityMsgFightOutcome_s {
  obj::objMsg_s msg;
  uint32_t mustBlock;
  uint32_t mustTakeHit;
  uint32_t mustLoseNow;
  uint32_t mustLoseAfterOneHitLarge;
};

static_assert(sizeof(entityStatePinataFightNetSyncUpdateParams_s) == 0x14 && sizeof(entityMsgFightTargetPosition_s) == 16 && sizeof(entityMsgFightOutcome_s) == 20);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataFightInst_s) == 816 && offsetof(entityStatePinataFightInst_s, electricTexture) == 0xB4);
static_assert(offsetof(entityStatePinataFightInst_s, chargeEffect) == 0x134 && offsetof(entityStatePinataFightInst_s, bundles) == 0x158);
static_assert(sizeof(entityStatePinataFightParams_s) == 336 && offsetof(entityStatePinataFightParams_s, electricTexture) == 0xCC);
static_assert(sizeof(entityMsgFightProjectileHit_s) == 24);
#endif

}  // namespace detip::native::entity
