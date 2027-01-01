#pragma once

// entity pinata strafe state, native: its instance and parameters (stage 1 game/entity/entity_state/entity_state_pinata/
// entity_state_pinata_strafe.cpp; entityStatePinataStrafeInst_Serialise gives the instance 160 bytes, the class's
// size getter, shared with entitySceneControlPinataLive, the parameters 208). Guest offsets in the comments.

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// entityStatePinataStrafeInst_s: a strafe state (160 bytes on the guest).
struct entityStatePinataStrafeInst_s {
  actor::actorStateInst_s state;                              // +0x00
  uint32_t exitStateTransition;                               // +0x80
  int32_t mode;                                               // +0x84 strafe_Mode_e, 1 to 9
  int32_t direction;                                          // +0x88 strafe_Direction_e: 1 left, 2 right, 3 forward, 4 back
  float maxSpeed;                                             // +0x8C
  float blendWalk;                                            // +0x90
  float blendSidestep;                                        // +0x94
  supportPinataActorStateButtonTransition_s standTransition;  // +0x98
  float slowdown;                                             // +0x9C
};

// entityStatePinataStrafeParams_s: what a strafe state is made from (208 bytes on the guest).
struct entityStatePinataStrafeParams_s {
  actor::actorStateParams_s state;                            // +0x00
  supportPinataActorStateButtonTransition_s standTransition;  // +0xC8
  uint8_t unknown_CC[4];                                      // +0xCC
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataStrafeInst_s) == 160 && offsetof(entityStatePinataStrafeInst_s, standTransition) == 0x98);
static_assert(sizeof(entityStatePinataStrafeParams_s) == 208);
#endif

}  // namespace detip::native::entity
