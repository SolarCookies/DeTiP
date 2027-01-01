#pragma once

// entity_avatar_pinata_store, native: the store front's functions and the surface's class, by the source file they
// mirror (stage 1 entity_avatar_pinata_store.cpp and entity_avatar_pinata_surface.cpp, which also holds the store's
// open and close). Each is marked with its guest symbol where it is defined.
//
// Native only (unmarked): store::PlayAnim, the anim table call both files repeat, and store::ConstructNothing, the
// guest's constructor slot that returns 1 (sub_8237ACF8).

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_message_support.h"
#include "game/avatar/avatar_types.h"
#include "game/obj/obj_types.h"

namespace detip::native::entity {

// entity_avatar_pinata_store.cpp
void entityAvatarPinataStore_meGetSize(obj::objSizeInfo_s* sizeInfo);
obj::objFunc_s* entityAvatarPinataStoreClassFuncGet();
uint32_t entityAvatarPinataStore_meInstMessage(avatar::avatarInst_s* store, obj::objMsg_s* msg);

// entity_avatar_pinata_surface.cpp
void entityAvatarPinataStoreClose(avatar::avatarInst_s* store);
void entityAvatarPinataStoreOpen(avatar::avatarInst_s* store);
obj::objFunc_s* entityAvatarPinataSurfaceClassFuncGet();

}  // namespace detip::native::entity

namespace detip::native::entity::store {

using avatar::PlayAnim;

// The constructor slot of a class with nothing to construct (the guest's function returning 1, sub_8237ACF8).
inline int32_t ConstructNothing([[maybe_unused]] obj::objInst_s* inst, [[maybe_unused]] const obj::objParams_s* params, [[maybe_unused]] int32_t fromStream) {
  return 1;
}

}  // namespace detip::native::entity::store
