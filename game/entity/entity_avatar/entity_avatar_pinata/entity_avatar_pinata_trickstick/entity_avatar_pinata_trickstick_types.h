#pragma once

// entity_avatar_pinata_trickstick, native (stage 2): the trick stick that teaches pinatas tricks (stage 1
// game/entity/entity_avatar/entity_avatar_pinata/entity_avatar_pinata_trickstick.cpp). A stick is 3792 bytes on the
// guest, its parameters 616 (the camera target's meGetSize, 8231FB10, which the guest's table shares): a pinata avatar,
// then the stick's own part (entityAvatarPinataTrickStickInst_s, guest +0xEC0 on), found with TrickStickOf.

#include <cstddef>
#include <cstdint>

#include "core/native_ptr.h"
#include "game/avatar/avatar_types.h"
#include "game/entity/entity_avatar/entity_avatar_support.h"
#include "game/obj/obj_types.h"

namespace detip::native::cursor {

struct cursorInst_s;  // a player's cursor (stage 1 game/cursor), an avatar

}  // namespace detip::native::cursor

namespace detip::native::entity {

// entityAvatarPinataTrickStickInst_s: the stick's own fields, guest +0xEC0 to +0xED0.
struct entityAvatarPinataTrickStickInst_s {
  Ptr<cursor::cursorInst_s> cursor;  // +0xEC0 the cursor that holds it (message 631)
  int32_t trick;                     // +0xEC4 the trick being shown, 1 to 4, 0 standing
  Ptr<avatar::avatarInst_s> animal;  // +0xEC8 the animal it points at, null for none
  uint8_t unknown_ECC[4];            // +0xECC
};

// The messages the stick answers: its trick asked (310, answered at +4 and +8) and set (311, the trick at +4,
// answered at +8), its cursor set (631), and its name printed (261: the buffer at +4, its size at +8).
struct entityAvatarPinataTrickStickMsgTrick_s {
  obj::objMsg_s head;
  int32_t trick;
  uint32_t handled;
};

struct entityAvatarPinataTrickStickMsgCursor_s {
  obj::objMsg_s head;
  Ptr<cursor::cursorInst_s> cursor;
};

struct entityAvatarPinataTrickStickMsgName_s {
  obj::objMsg_s head;
  Ptr<char> buffer;
  uint32_t size;
};

#if DETIP_NATIVE_POINTER_BITS == 32
static_assert(sizeof(entityAvatarPinataTrickStickInst_s) == 3792 - 0xEC0 && offsetof(entityAvatarPinataTrickStickInst_s, animal) == 3784 - 0xEC0);
#endif

// The stick's own part of an avatar.
inline entityAvatarPinataTrickStickInst_s* TrickStickOf(avatar::avatarInst_s* avatar) {
  return avatar_support::EntityPartOf<entityAvatarPinataTrickStickInst_s>(avatar);
}

}  // namespace detip::native::entity
