#pragma once

// entity state pinata concentrate, native: the concentrate state's instance and parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_concentrate.cpp; 200 and 320 bytes on the guest).

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// The bytes of the concentrate state's anim label.
inline constexpr uint32_t kConcentrateLabelSize = 32;

// entityStatePinataConcentrateMode_e.
inline constexpr uint32_t kConcentrateModeInit = 0;
inline constexpr uint32_t kConcentrateModeInto = 1;
inline constexpr uint32_t kConcentrateModeRunning = 2;
inline constexpr uint32_t kConcentrateModeWaitForEnd = 3;
inline constexpr uint32_t kConcentrateModeOutOf = 5;
inline constexpr uint32_t kConcentrateModeOutOfQuick = 6;
inline constexpr uint32_t kConcentrateModeDone = 7;

// entityStatePinataConcentrateInst_s (entityStatePinataConcentrateInst_Serialise).
struct entityStatePinataConcentrateInst_s {
  actor::actorStateInst_s state;                                    // +0x00
  char animLabel[kConcentrateLabelSize];                            // +0x80
  float loopTime;                                                   // +0xA0
  uint32_t useLoopTime;                                             // +0xA4
  int32_t waitForButton;                                            // +0xA8
  uint32_t waitForEnd;                                              // +0xAC
  uint32_t mustEndNow;                                              // +0xB0
  supportPinataActorStateButtonTransition_s standTransition;        // +0xB4
  supportPinataActorStateButtonTransition_s standQuickTransition;   // +0xB8
  uint32_t mode;                                                    // +0xBC entityStatePinataConcentrateMode_e
  uint32_t exitStateTransition;                                     // +0xC0
  uint32_t transitionId;                                            // +0xC4
};

// entityStatePinataConcentrateParams_s.
struct entityStatePinataConcentrateParams_s {
  actor::actorStateParams_s state;                                  // +0x000
  char animLabel[kConcentrateLabelSize];                            // +0x0C8
  float loopTime;                                                   // +0x0E8
  uint32_t useLoopTime;                                             // +0x0EC
  int32_t waitForButton;                                            // +0x0F0
  uint32_t waitForEnd;                                              // +0x0F4
  supportPinataActorStateTransitionDb_s transitionDb;               // +0x0F8
  supportPinataActorStateButtonTransition_s standTransition;        // +0x138
  uint8_t unknown_13C[4];                                           // +0x13C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataConcentrateInst_s) == 200 && offsetof(entityStatePinataConcentrateInst_s, mode) == 0xBC);
static_assert(sizeof(entityStatePinataConcentrateParams_s) == 320 && offsetof(entityStatePinataConcentrateParams_s, standTransition) == 0x138);
#endif

}  // namespace detip::native::entity
