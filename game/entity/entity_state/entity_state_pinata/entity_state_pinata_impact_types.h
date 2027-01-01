#pragma once

// entity state pinata impact, native (stage 2): the impact state (class 87), a pinata hit from above squashed by a
// scale effect along a spline, kicking up dust and recovering (stage 1 game/entity/entity_state/entity_state_pinata/
// entity_state_pinata_impact.cpp). The state is 336 bytes on the guest, its parameters 368 (entityStatePinataImpact
// meGetSize, 82422BD8); offsets from entityStatePinataImpactInst_Serialise (82423560) and
// entityStatePinataImpactParamsOwn_Serialise (82423928).
//
// Same conventions as game/actor/actor_types.h: guest field order, guest offsets in the comments and unknown_NN padding
// for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity {

// impact_Mode_e.
inline constexpr uint32_t kImpactModeInto = 1;
inline constexpr uint32_t kImpactModeSquash = 2;
inline constexpr uint32_t kImpactModeRecover = 3;
inline constexpr uint32_t kImpactModeHold = 4;
inline constexpr uint32_t kImpactModeOutOf = 5;

// The scale effect's spline keys and the bytes of the dust effect's asset id text.
inline constexpr uint32_t kImpactScaleKeys = 3;
inline constexpr uint32_t kImpactDustAidSize = 128;

// entityStatePinataImpactParamsOwn_s: the impact's own parameters, copied into the state (156 bytes).
struct entityStatePinataImpactParamsOwn_s {
  supportPinataActorStateStand_s standTransition;  // +0x00
  float scaleYControlPoints[kImpactScaleKeys];     // +0x0C the scale effect's spline (Catmull-Rom)
  char dustFXAid[kImpactDustAidSize];              // +0x18 the dust effect's asset id text
  int32_t numEmitters;                             // +0x98 the most dust puffs, for the highest fall
};

// entityStatePinataImpactInst_s: the impact state (336 bytes on the guest).
struct entityStatePinataImpactInst_s {
  actor::actorStateInst_s state;              // +0x000
  ml::mlVec originalScaleVec;                 // +0x080 the avatar's scale when the impact began
  uint32_t mode;                              // +0x08C kImpactMode*
  float timer;                                // +0x090 the scale effect's time left
  float duration;                             // +0x094 the scale effect's length
  int32_t animLabelIndex;                     // +0x098 the impact anim's label: 0 none, 1 "dizzy", 2 "stand"
  float startHeight;                          // +0x09C the avatar's height when the state began
  float fallHeight;                           // +0x0A0
  int32_t numOfAnims;                         // +0x0A4
  int32_t animationCounter;                   // +0x0A8 the random choice's cursor
  int32_t animationNumber;                    // +0x0AC
  entityStatePinataImpactParamsOwn_s params;  // +0x0B0
  uint8_t unknown_14C[4];                     // +0x14C
};

// entityStatePinataImpactParams_s: what an impact state is made from (368 bytes on the guest).
struct entityStatePinataImpactParams_s {
  actor::actorStateParams_s state;            // +0x000
  entityStatePinataImpactParamsOwn_s own;     // +0x0C8
  float durationMin;                          // +0x164
  float durationMax;                          // +0x168
  uint8_t unknown_16C[4];                     // +0x16C
};

// The impact's update message unpacked (objNetSyncGenericParams_s): the mode after the generic head.
struct entityStatePinataImpactNetSyncUpdateParams_s {
  uint8_t unknown_00[12];
  uint32_t mode;  // +0x0C
};

static_assert(sizeof(entityStatePinataImpactParamsOwn_s) == 156 && offsetof(entityStatePinataImpactParamsOwn_s, numEmitters) == 0x98);
static_assert(sizeof(entityStatePinataImpactNetSyncUpdateParams_s) == 16);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataImpactInst_s) == 336 && offsetof(entityStatePinataImpactInst_s, params) == 0xB0);
static_assert(sizeof(entityStatePinataImpactParams_s) == 368 && offsetof(entityStatePinataImpactParams_s, durationMin) == 0x164);
#endif

}  // namespace detip::native::entity
