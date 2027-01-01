// ml_vec_angle, native: vector lengths. The original sums the squares with the vector unit, in its non Java mode, which
// flushes denormals; host code keeps them.

#include "game/ml/ml_vec/ml_vec_angle.h"

#include "ml/ml_rsqrt.h"
#include "core/native.h"
#include "ml/ml_vec_ops.h"

namespace detip::native::ml {

// mlVecMeNormalize(v): v scaled to length 1, left alone when it is 0. Returns what the original leaves in f1: the
// squared length (when 0) or the inverse length.
float mlVecMeNormalize(mlVec* v) {
  const float squared = LengthSq(*v);
  if (squared == 0.0f) {
    return squared;
  }
  const float inverse = mlFastInvSqrt(squared);
  *v *= inverse;
  return inverse;
}
DETIP_NATIVE(sub_8224B208, mlVecMeNormalize);

// mlVecMeSetLength(v, length): v scaled to the given length, or zeroed when either is 0. Returns what the original
// leaves in f1: the squared length on the zero path, else the inverse length.
float mlVecMeSetLength(mlVec* v, float length) {
  const float squared = LengthSq(*v);
  if (squared == 0.0f || length == 0.0f) {
    *v = {};
    return squared;
  }
  const float inverse = mlFastInvSqrt(squared);
  const float scale = inverse * length;
  *v *= scale;
  return inverse;
}
DETIP_NATIVE(sub_8224B158, mlVecMeSetLength);

}  // namespace detip::native::ml
