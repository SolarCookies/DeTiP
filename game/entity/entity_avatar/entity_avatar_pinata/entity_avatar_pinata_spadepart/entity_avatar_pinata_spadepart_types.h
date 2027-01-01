#pragma once

// entity_avatar_pinata_spadepart, native (stage 2): the spade's parts (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_spadepart, whose files reach them by offset). A
// part (head, handle or extra) is an avatar of its own, 3800 bytes on the guest (the shared getSize sub_8236E7F0
// reports 3800 and 616): a pinata avatar, then the part's own fields (guest +0xEC0 on), found with SpadePartOf. The
// spade holds each part in a part unit (entityAvatarPinataSpadePartUnit_s).
//
// Same conventions as game/avatar/avatar_types.h: guest field order, Ptr for addresses, guest offsets in the comments,
// the names the serialisers save the fields under. Sizes and offsets are checked against the guest's in 32 bit
// pointer mode.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "ml/ml_types.h"

namespace detip::native::db {

struct dbLocatorUnit_s;  // a locator of a model (game/db/db_types.h, which clashes with game/avatar/avatar_pending.h)

}  // namespace detip::native::db

namespace detip::native::entity {

// The part's modes (entityAvatarPinataSpadePart_meSetSpadePartMode): none, standing, waking and resting.
inline constexpr int32_t kSpadePartModeNone = 0;
inline constexpr int32_t kSpadePartModeStand = 1;
inline constexpr int32_t kSpadePartModeWake = 2;
inline constexpr int32_t kSpadePartModeRest = 3;

// entityAvatarPinataSpadePartInst_s: the part's own fields, guest +0xEC0 to +0xED8. The spade's target position
// search hands the extra part how near the nearest hidden item is and where it lies; the part's sound plays while it
// is near.
struct entityAvatarPinataSpadePartInst_s {
  int32_t mode;                         // +0xEC0 kSpadePartMode*, the one field saved
  uint32_t cue;                         // +0xEC4 the sound's handle while a hidden item is near, 0 for none
  float hiddenItemNearness;             // +0xEC8 1 on the item, 0 for none near
  ml::mlVec hiddenItemPos;              // +0xECC
};

// entityAvatarPinataSpadePartUnit_s (16 bytes on the guest, entityAvatarPinataSpadePartUnit_Serialise): one of the
// spade's parts: its avatar, its level from its stats, whether it hangs on the spade's locator 17 and that locator.
struct entityAvatarPinataSpadePartUnit_s {
  Ptr<avatar::avatarInst_s> avatar;            // +0x00 "avatar"
  int32_t level;                               // +0x04 "level"
  int32_t attachToLocator;                     // +0x08 "attachToLocator"
  Ptr<const db::dbLocatorUnit_s> locator;      // +0x0C "locator"
};

// A spade part's own fields in an avatar.
inline entityAvatarPinataSpadePartInst_s* SpadePartOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSpadePartInst_s>(avatar);
}

inline const entityAvatarPinataSpadePartInst_s* SpadePartOf(const avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataSpadePartInst_s>(avatar);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataSpadePartInst_s) == 3800 - 0xEC0 && offsetof(entityAvatarPinataSpadePartInst_s, hiddenItemNearness) == 3784 - 0xEC0);
static_assert(sizeof(entityAvatarPinataSpadePartUnit_s) == 16 && offsetof(entityAvatarPinataSpadePartUnit_s, locator) == 12);
#endif

}  // namespace detip::native::entity
