#pragma once

// entity state pinata hidden, native: the hidden state's instance and parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_hidden.cpp; 168 and 264 bytes on the guest).

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// hidden_Mode_e.
inline constexpr uint32_t kHiddenModeInit = 0;
inline constexpr uint32_t kHiddenModeInto = 1;
inline constexpr uint32_t kHiddenModeHidden = 2;
inline constexpr uint32_t kHiddenModeOutOf = 3;
inline constexpr uint32_t kHiddenModeDone = 4;

// The ways out of hiding the parameters give: the stand, and the seek button with how far the stick has to go (saved as
// a walk transition: its button state and stick tolerance).
struct entityStatePinataHiddenButtons_s {
  supportPinataActorStateStand_s stand;  // +0x00
  supportPinataActorStateWalk_s seek;    // +0x0C
};

// entityStatePinataHiddenInst_s (entityStatePinataHiddenInst_Serialise saves the fields under older names: the hide
// transition as "movementType", the buttons as "standTransition" and "walkTransition", the suspended abilities as
// "canBeSold" and "canBeAddedToCrate").
struct entityStatePinataHiddenInst_s {
  actor::actorStateInst_s state;            // +0x00
  uint32_t hideTransition;                  // +0x80 the transition it was hidden with
  int32_t mode;                             // +0x84 hidden_Mode_e
  uint32_t exitStateTransition;             // +0x88
  entityStatePinataHiddenButtons_s buttons;  // +0x8C
  uint32_t suspendedAbility9;               // +0xA0 the actor had ability 9, suspended while hidden
  uint32_t suspendedAbility122;             // +0xA4 the actor had ability 122
};

// entityStatePinataHiddenParams_s.
struct entityStatePinataHiddenParams_s {
  actor::actorStateParams_s state;           // +0x00
  uint32_t hideTransition;                   // +0xC8
  uint8_t unknown_CC[32];                    // +0xCC
  entityStatePinataHiddenButtons_s buttons;  // +0xEC
  uint8_t unknown_100[8];                    // +0x100
};

// 292: the ability query (supportPinataMsg_Send_AbilityQuery) as the state sees it: the ability at +4, whether the
// pinata has it at +8 and whether the query is settled at +12, after which nothing else answers it. A hidden pinata
// settles one ability, Select (80, the A button of the pet shop's pick in the garden).
inline constexpr uint32_t kMsgAbilityQuery = 292;
inline constexpr uint32_t kAbilitySelect = 80;

struct entityMsgAbilityQuery_s {
  obj::objMsg_s msg;
  uint32_t ability;
  uint32_t answer;
  uint32_t answered;
};

static_assert(sizeof(entityStatePinataHiddenButtons_s) == 20 && sizeof(entityMsgAbilityQuery_s) == 16);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataHiddenInst_s) == 168 && offsetof(entityStatePinataHiddenInst_s, suspendedAbility9) == 0xA0);
static_assert(sizeof(entityStatePinataHiddenParams_s) == 264 && offsetof(entityStatePinataHiddenParams_s, buttons) == 0xEC);
#endif

}  // namespace detip::native::entity
