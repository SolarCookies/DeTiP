#pragma once

// entity pinata walk state, native: its instance and parameters (stage 1 game/entity/entity_state/entity_state_pinata/
// entity_state_pinata_walk.cpp; meGetSize gives the instance 248 bytes and the parameters 424). Guest offsets in the
// comments.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/anim/anim_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// The walk's anims: three per movement style (statsActorMovementStyle_e, 2 the walk and 3 the run), the anim into the
// style, its moving anim and the anim out of it, each an anim table entry or null.
inline constexpr uint32_t kWalkStyles = 4;
inline constexpr uint32_t kWalkAnimInto = 0;
inline constexpr uint32_t kWalkAnimMove = 1;
inline constexpr uint32_t kWalkAnimOutOf = 2;
inline constexpr uint32_t kWalkAnimsPerStyle = 3;

// The bytes of the walk and run anim names of the parameters.
inline constexpr uint32_t kWalkAnimNameSize = 32;

// entityStatePinataWalkInst_s: a walk state (248 bytes on the guest).
struct entityStatePinataWalkInst_s {
  actor::actorStateInst_s state;                                                 // +0x00
  uint32_t exitStateTransition;                                                  // +0x80
  uint32_t isLeaping;                                                            // +0x84 also set by a turning initial action
  uint32_t movementType;                                                         // +0x88 statsActorMovementType_e
  uint32_t currentAnimStyle;                                                     // +0x8C the style whose anim plays
  uint32_t wantedAnimStyle;                                                      // +0x90 the style the urgency picked
  Ptr<const anim::animTableEntry_s> anims[kWalkStyles][kWalkAnimsPerStyle];      // +0x94
  uint32_t playingSfx;                                                           // +0xC4 the walkloop sound is playing
  uint32_t moveUsingCurrentYaw;                                                  // +0xC8
  float changeAnimTimer;                                                         // +0xCC
  float maxSpeed;                                                                // +0xD0
  float turnRate;                                                                // +0xD4
  float slowdownFactor;                                                          // +0xD8 the carrot on a stick test's
  int32_t mode;                                                                  // +0xDC 1 to 9
  int32_t requiredState;                                                         // +0xE0
  supportPinataActorStateStand_s standTransition;                                // +0xE4
  supportPinataActorStateTiptoe_s tiptoeTransition;                              // +0xF0
  uint8_t loadBalanceKey;                                                        // +0xF4 the ticks the probe runs on, of eight
  uint8_t unknown_F5[3];                                                         // +0xF5
};

// entityStatePinataWalkParams_s: what a walk state is made from (424 bytes on the guest).
struct entityStatePinataWalkParams_s {
  actor::actorStateParams_s state;                     // +0x000
  char walkAnim[kWalkAnimNameSize];                    // +0x0C8
  char runAnim[kWalkAnimNameSize];                     // +0x0E8
  uint8_t unknown_108[0x80];                           // +0x108
  supportPinataActorStateStand_s standTransition;      // +0x188
  uint8_t unknown_194[4];                              // +0x194
  supportPinataActorStateTiptoe_s tiptoeTransition;    // +0x198
  uint8_t unknown_19C[4];                              // +0x19C
  uint32_t moveUsingCurrentYaw;                        // +0x1A0
  uint32_t movementType;                               // +0x1A4
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataWalkInst_s) == 248 && offsetof(entityStatePinataWalkInst_s, anims) == 0x94 && offsetof(entityStatePinataWalkInst_s, playingSfx) == 0xC4);
static_assert(offsetof(entityStatePinataWalkInst_s, mode) == 0xDC && offsetof(entityStatePinataWalkInst_s, standTransition) == 0xE4 && offsetof(entityStatePinataWalkInst_s, loadBalanceKey) == 0xF4);
static_assert(sizeof(entityStatePinataWalkParams_s) == 424 && offsetof(entityStatePinataWalkParams_s, standTransition) == 392 && offsetof(entityStatePinataWalkParams_s, movementType) == 420);
#endif

}  // namespace detip::native::entity
