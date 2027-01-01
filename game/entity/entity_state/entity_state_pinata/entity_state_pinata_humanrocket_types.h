#pragma once

// entity state pinata human rocket, native: the human rocket state's instance and parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_humanrocket.cpp; 136 and 232 bytes on the guest).

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// humanrocket_Mode_e.
inline constexpr uint32_t kHumanRocketModeInit = 0;
inline constexpr uint32_t kHumanRocketModeHit = 1;
inline constexpr uint32_t kHumanRocketModeFly = 2;

// entityStatePinataHumanRocketInst_s (entityStatePinataHumanRocketInst_Serialise).
struct entityStatePinataHumanRocketInst_s {
  actor::actorStateInst_s state;  // +0x00
  uint32_t exitStateTransition;   // +0x80
  uint32_t mode;                  // +0x84 humanrocket_Mode_e
};

// entityStatePinataHumanRocketParams_s: the state's parameters, none of its own read (the class starts from the anim to
// stand state's table).
struct entityStatePinataHumanRocketParams_s {
  actor::actorStateParams_s state;  // +0x00
  uint8_t unknown_C8[32];           // +0xC8
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataHumanRocketInst_s) == 136 && sizeof(entityStatePinataHumanRocketParams_s) == 232);
#endif

}  // namespace detip::native::entity
