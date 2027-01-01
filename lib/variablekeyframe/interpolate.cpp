// interpolate, native: the variable key frame codec's quaternion interpolation, from x, y and z with an implied w.

#include "core/native.h"
#include "lib/variablekeyframe/vkf.h"
#include "math/math_quat.h"
#include "math/math_scalar_b4.h"
#include "math/math_vec.h"

#pragma clang fp contract(off)

namespace detip::native::variablekeyframe {

namespace {

using ml::mlQuat;

// The quaternion of x, y and z with w = sqrt(1 - (x^2 + y^2 + z^2)), or 0 when that is not above 0.
void WithImpliedW(const mlQuat* xyz, mlQuat* out) {
  const float y = xyz->y;
  const float ySquared = y * y;
  const float z = xyz->z;
  out->y = y;
  const float x = xyz->x;
  out->x = x;
  out->z = z;
  const float wSquared = 1.0f - (x * x + z * z + ySquared);
  if (wSquared > 0.0f) {
    out->w = math::mathSqrt(static_cast<double>(wSquared));
  } else {
    out->w = 0.0f;
  }
}

}  // namespace

// VKFInterpFromQuat(outputBuffer, secondBuffer, position): outputBuffer becomes the normalised lerp by position from its
// rotation to secondBuffer's, each a quaternion from x, y and z with w implied.
void VKFInterpFromQuat(ml::mlQuat* outputBuffer, const ml::mlQuat* secondBuffer, float position) {
  mlQuat first;
  mlQuat second;
  WithImpliedW(outputBuffer, &first);
  WithImpliedW(secondBuffer, &second);
  math::mathQuatLerp(&first, &second, outputBuffer, position);
  math::mathQuatNormalize(outputBuffer, outputBuffer);
}
DETIP_NATIVE(sub_82A744F0, VKFInterpFromQuat);

}  // namespace detip::native::variablekeyframe
