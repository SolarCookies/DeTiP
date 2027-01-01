#pragma once

// entity_avatar_pinata_store, native (stage 2): the garden's store front (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_store.cpp, and the store's open and close in
// entity_avatar_pinata_surface.cpp). A store is 3800 bytes on the guest (entityAvatarPinataStore_meGetSize, 8236E7F0),
// its parameters 616: a pinata avatar, then the store's own part (guest +0xEC0 on), found with StoreOf. The store has
// no parameters of its own.
//
// Same conventions as game/avatar/avatar_types.h: guest field order, guest offsets in the comments, unknown_NN padding
// for what is not pinned yet. The sizes and offsets are checked against the guest's in 32 bit pointer mode.

#include <cstddef>
#include <cstdint>

#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"

namespace detip::native::entity {

// entityAvatarPinataStoreInst_s (name proposed): the store's own fields, guest +0xEC0 to +0xED8.
struct entityAvatarPinataStoreInst_s {
  uint8_t unknown_EC0[8];  // +0xEC0
  int32_t open;            // +0xEC8 set once the store is put in a scene
  int32_t openOut;         // +0xECC 1 while its doors stand open ("openout"), 0 closed ("closeout")
  uint32_t shopScene;      // +0xED0 the shop's xui scene handle, 0 until a player uses the store
  uint8_t unknown_ED4[4];  // +0xED4
};

// A store's own part of an avatar.
inline entityAvatarPinataStoreInst_s* StoreOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataStoreInst_s>(avatar);
}

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataStoreInst_s) == 3800 - 0xEC0);
static_assert(offsetof(entityAvatarPinataStoreInst_s, open) == 3784 - 0xEC0 && offsetof(entityAvatarPinataStoreInst_s, shopScene) == 3792 - 0xEC0);
#endif

}  // namespace detip::native::entity
