#pragma once

// entity state pinata help, native: the help state's instance and parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_help.cpp; 472 and 536 bytes on the guest).

#include <cstddef>
#include <cstdint>

#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// The bytes of the help state's anim labels.
inline constexpr uint32_t kHelpLabelSize = 64;

// help_Mode_e.
inline constexpr uint32_t kHelpModeInto = 1;
inline constexpr uint32_t kHelpModeIntoDone = 2;
inline constexpr uint32_t kHelpModeMiddleA = 3;
inline constexpr uint32_t kHelpModeMiddleB = 4;
inline constexpr uint32_t kHelpModeMiddleC = 5;
inline constexpr uint32_t kHelpModeOut = 6;
inline constexpr uint32_t kHelpModeOutOf = 7;
inline constexpr uint32_t kHelpModeDone = 8;

// entityStatePinataHelpParamsMiddleAnimations_s: the middle anims and how often they repeat
// (entityStatePinataHelpParamsMiddleAnimations_Serialise; 196 bytes).
struct entityStatePinataHelpParamsMiddleAnimations_s {
  float repeat;                          // the loops left
  char middleAnim1Label[kHelpLabelSize];
  char middleAnim2Label[kHelpLabelSize];
  char middleAnim3Label[kHelpLabelSize];
};

// entityStatePinataHelpInst_s (entityStatePinataHelpInst_Serialise).
struct entityStatePinataHelpInst_s {
  actor::actorStateInst_s state;                                   // +0x000
  uint32_t exitStateTransition;                                    // +0x080
  uint32_t mode;                                                   // +0x084 help_Mode_e
  char intoAnimLabel[kHelpLabelSize];                              // +0x088
  entityStatePinataHelpParamsMiddleAnimations_s middleAnimations;  // +0x0C8
  char outofAnimLabel[kHelpLabelSize];                             // +0x18C
  supportPinataActorStateButtonTransition_s standTransition;       // +0x1CC
  supportPinataActorStateButtonTransition_s standQuickTransition;  // +0x1D0
  uint8_t unknown_1D4[4];                                          // +0x1D4
};

// entityStatePinataHelpParams_s.
struct entityStatePinataHelpParams_s {
  actor::actorStateParams_s state;                                 // +0x000
  supportPinataActorStateButtonTransition_s standTransition;       // +0x0C8
  supportPinataActorStateButtonTransition_s standQuickTransition;  // +0x0CC
  char intoAnimLabel[kHelpLabelSize];                              // +0x0D0
  entityStatePinataHelpParamsMiddleAnimations_s middleAnimations;  // +0x110
  char outofAnimLabel[kHelpLabelSize];                             // +0x1D4
  uint8_t unknown_214[4];                                          // +0x214
};

// 560: how many loops an actor's help anims play, answered at +4 with the count at +8 (name proposed).
inline constexpr uint32_t kMsgGetHelpLoops = 560;

struct entityMsgGetHelpLoops_s {
  obj::objMsg_s msg;
  uint32_t answered;
  int32_t loops;
};

static_assert(sizeof(entityStatePinataHelpParamsMiddleAnimations_s) == 196 && sizeof(entityMsgGetHelpLoops_s) == 12);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataHelpInst_s) == 472 && offsetof(entityStatePinataHelpInst_s, standTransition) == 0x1CC);
static_assert(sizeof(entityStatePinataHelpParams_s) == 536 && offsetof(entityStatePinataHelpParams_s, outofAnimLabel) == 0x1D4);
#endif

}  // namespace detip::native::entity
