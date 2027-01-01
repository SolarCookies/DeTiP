#pragma once

// entity state pinata give drugs, native: the give drugs state's instance and parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_givedrugs.cpp; 152 and 208 bytes on the guest).

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// givedrugs_Mode_e.
inline constexpr uint32_t kGiveDrugsModeInit = 0;
inline constexpr uint32_t kGiveDrugsModeDrugsOut = 1;
inline constexpr uint32_t kGiveDrugsModeLoadSpoon = 2;
inline constexpr uint32_t kGiveDrugsModeFire = 3;
inline constexpr uint32_t kGiveDrugsModeDrugsAway = 4;
inline constexpr uint32_t kGiveDrugsModeOutOf = 5;
inline constexpr uint32_t kGiveDrugsModeDone = 6;

// entityStatePinataGiveDrugsInst_s (entityStatePinataGiveDrugsInst_Serialise).
struct entityStatePinataGiveDrugsInst_s {
  actor::actorStateInst_s state;                                   // +0x00
  uint32_t exitStateTransition;                                    // +0x80 supportPinataActorStateTransition_e
  uint32_t mode;                                                   // +0x84 givedrugs_Mode_e
  int32_t drugCount;                                               // +0x88 shots left
  supportPinataActorStateButtonTransition_s standTransition;       // +0x8C
  supportPinataActorStateButtonTransition_s standQuickTransition;  // +0x90
  uint8_t unknown_94[4];                                           // +0x94
};

// entityStatePinataGiveDrugsParams_s.
struct entityStatePinataGiveDrugsParams_s {
  actor::actorStateParams_s state;                                 // +0x00
  supportPinataActorStateButtonTransition_s standTransition;       // +0xC8
  supportPinataActorStateButtonTransition_s standQuickTransition;  // +0xCC
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataGiveDrugsInst_s) == 152 && sizeof(entityStatePinataGiveDrugsParams_s) == 208);
#endif

}  // namespace detip::native::entity
