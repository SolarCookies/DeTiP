// ml_rotate, native: vectors turned by rotations and placed relative to other points.

#include "ml/ml_rotate.h"

#include <cmath>
#include <cstdint>

#include "game/ml/ml_angle.h"
#include "game/ml/ml_rot.h"
#include "math/math_trig.h"
#include "ml/ml_constants.h"
#include "ml/ml_mtx_b2.h"
#include "ml/ml_pitch_yaw.h"
#include "ml/ml_scalar.h"
#include "ml/ml_vec_ops.h"
#include "ml/ml_yaw.h"
#include "core/native.h"

namespace detip::native::ml {

// mlVecAddYawDist(out, in, yaw, distance): in moved distance along the horizontal direction of yaw, through
// mlVecMeAddYawDist on a zero offset. out may be in.
void mlVecAddYawDist(mlVec* out, const mlVec* in, float yaw, float distance) {
  mlVec offset = {0.0f, 0.0f, 0.0f};
  mlVecMeAddYawDist(&offset, yaw, distance);
  *out = *in + offset;
}
DETIP_NATIVE(sub_8224B048, mlVecAddYawDist);

// mlVecRotateByRot(out, rot, in): in turned by the pitch of rot about x, then its yaw about y, then its roll about z.
// out is written between the steps and read back, and in->x is read again after out->x is written, so out may be
// in.
void mlVecRotateByRot(mlVec* out, const mlRot_s* rot, const mlVec* in) {
  const float pitch = rot->p;
  const float yaw = rot->y;
  const float roll = rot->r;

  float s = math::mathSin(pitch);
  float c = math::mathCos(pitch);
  const float in_y = in->y;
  const float in_z = in->z;
  out->y = in_y * c - in_z * s;
  const float z = in_z * c + in_y * s;

  s = math::mathSin(yaw);
  c = math::mathCos(yaw);
  out->x = in->x * c + z * s;
  out->z = z * c - in->x * s;

  s = math::mathSin(roll);
  c = math::mathCos(roll);
  const float x = out->x;
  const float y = out->y;
  out->y = y * c + x * s;
  out->x = x * c - y * s;
}
DETIP_NATIVE(sub_8224B938, mlVecRotateByRot);

// mlVecRotateByRotMtx(out, rot, in): in turned by the matrix of rot, translation row included. out may be in.
void mlVecRotateByRotMtx(mlVec* out, const mlRot_s* rot, const mlVec* in) {
  mlMtx44 rotation;
  mlMtxRotationPYR(&rotation, rot);
  *out = TransformPoint(*in, rotation);
}
DETIP_NATIVE(sub_8224BA28, mlVecRotateByRotMtx);

// mlVecGetPitchRollToYaw(dir, yaw, pitch, roll): how far dir leans forward and sideways relative to a heading of yaw.
// From |a|, the yaw of dir less yaw wrapped to -pi..pi: pitch runs from dir's pitch + pi/2 at a = 0 to its negation at
// a = pi, roll from 0 up to dir's pitch + pi/2 at a = pi/2 and back to 0 at pi, negated when a is positive. Both stay
// 0 when dir has no pitch and yaw.
void mlVecGetPitchRollToYaw(const mlVec* dir, float yaw, float* pitch, float* roll) {
  *pitch = 0.0f;
  *roll = 0.0f;
  float dir_pitch;
  float dir_yaw;
  if (!mlVecGetPitchYaw(dir, &dir_pitch, &dir_yaw)) {
    return;
  }
  const float offset = ml::angle::ModPI(dir_yaw - yaw);
  const float distance = std::fabs(offset);
  const float lean = dir_pitch + ml::kHalfPi;
  *pitch = mlMap(distance, 0.0f, ml::kPi, lean, -lean);
  float side;
  if (distance < ml::kHalfPi) {
    side = mlMap(distance, 0.0f, ml::kHalfPi, 0.0f, lean);
  } else {
    side = mlMap(distance, ml::kHalfPi, ml::kPi, lean, 0.0f);
  }
  *roll = side;
  if (offset > 0.0f) {
    *roll = -side;
  }
}
DETIP_NATIVE(sub_8224BB68, mlVecGetPitchRollToYaw);

// mlVecMovePosAndRotRelativeToPoint(dst_pos, dst_pyr, start_pos, start_pyr, relative_pos, relative_pyr): start_pos
// and start_pyr placed relative to relative_pos and relative_pyr. The position is turned by the yaw of relative_pyr
// only, and the angles are added componentwise. A null or zero relative_pyr just adds the positions and copies
// start_pyr; dst_pyr may be null, and a null start_pyr counts as the zero rotation.
// The turned path adds the positions, takes relative_pos off again, turns that and adds relative_pos back, reading
// relative_pos after each write to dst_pos (dst_pos may be relative_pos).
void mlVecMovePosAndRotRelativeToPoint(mlVec* dst_pos, mlRot_s* dst_pyr, const mlVec* start_pos, const mlRot_s* start_pyr, const mlVec* relative_pos, const mlRot_s* relative_pyr) {
  if (relative_pyr != nullptr && mlRotIsZero(relative_pyr) == 0) {
    const mlVec place = *start_pos + *relative_pos;
    *dst_pos = place;
    const float relative_yaw = relative_pyr->y;
    mlVec offset = place - *relative_pos;
    mlVecRotateYaw(&offset, &offset, relative_yaw);
    *dst_pos = *relative_pos + offset;
    if (dst_pyr == nullptr) {
      return;
    }
    if (start_pyr == nullptr) {
      *dst_pyr = {};
      return;
    }
    *dst_pyr = {start_pyr->p + relative_pyr->p, start_pyr->y + relative_pyr->y, start_pyr->r + relative_pyr->r};
    return;
  }

  *dst_pos = *start_pos + *relative_pos;
  if (dst_pyr == nullptr) {
    return;
  }
  if (start_pyr == nullptr) {
    dst_pyr->p = 0.0f;  // the zero rotation at 0x820EB7A8
    dst_pyr->y = 0.0f;
    dst_pyr->r = 0.0f;
    return;
  }
  *dst_pyr = *start_pyr;
}
DETIP_NATIVE(sub_8224BC78, mlVecMovePosAndRotRelativeToPoint);

}  // namespace detip::native::ml
