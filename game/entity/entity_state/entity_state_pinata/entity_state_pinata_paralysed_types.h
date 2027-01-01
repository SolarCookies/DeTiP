#pragma once

// entity state pinata paralysed, native: the paralysed state's instance and parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_paralysed.cpp; 152 and 208 bytes on the guest, the
// sizes of the give drugs state, whose size getter the class shares).

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// paralysed_Mode_e.
inline constexpr uint32_t kParalysedModeInit = 0;
inline constexpr uint32_t kParalysedModeInto = 1;
inline constexpr uint32_t kParalysedModeFreeze = 2;
inline constexpr uint32_t kParalysedModeFrozen = 3;
inline constexpr uint32_t kParalysedModeThaw = 4;
inline constexpr uint32_t kParalysedModeOutOf = 5;

// entityStatePinataParalysedOwnParams_s: how long the paralysis lasts and the location the stand needs
// (entityStatePinataParalysedOwnParams_Serialise; 8 bytes). The serialiser saves the duration as a float, the state
// reads it as a whole number of seconds; the native field keeps the word as the state reads it.
struct entityStatePinataParalysedOwnParams_s {
  int32_t duration;
  supportPinataActorStateLocation_s swimTransition;
};

// entityStatePinataParalysedInst_s (entityStatePinataParalysedInst_Serialise).
struct entityStatePinataParalysedInst_s {
  actor::actorStateInst_s state;                    // +0x00
  uint32_t mode;                                    // +0x80 paralysed_Mode_e
  uint32_t exitStateTransition;                     // +0x84
  float timer;                                      // +0x88
  uint32_t effect;                                  // +0x8C the paralysing emitter's reference, -1 for none
  entityStatePinataParalysedOwnParams_s ownParams;  // +0x90
};

// entityStatePinataParalysedParams_s.
struct entityStatePinataParalysedParams_s {
  actor::actorStateParams_s state;                  // +0x00
  entityStatePinataParalysedOwnParams_s ownParams;  // +0xC8
};

static_assert(sizeof(entityStatePinataParalysedOwnParams_s) == 8);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataParalysedInst_s) == 152 && sizeof(entityStatePinataParalysedParams_s) == 208);
#endif

}  // namespace detip::native::entity
