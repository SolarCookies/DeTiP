#pragma once

// entity_avatar_pinata_seedhole, native (stage 2): the structures of a hole the spade digs for a seed (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_seedhole.cpp, which reaches them by offset). A
// hole is a pinata avatar (guest +0x000 to +0xEC0) and its own part (entityAvatarPinataSeedHoleInst_s, guest +0xEC0 to
// +0xF00; entityAvatarPinataSeedHole_meGetSize reports 3840 bytes and 616 of parameters), found with SeedHoleOf. The
// names are the ones its _Serialise saves the fields under.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/pinataactor/pinataactor_body_types.h"  // support::supportAvatarTrail_s
#include "game/stats/stats_types.h"

namespace detip::native::entity {

// entityAvatarPinataSeedHoleInst_s: the hole's own fields, guest +0xEC0 to +0xF00.
struct entityAvatarPinataSeedHoleInst_s {
  int32_t mode;                        // +0xEC0 kSeedHoleMode*
  uint32_t usable;                     // +0xEC4 cleared once it closes
  float timer;                         // +0xEC8 the fill or the shrink
  float invMaxTimer;                   // +0xECC
  support::supportAvatarTrail_s trail;  // +0xED0 the emitters its closing callout made
  float originalYScale;                // +0xEF4 the height it shrinks from
  float originalDuration;              // +0xEF8 the shrink time
  Ptr<avatar::avatarInst_s> shopSeed;  // +0xEFC the shop's seed planted in it, null for none
};

// entityAvatarPinataSeedHoleInst_s.mode.
inline constexpr int32_t kSeedHoleModeIdle = 1;
inline constexpr int32_t kSeedHoleModeFilling = 2;
inline constexpr int32_t kSeedHoleModeShrinking = 3;
inline constexpr int32_t kSeedHoleModeGone = 4;

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataSeedHoleInst_s) == 3840 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSeedHoleInst_s, trail) == 3792 - 0xEC0 && offsetof(entityAvatarPinataSeedHoleInst_s, originalYScale) == 3828 - 0xEC0);
static_assert(offsetof(entityAvatarPinataSeedHoleInst_s, shopSeed) == 3836 - 0xEC0);
#endif

// A hole's own part, and its stats (its juice's stats unit, null without one).
inline entityAvatarPinataSeedHoleInst_s* SeedHoleOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSeedHoleInst_s>(avatar);
}

inline const stats::statsAvatarSeedHole_s* SeedHoleStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarSeedHole_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
