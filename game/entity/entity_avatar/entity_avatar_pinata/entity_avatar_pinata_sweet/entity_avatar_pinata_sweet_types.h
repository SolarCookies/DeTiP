#pragma once

// entity_avatar_pinata_sweet, native (stage 2): the sweets pinatas eat (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet.cpp and its net sync files). A sweet is 4488
// bytes on the guest, its parameters 768 (entityAvatarPinataSweet_meGetSize, 8236EE28): a pinata avatar, then the
// sweet's own part, the support module's sweet part (supportPinataAvatarSweet_s, guest +0xEC0 on), found with
// SweetOf. The life sweet (its own folder) and the sweet share the net sync functions and the stats layout here.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"
#include "game/stats/stats_types.h"
#include "game/support/support_pinata_sweet_types.h"

namespace detip::native::entity {

// entityAvatarPinataSweetInst_s: the sweet's own part, guest +0xEC0 to +0x1188.
struct entityAvatarPinataSweetInst_s {
  support::supportPinataAvatarSweet_s sweet;  // +0xEC0 "sweetData"
  uint8_t unknown_1184[4];                    // +0x1184
};

// entityAvatarPinataSweetParams_s: the sweet's own parameters, guest +0x268 to +0x300: what it starts with.
struct entityAvatarPinataSweetParams_s {
  support::supportPinataAvatarSweetInitData_s init;  // +0x268
};

// One thing a sweet does to the pinata that eats it (an effect record of its stats, game/stats/stats_types.h): an
// amount (effectValue, an integer) and whether it applies to other pinatas (effectNonPests) and to pests
// (effectPests; a pest is a pinata whose shortest name holds "pest"). It applies when its amount is above 0.
using entityAvatarPinataSweetEatenEffect_s = stats::statsAvatarSweet_Effect_s;

// The sweet's common stats within its stats record.
inline const support::supportPinataAvatarSweetCommonStats_s* SweetCommonStats(const stats::statsAvatarSweet_s* stats) {
  return &stats->sweetStats;
}

// The create params every sweet's net sync reads (the guest's unpacked bytes, which hold no pointers, so they are the
// same in both pointer modes): the live create's (324 bytes, its mode at +304 and the life sweet's value at +316),
// version 1's (300) and version 2's (228). The scene index is the byte at +2 (the game id's key).
inline constexpr uint32_t kSweetCreateParamsSize = 324;
inline constexpr uint32_t kSweetDOV1CreateParamsSize = 300;
inline constexpr uint32_t kSweetDOV2CreateParamsSize = 228;

struct entityAvatarPinataSweetCreateParams_s {
  uint8_t unknown_000[304];
  uint32_t mode;       // +0x130 the sweet's mode; 6, 8 and 9 hand the create to a scene
  uint8_t unknown_134[8];
  int32_t lifeValue;   // +0x13C the life sweet's juice value
  uint8_t unknown_140[4];
};

static_assert(sizeof(entityAvatarPinataSweetCreateParams_s) == kSweetCreateParamsSize && offsetof(entityAvatarPinataSweetCreateParams_s, lifeValue) == 316);

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataSweetInst_s) == 4488 - 0xEC0 && sizeof(entityAvatarPinataSweetParams_s) == 768 - 0x268);
#endif

// The sweet's own part of an avatar and of its parameters.
inline entityAvatarPinataSweetInst_s* SweetOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSweetInst_s>(avatar);
}

inline const entityAvatarPinataSweetInst_s* SweetOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSweetInst_s>(avatar);
}

inline const entityAvatarPinataSweetParams_s* SweetParamsOf(const obj::objParams_s* params) {
  return avatar_support::EntityParamsOf<entityAvatarPinataSweetParams_s>(params);
}

// A sweet's stats record (its juice's stats unit's), null without a unit.
inline const stats::statsAvatarSweet_s* SweetStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarSweet_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
