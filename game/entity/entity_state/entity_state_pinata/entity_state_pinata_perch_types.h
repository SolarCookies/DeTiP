#pragma once

// entity state pinata perch, native: the perch state's instance and parameters (stage 1
// game/entity/entity_state/entity_state_pinata/entity_state_pinata_perch.cpp; 176 and 208 bytes on the guest, the
// sizes the bif perch path's getter reports, which the class's table points at).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/actor/actor_body_types.h"
#include "game/entity/entity_types.h"

namespace detip::native::entity {

// The perch modes.
inline constexpr uint32_t kPerchModeInto = 0;
inline constexpr uint32_t kPerchModeSettled = 1;
inline constexpr uint32_t kPerchModeIdle = 2;
inline constexpr uint32_t kPerchModeOutOf = 3;
inline constexpr uint32_t kPerchModeInterrupted = 4;
inline constexpr uint32_t kPerchModeLeave = 5;
inline constexpr uint32_t kPerchModeDone = 6;

// entityStatePinataPerchInst_s (entityStatePinataPerchInst_Serialise).
struct entityStatePinataPerchInst_s {
  actor::actorStateInst_s state;  // +0x00
  int32_t mode;                   // +0x80
  uint32_t exitStateTransition;   // +0x84
  uint32_t playingSfx;            // +0x88 the settled loop's sound plays
  Ptr<const char> animLabel;      // +0x8C the anim table label the perch anims start with ("perch" or "stand"), not saved
  float animDuration;             // +0x90
  int32_t numAnims;               // +0x94
  int32_t animCounter;            // +0x98
  int32_t animIndex;              // +0x9C
  float countDownTimer;           // +0xA0 how long flying into the perch may take
  uint32_t hitResolverDisabled;   // +0xA4 the state turned the body's hit resolver off (not saved)
  float perchIntoStepFraction;    // +0xA8
  uint8_t unknown_AC[4];          // +0xAC
};

// entityStatePinataPerchParams_s: the state's parameters, none of its own read.
struct entityStatePinataPerchParams_s {
  actor::actorStateParams_s state;  // +0x00
  uint8_t unknown_C8[8];            // +0xC8
};

// The perch state's update (its update net sync's unpacked params, 16 bytes): the generic head and the mode.
struct entityStatePinataPerchNetSyncUpdateParams_s {
  uint8_t generic[12];
  uint32_t mode;
};

static_assert(sizeof(entityStatePinataPerchNetSyncUpdateParams_s) == 16);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataPerchInst_s) == 176 && offsetof(entityStatePinataPerchInst_s, perchIntoStepFraction) == 0xA8);
static_assert(sizeof(entityStatePinataPerchParams_s) == 208);
#endif

}  // namespace detip::native::entity
