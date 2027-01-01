#pragma once

// entity pinata stand state, native: its instance and parameters (stage 1 game/entity/entity_state/entity_state_pinata/
// entity_state_pinata_stand.cpp; entityStatePinataStandInst_Serialise gives the instance 200 bytes, meGetSize the
// parameters 256). Guest offsets in the comments.

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// The bytes of the stand's anim label (and of the parameters' stand anim name).
inline constexpr uint32_t kStandLabelSize = 32;

// entityStatePinataStandInst_s: a stand state (200 bytes on the guest).
struct entityStatePinataStandInst_s {
  actor::actorStateInst_s state;                      // +0x00
  uint32_t movementType;                              // +0x80 statsActorMovementType_e, from the parameters
  uint32_t loopSfxPlaying;                            // +0x84 the standloop sound is playing
  int32_t mode;                                       // +0x88 1 into, 2 standing, 3 out of, 4 leave, 5 done
  char animLabel[kStandLabelSize];                    // +0x8C
  int32_t numAnims;                                   // +0xAC the numbered stand anims of the label, -1 for none
  int32_t animCounter;                                // +0xB0 the random anim cursor
  int32_t animIndex;                                  // +0xB4 which of the label's anims plays
  uint32_t exitStateTransition;                       // +0xB8 supportPinataActorStateTransition_e
  supportPinataActorStateWalk_s walkTransition;       // +0xBC
  supportPinataActorStateTiptoe_s tiptoeTransition;   // +0xC4
};

// entityStatePinataStandParams_s: what a stand state is made from (256 bytes on the guest).
struct entityStatePinataStandParams_s {
  actor::actorStateParams_s state;                    // +0x00
  uint32_t movementType;                              // +0xC8
  char standAnim[kStandLabelSize];                    // +0xCC
  supportPinataActorStateWalk_s walkTransition;       // +0xEC
  uint8_t unknown_F4[4];                              // +0xF4
  supportPinataActorStateTiptoe_s tiptoeTransition;   // +0xF8
  uint8_t unknown_FC[4];                              // +0xFC
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataStandInst_s) == 200 && offsetof(entityStatePinataStandInst_s, animLabel) == 0x8C && offsetof(entityStatePinataStandInst_s, walkTransition) == 0xBC);
static_assert(sizeof(entityStatePinataStandParams_s) == 256 && offsetof(entityStatePinataStandParams_s, walkTransition) == 236 && offsetof(entityStatePinataStandParams_s, tiptoeTransition) == 248);
#endif

}  // namespace detip::native::entity
