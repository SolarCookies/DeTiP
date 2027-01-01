#pragma once

// entity state pinata fly into, native (stage 2): the fly into state (class 82), a flyer playing its anim into the air
// (or rising to hover) and flying on from there (stage 1 game/entity/entity_state/entity_state_pinata/
// entity_state_pinata_flyinto.cpp). The state is 168 bytes on the guest, its parameters 240 (entityStatePinataFlyInto
// meGetSize, 8241F7D0); offsets from entityStatePinataFlyIntoInst_Serialise (8241FCC8).
//
// Same conventions as game/actor/actor_types.h: guest field order, Ptr for addresses, guest offsets in the comments and
// unknown_NN padding for what is not pinned yet.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/anim/anim_types.h"
#include "game/entity/entity_types.h"
#include "ml/ml_types.h"

namespace detip::native::entity {

// flyinto_Mode_e.
inline constexpr uint32_t kFlyIntoModeInit = 0;
inline constexpr uint32_t kFlyIntoModeAnim = 1;
inline constexpr uint32_t kFlyIntoModeHover = 2;
inline constexpr uint32_t kFlyIntoModeOutOf = 3;
inline constexpr uint32_t kFlyIntoModeOutOfButton = 4;
inline constexpr uint32_t kFlyIntoModeDone = 5;

// The bytes of the fly into anim's label.
inline constexpr uint32_t kFlyIntoAnimLabelSize = 32;

// entityStatePinataFlyIntoInst_s: the fly into state (168 bytes on the guest).
struct entityStatePinataFlyIntoInst_s {
  actor::actorStateInst_s state;                               // +0x00
  uint32_t mode;                                               // +0x80 kFlyIntoMode*
  Ptr<const anim::animTableEntry_s> anim;                      // +0x84 the anim into the air, null to hover up instead
  uint32_t exitState;                                          // +0x88 the exit transition, taken as the next state
  float timer;                                                 // +0x8C the hover's time left
  ml::mlVec averageVelocity;                                   // +0x90
  supportPinataActorStateButtonTransition_s standTransition;   // +0x9C saved as standQuickTransition
  uint32_t oldSelectBySpade;                                   // +0xA0 the actor's ability 5 before the state took it
  uint32_t oldHitBySpade;                                      // +0xA4 its ability 6
};

// entityStatePinataFlyIntoParams_s: what a fly into state is made from (240 bytes on the guest).
struct entityStatePinataFlyIntoParams_s {
  actor::actorStateParams_s state;                             // +0x00
  char animLabel[kFlyIntoAnimLabelSize];                       // +0xC8
  supportPinataActorStateButtonTransition_s standTransition;   // +0xE8
  uint8_t unknown_EC[4];                                       // +0xEC
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataFlyIntoInst_s) == 168 && offsetof(entityStatePinataFlyIntoInst_s, standTransition) == 0x9C);
static_assert(sizeof(entityStatePinataFlyIntoParams_s) == 240 && offsetof(entityStatePinataFlyIntoParams_s, standTransition) == 0xE8);
#endif

}  // namespace detip::native::entity
