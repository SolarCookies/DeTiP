#pragma once

// entity state pinata produce ready, native (stage 2): the produce ready state (class 107), an anim to stand state of
// an animal ready to give its produce. Offsets from entityStatePinataProduceReadyInst_Serialise (8242C240); 240 bytes
// on the guest, its parameters the anim to stand state's 336 (meGetSize, 8242BF88).

#include <cstddef>
#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"

namespace detip::native::entity {

// entityStatePinataProduceReadyInst_s: the produce ready state (240 bytes on the guest).
struct entityStatePinataProduceReadyInst_s {
  entityStatePinataAnim2StandInst_s anim2Stand;  // +0x00 (232 bytes)
  uint32_t setShapesOn;                          // +0xE8 the producer has been switched off
  uint32_t gameEvent;                            // +0xEC the game event the state started, -1 for none (not saved)
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataProduceReadyInst_s) == 240);
#endif

}  // namespace detip::native::entity
