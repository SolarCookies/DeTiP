#pragma once

// entity pinata tiptoe state, native: its instance and parameters (stage 1 game/entity/entity_state/entity_state_pinata/
// entity_state_pinata_tiptoe.cpp; meGetSize gives the instance 176 bytes and the parameters 256). Guest offsets in the
// comments.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/anim/anim_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// The bytes of the parameters' tiptoe anim name.
inline constexpr uint32_t kTiptoeAnimNameSize = 32;

// entityStatePinataTiptoeInst_s: a tiptoe state (176 bytes on the guest).
struct entityStatePinataTiptoeInst_s {
  actor::actorStateInst_s state;                     // +0x00
  uint32_t exitStateTransition;                      // +0x80
  Ptr<const anim::animTableEntry_s> tiptoeAnim;      // +0x84 the step anim
  Ptr<const anim::animTableEntry_s> swimslowAnim;    // +0x88 the fast step anim (under water), else the step anim
  float defaultSpeed;                                // +0x8C the speed of an anim rate of 1 (the speed divisor)
  float animSpeedMin;                                // +0x90
  float animSpeedMax;                                // +0x94
  int32_t subState;                                  // +0x98 1 into, 2 move, 3 step, 4 fast step, 5 out of, 6 done
  supportPinataActorStateStand_s standTransition;    // +0x9C
  supportPinataActorStateWalk_s walkTransition;      // +0xA8
};

// entityStatePinataTiptoeParams_s: what a tiptoe state is made from (256 bytes on the guest).
struct entityStatePinataTiptoeParams_s {
  actor::actorStateParams_s state;                   // +0x00
  char tiptoeAnim[kTiptoeAnimNameSize];              // +0xC8
  supportPinataActorStateStand_s standTransition;    // +0xE8
  supportPinataActorStateWalk_s walkTransition;      // +0xF4
  uint8_t unknown_FC[4];                             // +0xFC
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataTiptoeInst_s) == 176 && offsetof(entityStatePinataTiptoeInst_s, subState) == 0x98 && offsetof(entityStatePinataTiptoeInst_s, walkTransition) == 0xA8);
static_assert(sizeof(entityStatePinataTiptoeParams_s) == 256 && offsetof(entityStatePinataTiptoeParams_s, standTransition) == 232);
#endif

}  // namespace detip::native::entity
