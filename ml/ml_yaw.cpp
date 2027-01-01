// ml_yaw, native: turning and moving vectors by a yaw about the y axis.

#include "ml/ml_yaw.h"

#include "math/math_trig.h"
#include "core/native.h"

namespace detip::native::ml {

// mlVecMeAddYawDist(v, yaw, distance): v moved distance along the horizontal direction of yaw, (sin(yaw), 0,
// cos(yaw)) * distance. y is not touched.
void mlVecMeAddYawDist(mlVec* v, float yaw, float distance) {
  v->x += math::mathSin(yaw) * distance;
  v->z += math::mathCos(yaw) * distance;
}
DETIP_NATIVE(sub_8224B318, mlVecMeAddYawDist);

// mlVecRotateYaw(out, in, yaw): in turned by yaw about the y axis. out may be in.
void mlVecRotateYaw(mlVec* out, const mlVec* in, float yaw) {
  const float s = math::mathSin(yaw);
  const float c = math::mathCos(yaw);
  *out = {in->x * c + in->z * s, in->y, in->z * c - in->x * s};
}
DETIP_NATIVE(sub_8224BAE0, mlVecRotateYaw);

}  // namespace detip::native::ml
