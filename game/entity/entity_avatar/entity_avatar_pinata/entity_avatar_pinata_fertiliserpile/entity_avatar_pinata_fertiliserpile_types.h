#pragma once

// entity_avatar_pinata_fertiliserpile, native (stage 2): the structures of a pile of fertiliser on the ground (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_fertiliserpile.cpp and its net file, which reach
// them by offset). A pile is a pinata avatar (guest +0x000 to +0xEC0) and its own part
// (entityAvatarPinataFertiliserPileInst_s, guest +0xEC0 to +0xEE0, 3808 bytes in all, the size the bouncer board's
// shared getSize gives it), found with FertiliserPileOf. The names are the ones its _Serialise saves the fields under.

#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"

namespace detip::native::entity {

// entityAvatarPinataFertiliserPileInst_s: the pile's own fields, guest +0xEC0 to +0xEE0.
struct entityAvatarPinataFertiliserPileInst_s {
  float lifeTimer;      // +0xEC0 until the pile starts to rot
  float rotTimer;       // +0xEC4 until the rotten pile fades (the create message's first feed value)
  float rotBlendTimer;  // +0xEC8 the blend from its variant to the rotten one (the second)
  float fadeTimer;      // +0xECC until it is gone
  int32_t mode;         // +0xED0 kFertiliserPileMode*
  uint32_t iAmRotting;  // +0xED4 set once fed; the create message sends the feed values then
  uint32_t variant;     // +0xED8 the model variant of a fresh pile, from the stats
  uint8_t unknown_EDC[4];
};

// entityAvatarPinataFertiliserPileInst_s.mode: 1 and 2 fresh, offering feeding; 3 rotting; 4 fading; 5 picked up.
inline constexpr int32_t kFertiliserPileModeFresh = 1;
inline constexpr int32_t kFertiliserPileModeFreshB = 2;
inline constexpr int32_t kFertiliserPileModeRotting = 3;
inline constexpr int32_t kFertiliserPileModeFading = 4;
inline constexpr int32_t kFertiliserPileModePickedUp = 5;

// The pile's live create params (320 bytes on the guest): the pinata avatar's part (the guest's unpacked bytes,
// _pinataavatarNetSyncGetCreateParamsSize reports 304; the generic params with the scene's key first), then the pile's.
inline constexpr uint32_t kFertiliserPilePinataAvatarParamsSize = 304;

struct entityAvatarPinataFertiliserPileCreateParams_s {
  uint8_t pinataavatar[kFertiliserPilePinataAvatarParamsSize];  // +0x000 an obj::objNetSyncCreateParams_s first
  int32_t mode;                                                 // +0x130 entry 0
  uint32_t iAmRotting;                                          // +0x134 entry 1
  float rotTimer;                                               // +0x138 entry 2, when rotting
  float rotBlendTimer;                                          // +0x13C entry 3, when rotting
};

static_assert(sizeof(entityAvatarPinataFertiliserPileCreateParams_s) == 320 && offsetof(entityAvatarPinataFertiliserPileCreateParams_s, mode) == 304);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataFertiliserPileInst_s) == 3808 - 0xEC0);
static_assert(offsetof(entityAvatarPinataFertiliserPileInst_s, mode) == 3792 - 0xEC0 && offsetof(entityAvatarPinataFertiliserPileInst_s, variant) == 3800 - 0xEC0);
#endif

// A pile's own part, and its stats (its juice's stats unit; a native pile always has one).
inline entityAvatarPinataFertiliserPileInst_s* FertiliserPileOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataFertiliserPileInst_s>(avatar);
}

inline const stats::statsAvatarFertiliserPile_s* FertiliserPileStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarFertiliserPile_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
