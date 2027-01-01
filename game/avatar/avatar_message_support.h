#pragma once

// avatar_message_support, native: an avatar as the object it is (game/obj/obj_message.h), whether it is on its way out,
// and its animations by name.

#include <cstdint>

#include "game/avatar/avatar.h"
#include "game/avatar/avatar_types.h"
#include "game/obj/obj_message.h"

namespace detip::native::avatar {

inline obj::objInst_s* AsObj(avatarInst_s* avatar) {
  return &avatar->objectInstance;
}

inline const obj::objInst_s* AsObj(const avatarInst_s* avatar) {
  return &avatar->objectInstance;
}

inline uint32_t SendMsg(avatarInst_s* avatar, obj::objMsg_s* msg) {
  return obj::SendMsg(&avatar->objectInstance, msg);
}

inline bool IsLocal(const avatarInst_s* avatar) {
  return obj::IsLocal(&avatar->objectInstance);
}

// Whether the avatar is in its scene's delete list.
inline bool IsBeingDeleted(const avatarInst_s* avatar) {
  return avatar->deleteListNode.prevPtr != nullptr;
}

// The animation `name` of the avatar's own table played, when it has the table and the entry. Whether it did.
inline bool PlayAnim(avatarInst_s* avatar, const char* name) {
  if (avatar->_anim.table == nullptr) {
    return false;
  }
  const anim::animTableEntry_s* const entry = avatarAnimTableGetAnimTableEntry(avatar, name, nullptr);
  if (entry == nullptr) {
    return false;
  }
  avatarAnimTableSetAnimFromExternTableEntry(avatar, avatar->_anim.table, entry);
  return true;
}

}  // namespace detip::native::avatar
