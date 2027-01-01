#pragma once

// entity_avatar_pinata_lifesweet, native (stage 2): the life sweet, the sweet that gives the pinata that eats it a
// health bonus (stage 1 game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_lifesweet.cpp and its net
// sync files). A life sweet is 4496 bytes on the guest, its parameters 768 (entityAvatarPinataLifeSweet_meGetSize,
// 8234D648): a pinata avatar, then its own part (entityAvatarPinataLifeSweetInst_s, guest +0xEC0 on), found with
// LifeSweetOf. Its parameters and create params are the sweet's (entity_avatar_pinata_sweet_types.h); its stats are
// the life sweet's record (LifeSweetStats).

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_sweet/entity_avatar_pinata_sweet_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"

namespace detip::native::gl {

struct glModelTexOverride_s;  // a texture of a model replaced (stage 1 game/gl)

}  // namespace detip::native::gl

namespace detip::native::entity {

// entityAvatarPinataLifeSweetInst_s: the life sweet's own part, guest +0xEC0 to +0x1190.
struct entityAvatarPinataLifeSweetInst_s {
  Ptr<gl::glModelTexOverride_s> eggOverride;  // +0xEC0 the model's egg texture
  Ptr<void> eggTexture;                       // +0xEC4 the egg texture of its stats tag, an opened asset
  support::supportPinataAvatarSweet_s sweet;  // +0xEC8 "sweetData"
  uint8_t unknown_118C[4];                    // +0x118C
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataLifeSweetInst_s) == 4496 - 0xEC0 && offsetof(entityAvatarPinataLifeSweetInst_s, sweet) == 3784 - 0xEC0);
#endif

// The life sweet's own part of an avatar.
inline entityAvatarPinataLifeSweetInst_s* LifeSweetOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataLifeSweetInst_s>(avatar);
}

inline const entityAvatarPinataLifeSweetInst_s* LifeSweetOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataLifeSweetInst_s>(avatar);
}

// A life sweet's stats record (its juice's stats unit's), null without a unit: a sweet's stats and its price increase
// (the life bonus, and whether pests take it too).
inline const stats::statsAvatarLifeSweet_s* LifeSweetStats(const avatar::avatarInst_s* avatar) {
  const stats::statsManagerUnit_s* unit = avatar_support::PinataAvatarOf(avatar)->juice.statsUnit.get();
  return unit != nullptr ? stats::StatsAs<stats::statsAvatarLifeSweet_s>(unit->common.get()) : nullptr;
}

}  // namespace detip::native::entity
