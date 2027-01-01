// avatar_rot, native: an avatar's rotation: getting it in the world (through its attach basis), setting it with each
// angle wrapped to a turn, the directions it faces, and dirtying the rotation for the net sync when it changed.

#include <cstdint>

#include "core/native.h"
#include "game/avatar/avatar.h"
#include "game/avatar/avatar_pending.h"
#include "game/ml/ml_angle.h"
#include "game/ml/ml_mtx/ml_mtx_basis.h"
#include "math/math_euler.h"
#include "ml/ml_constants.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_vec_b1.h"
#include "ml/ml_yaw.h"

namespace detip::native::avatar {

namespace {

constexpr float kUnitLength = 1.0f;

}  // namespace

// avatarRotGetPYR(inst, pyr): the avatar's rotation in the world: an attached avatar's own rotation plus its attach
// basis'.
void avatarRotGetPYR(const avatarInst_s* inst, mlRot_s* pyr) {
  const avatarAttach_s* attach = inst->_attach;
  if (attach == nullptr) {
    *pyr = inst->rotation;
    return;
  }
  mlRot_s basis;
  ml::mlMtxBasisGetRot(&attach->basis, &basis);
  *pyr = {inst->rotation.p + basis.p, inst->rotation.y + basis.y, inst->rotation.r + basis.r};
}
DETIP_NATIVE(sub_821EBFB0, avatarRotGetPYR);

// avatarRotGetDirectionVector(inst, dir): the unit vector the avatar faces, from its world pitch and yaw.
void avatarRotGetDirectionVector(const avatarInst_s* inst, mlVec* dir) {
  mlRot_s pyr;
  avatarRotGetPYR(inst, &pyr);
  const float yaw = pyr.y;
  const float pitch = pyr.p;
  *dir = {};
  ml::mlVecFromPitchYawRad(dir, pitch, yaw, kUnitLength);
}
DETIP_NATIVE(sub_821EC048, avatarRotGetDirectionVector);

// avatarRotGetDirectionVectorXZ(inst, dir): the unit vector the avatar faces on the ground, from its world yaw.
void avatarRotGetDirectionVectorXZ(const avatarInst_s* inst, mlVec* dir) {
  mlRot_s pyr;
  avatarRotGetPYR(inst, &pyr);
  const float yaw = pyr.y;
  *dir = {};
  ml::mlVecMeAddYawDist(dir, yaw, kUnitLength);
}
DETIP_NATIVE(sub_821EC0A8, avatarRotGetDirectionVectorXZ);

// avatarRotGetRelativeYawToAvatar(inst, other): how far the avatar would turn to face other, wrapped to a turn. The
// yaw local starts as the original's uninitialised frame word (natively 0) and keeps it when the positions match.
float avatarRotGetRelativeYawToAvatar(const avatarInst_s* inst, const avatarInst_s* other) {
  mlVec otherPos;
  mlVec pos;
  float yaw = 0.0f;
  avatarPosGet(other, &otherPos);
  avatarPosGet(inst, &pos);
  ml::mlVecGetYawTo(&pos, &otherPos, &yaw);
  mlRot_s pyr;
  avatarRotGetPYR(inst, &pyr);
  return ml::angle::ModPI(yaw - pyr.y);
}
DETIP_NATIVE(sub_821EC100, avatarRotGetRelativeYawToAvatar);

// avatarRotSetPYR(inst, pyr): the avatar's rotation set with each angle wrapped to a turn (each stored before the next
// is read), its orientation built from pyr as given, the matrices invalidated and the rotation dirtied when it changed.
void avatarRotSetPYR(avatarInst_s* inst, const mlRot_s* pyr) {
  mlRot_s& rotation = inst->rotation;
  const float p = pyr->p;
  const mlRot_s old = rotation;
  rotation.p = ml::angle::ModPI(p);
  rotation.y = ml::angle::ModPI(pyr->y);
  rotation.r = ml::angle::ModPI(pyr->r);
  math::mathEulerToQuat(0, pyr->p, pyr->y, pyr->r, &inst->orientation);
  inst->_mtx.isValid = 0;
  meAvatarPosTestNewRotationForDirtyFlag(inst, &old, pyr);
}
DETIP_NATIVE(sub_821EC198, avatarRotSetPYR);

// meAvatarPosTestNewRotationForDirtyFlag(inst, old, now): the rotation dirtied unless one of its angles stayed within
// a 65536th of a turn (one close angle is enough to keep it clean, and a NaN counts as close).
void meAvatarPosTestNewRotationForDirtyFlag(avatarInst_s* inst, const mlRot_s* old, const mlRot_s* now) {
  const float steps = static_cast<float>(1 << 16);
  const float tolerance = ml::kTwoPi / steps;
  const float olds[3] = {old->p, old->y, old->r};
  const float nows[3] = {now->p, now->y, now->r};
  for (int i = 0; i < 3; ++i) {
    if (!(olds[i] < nows[i] - tolerance) && !(olds[i] > nows[i] + tolerance)) {
      return;
    }
  }
  inst->objectInstance._netsync.actualDirtyFlags |= kDirtyRotation;
}
DETIP_NATIVE(sub_821EC298, meAvatarPosTestNewRotationForDirtyFlag);

}  // namespace detip::native::avatar
