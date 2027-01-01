#pragma once

// entity pinata turn state, native: its instance and parameters (stage 1 game/entity/entity_state/entity_state_pinata/
// entity_state_pinata_turn.cpp; entityStatePinataTurnInst_Serialise gives the instance 176 bytes, the class's size
// getter, shared with bifPartPerchPath, the parameters 208). Guest offsets in the comments.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::scene {

struct sceneLookAt_s;  // a look at point of the scene (game/scene/scene_control_types.h)

}  // namespace detip::native::scene

namespace detip::native::entity {

// entityStatePinataTurnInst_s: a turn state (176 bytes on the guest).
struct entityStatePinataTurnInst_s {
  actor::actorStateInst_s state;                              // +0x00
  uint32_t exitStateTransition;                               // +0x80
  int32_t mode;                                               // +0x84 turn_Mode_e, 1 to 7
  int32_t direction;                                          // +0x88 0 none, 1 left, 2 right
  float desiredYaw;                                           // +0x8C
  Ptr<scene::sceneLookAt_s> lookAt;                           // +0x90 where the turning pinata looks, null for none
  supportPinataActorStateButtonTransition_s standTransition;  // +0x94
  float turnToleranceRads;                                    // +0x98
  float turnRate;                                             // +0x9C
  float slowdown;                                             // +0xA0
  float defaultSlowdown;                                      // +0xA4
  uint32_t playMateMinigameTurnAnims;                         // +0xA8
  uint8_t unknown_AC[4];                                      // +0xAC
};

// entityStatePinataTurnParams_s: what a turn state is made from (208 bytes on the guest).
struct entityStatePinataTurnParams_s {
  actor::actorStateParams_s state;                            // +0x00
  supportPinataActorStateButtonTransition_s standTransition;  // +0xC8
  float turnTolerance;                                        // +0xCC
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataTurnInst_s) == 176 && offsetof(entityStatePinataTurnInst_s, lookAt) == 0x90 && offsetof(entityStatePinataTurnInst_s, playMateMinigameTurnAnims) == 0xA8);
static_assert(sizeof(entityStatePinataTurnParams_s) == 208);
#endif

}  // namespace detip::native::entity
