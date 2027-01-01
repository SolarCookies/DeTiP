#pragma once

// entity_avatar_pinata_paving, native (stage 2): the paving slabs the player lays in the garden (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_paving.cpp). A slab is 3792 bytes on the guest
// (the camera target's getSize, 8231FB10, which the paving shares), its parameters 616: a pinata avatar, then the
// slab's own part (guest +0xEC0 on), found with PavingOf. The slab has no parameters of its own.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, guest offsets in the comments; the names are the
// ones entityAvatarPinataPavingInst_Serialise saves the fields under. The sizes and offsets are checked against the
// guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"

namespace detip::native::entity {

// entityAvatarPinataPavingInst_s: the slab's own fields, guest +0xEC0 to +0xED0.
struct entityAvatarPinataPavingInst_s {
  uint32_t registeredWithGarden;    // +0xEC0 the slab is in the garden's paving grid
  uint32_t litCount;                // +0xEC4 how many pinatas standing on it light it (not saved)
  uint32_t isDiscoPaving;           // +0xEC8 tags 1441 to 1446 light up
  uint32_t alternativeColourIndex;  // +0xECC 0 or 6: which of a disco slab's two colours it shows
};

// A slab's own part of an avatar.
inline entityAvatarPinataPavingInst_s* PavingOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataPavingInst_s>(avatar);
}

inline const entityAvatarPinataPavingInst_s* PavingOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataPavingInst_s>(avatar);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataPavingInst_s) == 3792 - 0xEC0);
#endif

}  // namespace detip::native::entity
