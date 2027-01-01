// ml_rot, native: pitch, yaw and roll (mlRot_s) wrapped to -pi..pi.

#include "ml/ml_rot.h"

#include <cstdint>

#include "game/ml/ml_angle.h"
#include "ml/ml_fpu.h"
#include "core/native.h"

namespace detip::native::ml {

namespace {

}  // namespace

// mlRotSubWrapped(out, a, b) (name proposed): a - b per angle, wrapped to -pi..pi. b is read first and a one angle at a
// time, so out may be either.
void mlRotSubWrapped(mlRot_s* out, const mlRot_s* a, const mlRot_s* b) {
  const float bp = b->p, by = b->y, br = b->r;
  out->p = ml::angle::ModPI(a->p - bp);
  out->y = ml::angle::ModPI(a->y - by);
  out->r = ml::angle::ModPI(a->r - br);
}
DETIP_NATIVE(sub_8224A540, mlRotSubWrapped);

// mlRotWrap(rotation) (name proposed): each angle of rotation wrapped to -pi..pi in place.
void mlRotWrap(mlRot_s* rotation) {
  const float p = rotation->p, y = rotation->y, r = rotation->r;
  rotation->p = ml::angle::ModPI(p);
  rotation->y = ml::angle::ModPI(y);
  rotation->r = ml::angle::ModPI(r);
}
DETIP_NATIVE(sub_8224A5D8, mlRotWrap);

// mlRotIsNear(a, b, tolerance) (name proposed): whether every angle of b - a, wrapped to -pi..pi, is within tolerance
// either way. A NaN difference counts as near.
bool mlRotIsNear(const mlRot_s* a, const mlRot_s* b, float tolerance) {
  const float low = -tolerance;
  const float dp = ml::angle::ModPI(b->p - a->p);
  if (dp < low || dp > tolerance) {
    return false;
  }
  const float dy = ml::angle::ModPI(b->y - a->y);
  if (dy < low || dy > tolerance) {
    return false;
  }
  const float dr = ml::angle::ModPI(b->r - a->r);
  return !(dr < low || dr > tolerance);
}
DETIP_NATIVE(sub_8224A6D0, mlRotIsNear);

}  // namespace detip::native::ml
