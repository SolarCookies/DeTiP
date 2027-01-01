// avatar_pos_ida, native: an avatar's world position. Retail 0x821EBC08, never decompiled in stage 1
// game/avatar/avatar_pos.cpp, so converted straight from the IDB.

#include "game/avatar/avatar_pos_ida.h"

#include "core/native.h"

namespace detip::native::avatar {

// avatarPosGet(avatar, pos): an attached avatar's position is the origin of its basis; any other avatar's is its own.
void avatarPosGet(const avatarInst_s* avatar, ml::mlVec* pos) {
  if (avatar->_attach == nullptr) {
    *pos = avatar->position;
    return;
  }
  const float (&origin)[4] = avatar->_mtx.basis.m[3];
  *pos = {origin[0], origin[1], origin[2]};
}
DETIP_NATIVE(sub_821EBC08, avatarPosGet);

}  // namespace detip::native::avatar
