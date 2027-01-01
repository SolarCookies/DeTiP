#pragma once

// entity state pinata sleep, native (stage 2): the sleep state (class 93), an anim to stand state in which a pinata
// sleeps (paddling in water), twitches and shows its zeds. Offsets from entityStatePinataSleepInst_Serialise (8242D7A8)
// and its constructor (8242D030); 320 bytes on the guest, its parameters 352 (meGetSize, 8242CF00).

#include <cstddef>
#include <cstdint>

#include "game/entity/entity_state/entity_state_pinata/entity_state_pinata_anim2stand_types.h"

namespace detip::native::entity {

// sleep_Mode_e.
inline constexpr int32_t kSleepModeNormal = 0;
inline constexpr int32_t kSleepModeTwitch = 1;

// The bytes of an assetId_s.
inline constexpr uint32_t kSleepAidSize = 8;

// entityStatePinataSleepInst_s: the sleep state (320 bytes on the guest).
struct entityStatePinataSleepInst_s {
  entityStatePinataAnim2StandInst_s anim2Stand;   // +0x000 (232 bytes)
  int32_t mode;                                   // +0x0E8 sleep_Mode_e: 1 while twitching
  uint8_t unknown_0EC[4];                         // +0x0EC
  alignas(8) uint8_t zedsAid[kSleepAidSize];      // +0x0F0 assetId_s: the zeds effect
  uint16_t zedLocator;                            // +0x0F8 the locator the zeds sit on, 0 for none
  uint8_t unknown_0FA[2];                         // +0x0FA
  uint32_t zedsEmitter;                           // +0x0FC the zeds' emitter, -1 for none (not saved)
  char twitchLabel[kAnim2StandLabelSize];         // +0x100
  int32_t numTwitches;                            // +0x120
  int32_t twitchCounter;                          // +0x124
  int32_t twitchIndex;                            // +0x128
  float twitchTimer;                              // +0x12C
  float twitchMinDelay;                           // +0x130
  float twitchMaxDelay;                           // +0x134
  uint32_t hitResolverDisabled;                   // +0x138
  uint32_t isInWater;                             // +0x13C
};

// entityStatePinataSleepParams_s: what a sleep state is made from (352 bytes on the guest).
struct entityStatePinataSleepParams_s {
  entityStatePinataAnim2StandParams_s anim2Stand;  // +0x000 (336 bytes)
  float twitchMinDelay;                            // +0x150
  float twitchMaxDelay;                            // +0x154
  uint8_t unknown_158[8];                          // +0x158
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityStatePinataSleepInst_s) == 320 && offsetof(entityStatePinataSleepInst_s, zedsAid) == 0xF0 && offsetof(entityStatePinataSleepInst_s, twitchLabel) == 0x100);
static_assert(offsetof(entityStatePinataSleepInst_s, isInWater) == 0x13C && sizeof(entityStatePinataSleepParams_s) == 352);
#endif

}  // namespace detip::native::entity
