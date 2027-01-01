// avatar_pos, native: an avatar's position: distances to points and avatars, and setting it in the world or in its
// parent's space, dirtying the position for the net sync when it moved noticeably.

#include <cmath>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::avatar {

namespace {

// The position dirtied for the net sync unless the new one is near the old one by the scene's measure.
void DirtyUnlessNear(avatarInst_s* inst, const mlVec* old, const mlVec* now) {
  if (ml::mlNetVecIsNear(old, now, inst->scene) == 0) {
    inst->objectInstance._netsync.actualDirtyFlags |= kDirtyPosition;
  }
}

}  // namespace

// avatarPosGetDistanceToPoint(inst, point): the distance from the avatar to point.
float avatarPosGetDistanceToPoint(avatarInst_s* inst, const mlVec* point) {
  mlVec pos;
  avatarPosGet(inst, &pos);
  return Distance(pos, *point);
}
DETIP_NATIVE(sub_821EBCA0, avatarPosGetDistanceToPoint);

// avatarPosGetDistanceToPointSqr(inst, point): the squared distance from the avatar to point.
float avatarPosGetDistanceToPointSqr(avatarInst_s* inst, const mlVec* point) {
  mlVec pos;
  avatarPosGet(inst, &pos);
  return DistanceSq(pos, *point);
}
DETIP_NATIVE(sub_821EBD00, avatarPosGetDistanceToPointSqr);

// avatarPosGetDistanceToAvatar(inst, other): the distance between the two avatars.
float avatarPosGetDistanceToAvatar(avatarInst_s* inst, avatarInst_s* other) {
  mlVec pos;
  mlVec otherPos;
  avatarPosGet(inst, &pos);
  avatarPosGet(other, &otherPos);
  return Distance(pos, otherPos);
}
DETIP_NATIVE(sub_821EBD58, avatarPosGetDistanceToAvatar);

// avatarPosGetDistanceToAvatarSqr(inst, other): the squared distance between the two avatars.
float avatarPosGetDistanceToAvatarSqr(avatarInst_s* inst, avatarInst_s* other) {
  mlVec pos;
  mlVec otherPos;
  avatarPosGet(inst, &pos);
  avatarPosGet(other, &otherPos);
  return DistanceSq(pos, otherPos);
}
DETIP_NATIVE(sub_821EBDC0, avatarPosGetDistanceToAvatarSqr);

// avatarPosSet(inst, pos): the avatar placed at the world position pos: an attached avatar's position becomes pos in
// its attach space (through the inverse basis). The matrices are invalidated. Its config name
// rex_meCursorCamCalculatePos is wrong.
void avatarPosSet(avatarInst_s* inst, const mlVec* pos) {
  const avatarAttach_s* attach = inst->_attach;
  const mlVec old = inst->position;
  inst->position = attach != nullptr ? TransformPoint(*pos, attach->invBasis) : *pos;
  inst->_mtx.isValid = 0;
  DirtyUnlessNear(inst, &old, &inst->position);
}
DETIP_NATIVE(rex_meCursorCamCalculatePos_821EBE28, avatarPosSet);

// avatarPosSetLocal(inst, pos): the avatar's position in its own space set to pos, the matrices invalidated. The
// near test compares the old position with pos.
void avatarPosSetLocal(avatarInst_s* inst, const mlVec* pos) {
  mlVec& position = inst->position;
  mlVec old = position;
  position = *pos;
  inst->_mtx.isValid = 0;
  DirtyUnlessNear(inst, &old, pos);
}
DETIP_NATIVE(sub_821EBF30, avatarPosSetLocal);

}  // namespace detip::native::avatar
