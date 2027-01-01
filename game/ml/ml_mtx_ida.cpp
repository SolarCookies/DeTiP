// ml_mtx_ida, native: a right handed perspective projection. Retail 0x82247408, never decompiled in stage 1
// game/ml/ml_mtx.cpp, so converted straight from the IDB.

#include "game/ml/ml_mtx_ida.h"

#include "core/native.h"
#include "lib/maths/maths.h"
#include "ml/ml_constants.h"

namespace detip::native::ml {

// mlMtxPerspective(out, fovY, aspect, nearZ, farZ): fovY in degrees. The y scale is one over the tangent of half the
// field of view, the x scale that over the aspect; the depth maps near to 0 and far to -far (z' = -far / (far - near)
// z - near far / (far - near)) with w = -z.
void mlMtxPerspective(mlMtx44* out, float fovY, float aspect, float nearZ, float farZ) {
  const float tangent = maths::mathTan(static_cast<double>(fovY * 0.5f * ml::kDegreesToRadians));
  const float yScale = 1.0f / tangent;
  out->m[1][1] = yScale;
  out->m[0][1] = 0.0f;
  out->m[0][2] = 0.0f;
  out->m[0][3] = 0.0f;
  out->m[1][0] = 0.0f;
  out->m[1][2] = 0.0f;
  out->m[1][3] = 0.0f;
  out->m[2][0] = 0.0f;
  out->m[2][1] = 0.0f;
  out->m[3][0] = 0.0f;
  out->m[3][1] = 0.0f;
  out->m[0][0] = yScale / aspect;
  out->m[3][2] = -1.0f;
  out->m[3][3] = 0.0f;
  const float depth = farZ - nearZ;
  const float range = 1.0f / depth;
  out->m[2][2] = -(range * farZ);
  const float nearFar = nearZ * farZ;
  out->m[2][3] = -(nearFar * range);
}
DETIP_NATIVE(sub_82247408, mlMtxPerspective);

}  // namespace detip::native::ml
