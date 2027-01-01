#pragma once

// entity state pinata sick, native (stage 2): the sick state (class 92), an anim to stand state in which a sick pinata
// twitches, shows its sick effect and offers the doctor. Offsets from entityStatePinataSickInst_Serialise (8242CBA8)
// and its constructor (8242C588); 432 bytes on the guest, its parameters 472 (meGetSize, 8242C470).

#include <cstddef>
#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"

namespace detip::native::entity {

// sick_Mode_e.
inline constexpr int32_t kSickModeNormal = 0;
inline constexpr int32_t kSickModeTwitch = 1;

// The bytes of the sick state's death effect name (an asset id kept as its text).
inline constexpr uint32_t kSickDeathFxSize = 128;

// entityStatePinataSickInst_s: the sick state (432 bytes on the guest).
struct entityStatePinataSickInst_s {
  entityStatePinataAnim2StandInst_s anim2Stand;   // +0x000 (232 bytes)
  int32_t mode;                                   // +0x0E8 sick_Mode_e
  uint32_t sickEmitterRef;                        // +0x0EC the sick effect's emitter, -1 for none (not saved)
  uint16_t zedLocator;                            // +0x0F0 the locator the effect sits on, 0 for none
  char twitchLabel[kAnim2StandLabelSize];         // +0x0F2
  uint8_t unknown_112[2];                         // +0x112
  float twitchTimer;                              // +0x114
  float twitchMinDelay;                           // +0x118
  float twitchMaxDelay;                           // +0x11C
  int32_t numAnims;                               // +0x120
  int32_t animCounter;                            // +0x124
  int32_t animIndex;                              // +0x128
  char deathFx[kSickDeathFxSize];                 // +0x12C the effect played if the pinata dies of it
  uint8_t unknown_1AC[4];                         // +0x1AC
};

// entityStatePinataSickParams_s: what a sick state is made from (472 bytes on the guest).
struct entityStatePinataSickParams_s {
  entityStatePinataAnim2StandParams_s anim2Stand;  // +0x000 (336 bytes)
  float twitchMinDelay;                            // +0x150
  float twitchMaxDelay;                            // +0x154
  char deathFx[kSickDeathFxSize];                  // +0x158
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataSickInst_s) == 432 && offsetof(entityStatePinataSickInst_s, twitchLabel) == 0xF2 && offsetof(entityStatePinataSickInst_s, deathFx) == 0x12C);
static_assert(sizeof(entityStatePinataSickParams_s) == 472 && offsetof(entityStatePinataSickParams_s, deathFx) == 0x158);
#endif

}  // namespace detip::native::entity
